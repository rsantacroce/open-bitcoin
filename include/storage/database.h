#pragma once

#include "storage/schema.h"
#include <leveldb/db.h>
#include <leveldb/options.h>
#include <leveldb/write_batch.h>
#include <memory>
#include <string>
#include <mutex>

namespace BitcoinCrawler {

class LevelDBDatabase : public DBOperations {
public:
    LevelDBDatabase();
    ~LevelDBDatabase();
    
    // Database management
    bool open(const std::string& db_path);
    void close();
    bool isOpen() const { return db_ != nullptr; }
    
    // Block operations
    bool storeBlock(const Block& block) override;
    bool getBlock(const uint256& block_hash, Block& block) override;
    bool hasBlock(const uint256& block_hash) override;
    bool removeBlock(const uint256& block_hash) override;
    
    // Transaction operations
    bool storeTransaction(const Transaction& tx) override;
    bool getTransaction(const uint256& tx_hash, Transaction& tx) override;
    bool hasTransaction(const uint256& tx_hash) override;
    bool removeTransaction(const uint256& tx_hash) override;
    
    // Block index operations
    bool storeBlockIndex(BlockHeight height, const uint256& block_hash,
                        const uint256& prev_hash, uint32_t timestamp) override;
    bool getBlockIndex(BlockHeight height, uint256& block_hash) override;
    bool getBlockIndexInfo(BlockHeight height, DBValueBuilder::BlockIndexInfo& info) override;
    bool hasBlockIndex(BlockHeight height) override;
    
    // Chain operations
    bool storeChainTip(const uint256& block_hash, uint32_t height) override;
    bool getChainTip(uint256& block_hash, uint32_t& height) override;
    uint32_t getChainHeight() override;
    
    // UTXO operations
    bool storeUTXO(const uint256& tx_hash, uint32_t output_index, 
                  const TxOut& output, uint32_t height) override;
    bool getUTXO(const uint256& tx_hash, uint32_t output_index, 
                TxOut& output, uint32_t& height) override;
    bool hasUTXO(const uint256& tx_hash, uint32_t output_index) override;
    bool removeUTXO(const uint256& tx_hash, uint32_t output_index) override;
    
    // Orphan operations
    bool storeOrphan(const Block& block, uint32_t timestamp) override;
    bool getOrphan(const uint256& block_hash, Block& block, uint32_t& timestamp) override;
    bool hasOrphan(const uint256& block_hash) override;
    bool removeOrphan(const uint256& block_hash) override;
    std::vector<uint256> getOrphanHashes() override;
    
    // Peer operations
    bool storePeer(const std::string& host, uint16_t port, 
                  uint64_t services, uint32_t last_seen) override;
    bool getPeer(const std::string& address, DBValueBuilder::PeerInfo& info) override;
    bool hasPeer(const std::string& address) override;
    bool removePeer(const std::string& address) override;
    std::vector<std::string> getPeerAddresses() override;
    
    // Config operations
    bool storeConfig(const std::string& name, const std::string& value) override;
    bool getConfig(const std::string& name, std::string& value) override;
    bool hasConfig(const std::string& name) override;
    bool removeConfig(const std::string& name) override;
    
    // Utility operations
    bool clear() override;
    DBStats getStats() override;
    bool compact() override;
    bool repair() override;
    
    // Batch operations
    bool beginBatch();
    bool commitBatch();
    bool rollbackBatch();
    
    // Iterator operations
    class Iterator {
    public:
        Iterator(leveldb::DB* db, char prefix);
        ~Iterator();
        
        bool valid() const;
        void next();
        void seek(const std::string& key);
        std::string key() const;
        std::vector<uint8_t> value() const;
        
    private:
        leveldb::DB* db_;
        std::unique_ptr<leveldb::Iterator> it_;
        char prefix_;
    };
    
    std::unique_ptr<Iterator> createIterator(char prefix);
    
private:
    bool put(const std::string& key, const std::vector<uint8_t>& value);
    bool get(const std::string& key, std::vector<uint8_t>& value);
    bool del(const std::string& key);
    bool exists(const std::string& key);
    
    std::vector<std::string> getKeysWithPrefix(char prefix);
    
    std::unique_ptr<leveldb::DB> db_;
    leveldb::Options options_;
    leveldb::ReadOptions read_options_;
    leveldb::WriteOptions write_options_;
    
    // Batch operations
    std::unique_ptr<leveldb::WriteBatch> batch_;
    bool batch_active_;
    
    // Thread safety
    mutable std::mutex db_mutex_;
};

// Database manager
class DatabaseManager {
public:
    static DatabaseManager& getInstance();
    
    bool initialize(const std::string& db_path);
    void shutdown();
    
    std::shared_ptr<DBOperations> getDatabase() { return db_; }
    bool isInitialized() const { return db_ != nullptr && db_->isOpen(); }
    
    // Convenience methods
    bool storeBlock(const Block& block);
    bool getBlock(const uint256& block_hash, Block& block);
    bool hasBlock(const uint256& block_hash);
    
    bool storeTransaction(const Transaction& tx);
    bool getTransaction(const uint256& tx_hash, Transaction& tx);
    bool hasTransaction(const uint256& tx_hash);
    
    bool storeChainTip(const uint256& block_hash, uint32_t height);
    bool getChainTip(uint256& block_hash, uint32_t& height);
    uint32_t getChainHeight();
    
    DBStats getStats();
    
private:
    DatabaseManager() = default;
    std::shared_ptr<LevelDBDatabase> db_;
};

} // namespace BitcoinCrawler
