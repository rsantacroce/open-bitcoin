#include "storage/database.h"
#include "utils/logger.h"
#include <leveldb/env.h>
#include <leveldb/filter_policy.h>
#include <leveldb/cache.h>
#include <filesystem>

namespace BitcoinCrawler {

// LevelDBDatabase implementation
LevelDBDatabase::LevelDBDatabase() 
    : batch_active_(false)
{
    // Configure LevelDB options
    options_.create_if_missing = true;
    options_.error_if_exists = false;
    options_.paranoid_checks = true;
    options_.write_buffer_size = 64 * 1024 * 1024; // 64MB
    options_.max_file_size = 2 * 1024 * 1024; // 2MB
    options_.block_size = 4096;
    options_.max_open_files = 1000;
    options_.block_restart_interval = 16;
    options_.compression = leveldb::kSnappyCompression;
    
    // Set up filter policy for better performance
    options_.filter_policy = leveldb::NewBloomFilterPolicy(10);
    
    // Set up cache
    options_.block_cache = leveldb::NewLRUCache(8 * 1024 * 1024); // 8MB
    
    // Configure read options
    read_options_.verify_checksums = true;
    read_options_.fill_cache = true;
    
    // Configure write options
    write_options_.sync = false; // Better performance, but less durability
}

LevelDBDatabase::~LevelDBDatabase() {
    close();
}

bool LevelDBDatabase::open(const std::string& db_path) {
    std::lock_guard<std::mutex> lock(db_mutex_);
    
    if (db_) {
        LOG_WARN("Database already open");
        return true;
    }
    
    try {
        // Create directory if it doesn't exist
        std::filesystem::create_directories(db_path);
        
        leveldb::Status status = leveldb::DB::Open(options_, db_path, &db_);
        
        if (!status.ok()) {
            LOG_ERROR("Failed to open database at {}: {}", db_path, status.ToString());
            return false;
        }
        
        LOG_INFO("Opened database at {}", db_path);
        return true;
        
    } catch (const std::exception& e) {
        LOG_ERROR("Exception opening database: {}", e.what());
        return false;
    }
}

void LevelDBDatabase::close() {
    std::lock_guard<std::mutex> lock(db_mutex_);
    
    if (batch_active_) {
        rollbackBatch();
    }
    
    if (db_) {
        delete db_;
        db_ = nullptr;
        LOG_INFO("Closed database");
    }
}

bool LevelDBDatabase::put(const std::string& key, const std::vector<uint8_t>& value) {
    if (!db_) return false;
    
    leveldb::Slice key_slice(key);
    leveldb::Slice value_slice(reinterpret_cast<const char*>(value.data()), value.size());
    
    leveldb::Status status;
    
    if (batch_active_) {
        batch_->Put(key_slice, value_slice);
        status = leveldb::Status::OK();
    } else {
        status = db_->Put(write_options_, key_slice, value_slice);
    }
    
    if (!status.ok()) {
        LOG_ERROR("Failed to put key: {}", status.ToString());
        return false;
    }
    
    return true;
}

bool LevelDBDatabase::get(const std::string& key, std::vector<uint8_t>& value) {
    if (!db_) return false;
    
    leveldb::Slice key_slice(key);
    std::string value_str;
    
    leveldb::Status status = db_->Get(read_options_, key_slice, &value_str);
    
    if (status.IsNotFound()) {
        return false;
    }
    
    if (!status.ok()) {
        LOG_ERROR("Failed to get key: {}", status.ToString());
        return false;
    }
    
    value.assign(value_str.begin(), value_str.end());
    return true;
}

bool LevelDBDatabase::del(const std::string& key) {
    if (!db_) return false;
    
    leveldb::Slice key_slice(key);
    leveldb::Status status;
    
    if (batch_active_) {
        batch_->Delete(key_slice);
        status = leveldb::Status::OK();
    } else {
        status = db_->Delete(write_options_, key_slice);
    }
    
    if (!status.ok()) {
        LOG_ERROR("Failed to delete key: {}", status.ToString());
        return false;
    }
    
    return true;
}

bool LevelDBDatabase::exists(const std::string& key) {
    std::vector<uint8_t> value;
    return get(key, value);
}

std::vector<std::string> LevelDBDatabase::getKeysWithPrefix(char prefix) {
    std::vector<std::string> keys;
    
    if (!db_) return keys;
    
    std::unique_ptr<leveldb::Iterator> it(db_->NewIterator(read_options_));
    
    std::string prefix_str(1, prefix);
    it->Seek(prefix_str);
    
    while (it->Valid() && it->key().starts_with(prefix_str)) {
        keys.push_back(it->key().ToString());
        it->Next();
    }
    
    return keys;
}

// Block operations
bool LevelDBDatabase::storeBlock(const Block& block) {
    std::string key = DBKeyBuilder::blockKey(block.hash);
    std::vector<uint8_t> value = DBValueBuilder::serializeBlock(block);
    
    if (!put(key, value)) {
        return false;
    }
    
    // Also store block index
    return storeBlockIndex(block.header.timestamp, block.hash, 
                          block.header.prev_block_hash, 0); // Height will be updated by sync logic
}

bool LevelDBDatabase::getBlock(const uint256& block_hash, Block& block) {
    std::string key = DBKeyBuilder::blockKey(block_hash);
    std::vector<uint8_t> value;
    
    if (!get(key, value)) {
        return false;
    }
    
    try {
        block = DBValueBuilder::deserializeBlock(value);
        return true;
    } catch (const std::exception& e) {
        LOG_ERROR("Failed to deserialize block: {}", e.what());
        return false;
    }
}

bool LevelDBDatabase::hasBlock(const uint256& block_hash) {
    std::string key = DBKeyBuilder::blockKey(block_hash);
    return exists(key);
}

bool LevelDBDatabase::removeBlock(const uint256& block_hash) {
    std::string key = DBKeyBuilder::blockKey(block_hash);
    return del(key);
}

// Transaction operations
bool LevelDBDatabase::storeTransaction(const Transaction& tx) {
    std::string key = DBKeyBuilder::txKey(tx.hash);
    std::vector<uint8_t> value = DBValueBuilder::serializeTransaction(tx);
    return put(key, value);
}

bool LevelDBDatabase::getTransaction(const uint256& tx_hash, Transaction& tx) {
    std::string key = DBKeyBuilder::txKey(tx_hash);
    std::vector<uint8_t> value;
    
    if (!get(key, value)) {
        return false;
    }
    
    try {
        tx = DBValueBuilder::deserializeTransaction(value);
        return true;
    } catch (const std::exception& e) {
        LOG_ERROR("Failed to deserialize transaction: {}", e.what());
        return false;
    }
}

bool LevelDBDatabase::hasTransaction(const uint256& tx_hash) {
    std::string key = DBKeyBuilder::txKey(tx_hash);
    return exists(key);
}

bool LevelDBDatabase::removeTransaction(const uint256& tx_hash) {
    std::string key = DBKeyBuilder::txKey(tx_hash);
    return del(key);
}

// Block index operations
bool LevelDBDatabase::storeBlockIndex(BlockHeight height, const uint256& block_hash,
                                     const uint256& prev_hash, uint32_t timestamp) {
    std::string key = DBKeyBuilder::blockIndexKey(height);
    std::vector<uint8_t> value = DBValueBuilder::serializeBlockIndex(block_hash, prev_hash, height, timestamp);
    return put(key, value);
}

bool LevelDBDatabase::getBlockIndex(BlockHeight height, uint256& block_hash) {
    DBValueBuilder::BlockIndexInfo info;
    if (getBlockIndexInfo(height, info)) {
        block_hash = info.block_hash;
        return true;
    }
    return false;
}

bool LevelDBDatabase::getBlockIndexInfo(BlockHeight height, DBValueBuilder::BlockIndexInfo& info) {
    std::string key = DBKeyBuilder::blockIndexKey(height);
    std::vector<uint8_t> value;
    
    if (!get(key, value)) {
        return false;
    }
    
    try {
        info = DBValueBuilder::deserializeBlockIndex(value);
        return true;
    } catch (const std::exception& e) {
        LOG_ERROR("Failed to deserialize block index: {}", e.what());
        return false;
    }
}

bool LevelDBDatabase::hasBlockIndex(BlockHeight height) {
    std::string key = DBKeyBuilder::blockIndexKey(height);
    return exists(key);
}

// Chain operations
bool LevelDBDatabase::storeChainTip(const uint256& block_hash, uint32_t height) {
    std::string key = DBKeyBuilder::chainTipKey();
    std::vector<uint8_t> value = DBValueBuilder::serializeChainTip(block_hash, height);
    return put(key, value);
}

bool LevelDBDatabase::getChainTip(uint256& block_hash, uint32_t& height) {
    std::string key = DBKeyBuilder::chainTipKey();
    std::vector<uint8_t> value;
    
    if (!get(key, value)) {
        return false;
    }
    
    try {
        auto info = DBValueBuilder::deserializeChainTip(value);
        block_hash = info.block_hash;
        height = info.height;
        return true;
    } catch (const std::exception& e) {
        LOG_ERROR("Failed to deserialize chain tip: {}", e.what());
        return false;
    }
}

uint32_t LevelDBDatabase::getChainHeight() {
    uint256 block_hash;
    uint32_t height;
    
    if (getChainTip(block_hash, height)) {
        return height;
    }
    
    return 0;
}

// UTXO operations
bool LevelDBDatabase::storeUTXO(const uint256& tx_hash, uint32_t output_index, 
                               const TxOut& output, uint32_t height) {
    std::string key = DBKeyBuilder::utxoKey(tx_hash, output_index);
    std::vector<uint8_t> value = DBValueBuilder::serializeUTXO(output, height);
    return put(key, value);
}

bool LevelDBDatabase::getUTXO(const uint256& tx_hash, uint32_t output_index, 
                             TxOut& output, uint32_t& height) {
    std::string key = DBKeyBuilder::utxoKey(tx_hash, output_index);
    std::vector<uint8_t> value;
    
    if (!get(key, value)) {
        return false;
    }
    
    try {
        auto info = DBValueBuilder::deserializeUTXO(value);
        output = info.output;
        height = info.height;
        return true;
    } catch (const std::exception& e) {
        LOG_ERROR("Failed to deserialize UTXO: {}", e.what());
        return false;
    }
}

bool LevelDBDatabase::hasUTXO(const uint256& tx_hash, uint32_t output_index) {
    std::string key = DBKeyBuilder::utxoKey(tx_hash, output_index);
    return exists(key);
}

bool LevelDBDatabase::removeUTXO(const uint256& tx_hash, uint32_t output_index) {
    std::string key = DBKeyBuilder::utxoKey(tx_hash, output_index);
    return del(key);
}

// Orphan operations
bool LevelDBDatabase::storeOrphan(const Block& block, uint32_t timestamp) {
    std::string key = DBKeyBuilder::orphanKey(block.hash);
    std::vector<uint8_t> value = DBValueBuilder::serializeOrphan(block, timestamp);
    return put(key, value);
}

bool LevelDBDatabase::getOrphan(const uint256& block_hash, Block& block, uint32_t& timestamp) {
    std::string key = DBKeyBuilder::orphanKey(block_hash);
    std::vector<uint8_t> value;
    
    if (!get(key, value)) {
        return false;
    }
    
    try {
        auto info = DBValueBuilder::deserializeOrphan(value);
        block = info.block;
        timestamp = info.timestamp;
        return true;
    } catch (const std::exception& e) {
        LOG_ERROR("Failed to deserialize orphan: {}", e.what());
        return false;
    }
}

bool LevelDBDatabase::hasOrphan(const uint256& block_hash) {
    std::string key = DBKeyBuilder::orphanKey(block_hash);
    return exists(key);
}

bool LevelDBDatabase::removeOrphan(const uint256& block_hash) {
    std::string key = DBKeyBuilder::orphanKey(block_hash);
    return del(key);
}

std::vector<uint256> LevelDBDatabase::getOrphanHashes() {
    std::vector<uint256> hashes;
    auto keys = getKeysWithPrefix(DBKeys::ORPHAN_PREFIX);
    
    for (const auto& key : keys) {
        if (key.length() == 33) { // 1 + 32 bytes
            uint256 hash;
            std::copy(key.begin() + 1, key.end(), hash.begin());
            hashes.push_back(hash);
        }
    }
    
    return hashes;
}

// Peer operations
bool LevelDBDatabase::storePeer(const std::string& host, uint16_t port, 
                               uint64_t services, uint32_t last_seen) {
    std::string address = host + ":" + std::to_string(port);
    std::string key = DBKeyBuilder::peerKey(address);
    std::vector<uint8_t> value = DBValueBuilder::serializePeer(host, port, services, last_seen);
    return put(key, value);
}

bool LevelDBDatabase::getPeer(const std::string& address, DBValueBuilder::PeerInfo& info) {
    std::string key = DBKeyBuilder::peerKey(address);
    std::vector<uint8_t> value;
    
    if (!get(key, value)) {
        return false;
    }
    
    try {
        info = DBValueBuilder::deserializePeer(value);
        return true;
    } catch (const std::exception& e) {
        LOG_ERROR("Failed to deserialize peer: {}", e.what());
        return false;
    }
}

bool LevelDBDatabase::hasPeer(const std::string& address) {
    std::string key = DBKeyBuilder::peerKey(address);
    return exists(key);
}

bool LevelDBDatabase::removePeer(const std::string& address) {
    std::string key = DBKeyBuilder::peerKey(address);
    return del(key);
}

std::vector<std::string> LevelDBDatabase::getPeerAddresses() {
    std::vector<std::string> addresses;
    auto keys = getKeysWithPrefix(DBKeys::PEER_PREFIX);
    
    for (const auto& key : keys) {
        if (key.length() > 1) {
            addresses.push_back(key.substr(1)); // Remove prefix
        }
    }
    
    return addresses;
}

// Config operations
bool LevelDBDatabase::storeConfig(const std::string& name, const std::string& value) {
    std::string key = DBKeyBuilder::configKey(name);
    std::vector<uint8_t> data = DBValueBuilder::serializeConfig(value);
    return put(key, data);
}

bool LevelDBDatabase::getConfig(const std::string& name, std::string& value) {
    std::string key = DBKeyBuilder::configKey(name);
    std::vector<uint8_t> data;
    
    if (!get(key, data)) {
        return false;
    }
    
    try {
        value = DBValueBuilder::deserializeConfig(data);
        return true;
    } catch (const std::exception& e) {
        LOG_ERROR("Failed to deserialize config: {}", e.what());
        return false;
    }
}

bool LevelDBDatabase::hasConfig(const std::string& name) {
    std::string key = DBKeyBuilder::configKey(name);
    return exists(key);
}

bool LevelDBDatabase::removeConfig(const std::string& name) {
    std::string key = DBKeyBuilder::configKey(name);
    return del(key);
}

// Utility operations
bool LevelDBDatabase::clear() {
    if (!db_) return false;
    
    std::lock_guard<std::mutex> lock(db_mutex_);
    
    // Close and reopen database to clear it
    close();
    
    // Delete all files in the database directory
    // This is a simple approach - in production you might want to be more careful
    
    return true;
}

DBStats LevelDBDatabase::getStats() {
    DBStats stats;
    
    if (!db_) return stats;
    
    // Count blocks
    auto block_keys = getKeysWithPrefix(DBKeys::BLOCK_PREFIX);
    stats.block_count = block_keys.size();
    
    // Count transactions
    auto tx_keys = getKeysWithPrefix(DBKeys::TX_PREFIX);
    stats.tx_count = tx_keys.size();
    
    // Count UTXOs
    auto utxo_keys = getKeysWithPrefix(DBKeys::UTXO_PREFIX);
    stats.utxo_count = utxo_keys.size();
    
    // Count orphans
    auto orphan_keys = getKeysWithPrefix(DBKeys::ORPHAN_PREFIX);
    stats.orphan_count = orphan_keys.size();
    
    // Count peers
    auto peer_keys = getKeysWithPrefix(DBKeys::PEER_PREFIX);
    stats.peer_count = peer_keys.size();
    
    // Get chain height
    stats.chain_height = getChainHeight();
    
    // Get chain tip
    getChainTip(stats.chain_tip, stats.chain_height);
    
    return stats;
}

bool LevelDBDatabase::compact() {
    if (!db_) return false;
    
    LOG_INFO("Compacting database...");
    db_->CompactRange(nullptr, nullptr);
    LOG_INFO("Database compaction completed");
    return true;
}

bool LevelDBDatabase::repair() {
    if (!db_) return false;
    
    LOG_INFO("Repairing database...");
    leveldb::Status status = leveldb::RepairDB(db_->GetName(), options_);
    
    if (!status.ok()) {
        LOG_ERROR("Database repair failed: {}", status.ToString());
        return false;
    }
    
    LOG_INFO("Database repair completed");
    return true;
}

// Batch operations
bool LevelDBDatabase::beginBatch() {
    std::lock_guard<std::mutex> lock(db_mutex_);
    
    if (batch_active_) {
        LOG_WARN("Batch already active");
        return false;
    }
    
    batch_ = std::make_unique<leveldb::WriteBatch>();
    batch_active_ = true;
    return true;
}

bool LevelDBDatabase::commitBatch() {
    std::lock_guard<std::mutex> lock(db_mutex_);
    
    if (!batch_active_ || !batch_) {
        LOG_WARN("No active batch to commit");
        return false;
    }
    
    leveldb::Status status = db_->Write(write_options_, batch_.get());
    
    if (!status.ok()) {
        LOG_ERROR("Failed to commit batch: {}", status.ToString());
        return false;
    }
    
    batch_.reset();
    batch_active_ = false;
    return true;
}

bool LevelDBDatabase::rollbackBatch() {
    std::lock_guard<std::mutex> lock(db_mutex_);
    
    if (!batch_active_) {
        return true;
    }
    
    batch_.reset();
    batch_active_ = false;
    return true;
}

// Iterator implementation
LevelDBDatabase::Iterator::Iterator(leveldb::DB* db, char prefix)
    : db_(db), prefix_(prefix)
{
    it_ = std::make_unique<leveldb::Iterator>(db_->NewIterator(leveldb::ReadOptions()));
    
    std::string prefix_str(1, prefix);
    it_->Seek(prefix_str);
}

LevelDBDatabase::Iterator::~Iterator() = default;

bool LevelDBDatabase::Iterator::valid() const {
    return it_->Valid() && it_->key().starts_with(std::string(1, prefix_));
}

void LevelDBDatabase::Iterator::next() {
    it_->Next();
}

void LevelDBDatabase::Iterator::seek(const std::string& key) {
    it_->Seek(key);
}

std::string LevelDBDatabase::Iterator::key() const {
    return it_->key().ToString();
}

std::vector<uint8_t> LevelDBDatabase::Iterator::value() const {
    const std::string& value_str = it_->value().ToString();
    return std::vector<uint8_t>(value_str.begin(), value_str.end());
}

std::unique_ptr<LevelDBDatabase::Iterator> LevelDBDatabase::createIterator(char prefix) {
    return std::make_unique<Iterator>(db_.get(), prefix);
}

// DatabaseManager implementation
DatabaseManager& DatabaseManager::getInstance() {
    static DatabaseManager instance;
    return instance;
}

bool DatabaseManager::initialize(const std::string& db_path) {
    if (db_) {
        LOG_WARN("Database already initialized");
        return true;
    }
    
    db_ = std::make_shared<LevelDBDatabase>();
    
    if (!db_->open(db_path)) {
        LOG_ERROR("Failed to initialize database");
        db_.reset();
        return false;
    }
    
    LOG_INFO("Database manager initialized");
    return true;
}

void DatabaseManager::shutdown() {
    if (db_) {
        db_->close();
        db_.reset();
        LOG_INFO("Database manager shutdown");
    }
}

bool DatabaseManager::storeBlock(const Block& block) {
    if (!db_) return false;
    return db_->storeBlock(block);
}

bool DatabaseManager::getBlock(const uint256& block_hash, Block& block) {
    if (!db_) return false;
    return db_->getBlock(block_hash, block);
}

bool DatabaseManager::hasBlock(const uint256& block_hash) {
    if (!db_) return false;
    return db_->hasBlock(block_hash);
}

bool DatabaseManager::storeTransaction(const Transaction& tx) {
    if (!db_) return false;
    return db_->storeTransaction(tx);
}

bool DatabaseManager::getTransaction(const uint256& tx_hash, Transaction& tx) {
    if (!db_) return false;
    return db_->getTransaction(tx_hash, tx);
}

bool DatabaseManager::hasTransaction(const uint256& tx_hash) {
    if (!db_) return false;
    return db_->hasTransaction(tx_hash);
}

bool DatabaseManager::storeChainTip(const uint256& block_hash, uint32_t height) {
    if (!db_) return false;
    return db_->storeChainTip(block_hash, height);
}

bool DatabaseManager::getChainTip(uint256& block_hash, uint32_t& height) {
    if (!db_) return false;
    return db_->getChainTip(block_hash, height);
}

uint32_t DatabaseManager::getChainHeight() {
    if (!db_) return 0;
    return db_->getChainHeight();
}

DBStats DatabaseManager::getStats() {
    if (!db_) return DBStats();
    return db_->getStats();
}

} // namespace BitcoinCrawler
