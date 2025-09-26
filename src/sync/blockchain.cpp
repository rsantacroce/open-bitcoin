#include "sync/blockchain.h"
#include "utils/logger.h"
#include "protocol/serialization.h"
#include "protocol/crypto.h"
#include <algorithm>
#include <chrono>
#include <thread>

namespace BitcoinCrawler {

// Genesis block (Bitcoin mainnet)
Block BlockchainSync::getGenesisBlock() {
    Block genesis;
    
    // Block header
    genesis.header.version = 1;
    genesis.header.timestamp = 1231006505; // 2009-01-03 18:15:05 UTC
    genesis.header.bits = 0x1d00ffff;
    genesis.header.nonce = 2083236893;
    
    // Genesis block has no previous block
    genesis.header.prev_block_hash.fill(0);
    
    // Genesis transaction
    Transaction coinbase;
    coinbase.version = 1;
    coinbase.lock_time = 0;
    
    // Coinbase input
    TxIn input;
    input.prevout_hash.fill(0);
    input.prevout_index = 0xFFFFFFFF;
    input.script_sig = fromHex("04ffff001d0104455468652054696d65732030332f4a616e2f32303039204368616e63656c6c6f72206f6e206272696e6b206f66207365636f6e64206261696c6f757420666f722062616e6b73");
    input.sequence = 0xFFFFFFFF;
    coinbase.inputs.push_back(input);
    
    // Coinbase output
    TxOut output;
    output.value = 5000000000; // 50 BTC in satoshis
    output.script_pubkey = fromHex("4104678afdb0fe5548271967f1a67130b7105cd6a828e03909a67962e0ea1f61de649f6bc3f4cef38c4f35504e51ec112de5c384df7ba0b8d578a4c702b6bf11d5fac");
    coinbase.outputs.push_back(output);
    
    genesis.transactions.push_back(coinbase);
    
    // Calculate hashes
    genesis.header.merkle_root = calculateMerkleRoot(genesis.transactions);
    genesis.header.hash = calculateBlockHash(genesis.header);
    genesis.hash = genesis.header.hash;
    
    return genesis;
}

// BlockchainSync implementation
BlockchainSync::BlockchainSync(std::shared_ptr<PeerManager> peer_manager, 
                               std::shared_ptr<DBOperations> database)
    : peer_manager_(peer_manager)
    , database_(database)
    , syncing_(false)
    , paused_(false)
    , should_stop_(false)
    , batch_size_(100)
    , max_orphans_(1000)
    , sync_timeout_(std::chrono::seconds(60))
    , current_height_(0)
{
    // Initialize current tip from database
    uint256 tip_hash;
    uint32_t tip_height;
    if (database_->getChainTip(tip_hash, tip_height)) {
        current_tip_ = tip_hash;
        current_height_ = tip_height;
    }
}

BlockchainSync::~BlockchainSync() {
    stopSync();
}

void BlockchainSync::startSync() {
    if (syncing_) {
        LOG_WARN("Sync already started");
        return;
    }
    
    syncing_ = true;
    paused_ = false;
    should_stop_ = false;
    
    // Initialize statistics
    {
        std::lock_guard<std::mutex> lock(stats_mutex_);
        stats_ = SyncStats();
        stats_.current_height = current_height_;
    }
    
    // Start sync thread
    sync_thread_ = std::thread([this]() {
        syncLoop();
    });
    
    LOG_INFO("Started blockchain sync from height {}", current_height_);
}

void BlockchainSync::stopSync() {
    if (!syncing_) {
        return;
    }
    
    should_stop_ = true;
    syncing_ = false;
    paused_ = false;
    
    if (sync_thread_.joinable()) {
        sync_thread_.join();
    }
    
    LOG_INFO("Stopped blockchain sync");
}

void BlockchainSync::pauseSync() {
    if (syncing_ && !paused_) {
        paused_ = true;
        LOG_INFO("Paused blockchain sync");
    }
}

void BlockchainSync::resumeSync() {
    if (syncing_ && paused_) {
        paused_ = false;
        LOG_INFO("Resumed blockchain sync");
    }
}

SyncStats BlockchainSync::getStats() const {
    std::lock_guard<std::mutex> lock(stats_mutex_);
    return stats_;
}

uint32_t BlockchainSync::getCurrentHeight() const {
    std::lock_guard<std::mutex> lock(chain_mutex_);
    return current_height_;
}

uint32_t BlockchainSync::getTargetHeight() const {
    std::lock_guard<std::mutex> lock(stats_mutex_);
    return stats_.target_height;
}

double BlockchainSync::getSyncProgress() const {
    uint32_t current = getCurrentHeight();
    uint32_t target = getTargetHeight();
    
    if (target == 0) {
        return 0.0;
    }
    
    return static_cast<double>(current) / static_cast<double>(target);
}

bool BlockchainSync::requestBlocks(const std::vector<uint256>& block_hashes) {
    if (block_hashes.empty()) {
        return false;
    }
    
    std::lock_guard<std::mutex> lock(request_mutex_);
    
    // Find best peer for request
    auto handshaked_peers = peer_manager_->getHandshakedPeers();
    if (handshaked_peers.empty()) {
        LOG_WARN("No handshaked peers available for block request");
        return false;
    }
    
    // Use first available peer
    PeerId peer_id = handshaked_peers[0];
    
    return requestBlocksFromPeer(peer_id, block_hashes);
}

bool BlockchainSync::requestBlocksFromHeight(uint32_t start_height, uint32_t count) {
    std::vector<uint256> block_hashes;
    
    // Get block hashes from height
    for (uint32_t i = 0; i < count; ++i) {
        uint256 block_hash;
        if (database_->getBlockIndex(start_height + i, block_hash)) {
            block_hashes.push_back(block_hash);
        } else {
            break; // No more blocks available
        }
    }
    
    if (block_hashes.empty()) {
        return false;
    }
    
    return requestBlocks(block_hashes);
}

bool BlockchainSync::processBlock(const Block& block) {
    return processBlockInternal(block);
}

bool BlockchainSync::isBlockInChain(const uint256& block_hash) const {
    std::lock_guard<std::mutex> lock(chain_mutex_);
    return processed_blocks_.find(block_hash) != processed_blocks_.end();
}

bool BlockchainSync::isBlockOrphan(const uint256& block_hash) const {
    std::lock_guard<std::mutex> lock(orphan_mutex_);
    return orphan_blocks_.find(block_hash) != orphan_blocks_.end();
}

std::vector<uint256> BlockchainSync::getOrphanBlocks() const {
    std::lock_guard<std::mutex> lock(orphan_mutex_);
    
    std::vector<uint256> orphans;
    orphans.reserve(orphan_blocks_.size());
    
    for (const auto& pair : orphan_blocks_) {
        orphans.push_back(pair.first);
    }
    
    return orphans;
}

bool BlockchainSync::connectOrphanBlocks() {
    std::lock_guard<std::mutex> orphan_lock(orphan_mutex_);
    
    bool connected_any = false;
    auto it = orphan_blocks_.begin();
    
    while (it != orphan_blocks_.end()) {
        const Block& block = it->second;
        
        // Check if parent is in chain
        if (isBlockInChain(block.header.prev_block_hash)) {
            LOG_DEBUG("Connecting orphan block {}", toHex(block.hash));
            
            if (processBlockInternal(block)) {
                it = orphan_blocks_.erase(it);
                connected_any = true;
            } else {
                ++it;
            }
        } else {
            ++it;
        }
    }
    
    return connected_any;
}

bool BlockchainSync::initializeGenesisBlock() {
    Block genesis = getGenesisBlock();
    
    if (database_->hasBlock(genesis.hash)) {
        LOG_INFO("Genesis block already exists");
        return true;
    }
    
    LOG_INFO("Initializing genesis block");
    
    if (!database_->storeBlock(genesis)) {
        LOG_ERROR("Failed to store genesis block");
        return false;
    }
    
    // Store block index
    if (!database_->storeBlockIndex(0, genesis.hash, uint256{}, genesis.header.timestamp)) {
        LOG_ERROR("Failed to store genesis block index");
        return false;
    }
    
    // Update chain tip
    updateChainTip(genesis.hash, 0);
    
    LOG_INFO("Genesis block initialized");
    return true;
}

void BlockchainSync::syncLoop() {
    LOG_INFO("Sync loop started");
    
    try {
        // Initialize genesis block if needed
        if (current_height_ == 0) {
            if (!initializeGenesisBlock()) {
                notifyError("Failed to initialize genesis block");
                return;
            }
        }
        
        // Set up message handler
        peer_manager_->setMessageCallback([this](PeerId peer_id, MessageType type, const std::vector<uint8_t>& payload) {
            processMessage(peer_id, type, payload);
        });
        
        while (!should_stop_) {
            if (paused_) {
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
                continue;
            }
            
            // Try to connect orphan blocks
            connectOrphanBlocks();
            
            // Request next blocks
            if (!requestNextBlocks()) {
                // No more blocks to request, check if we're caught up
                std::this_thread::sleep_for(std::chrono::seconds(1));
            }
            
            // Update progress
            updateProgress();
            
            // Small delay to prevent busy waiting
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        
    } catch (const std::exception& e) {
        LOG_ERROR("Error in sync loop: {}", e.what());
        notifyError(e.what());
    }
    
    LOG_INFO("Sync loop stopped");
}

void BlockchainSync::processMessage(PeerId peer_id, MessageType type, const std::vector<uint8_t>& payload) {
    try {
        switch (type) {
            case MessageType::BLOCK: {
                Deserializer deser(payload);
                Block block = deser.readBlock();
                handleBlockMessage(peer_id, block);
                break;
            }
            case MessageType::INV: {
                Deserializer deser(payload);
                InvMessage inv = deser.readInvMessage();
                handleInvMessage(peer_id, inv);
                break;
            }
            case MessageType::HEADERS: {
                // Handle headers message if needed
                break;
            }
            default:
                // Ignore other message types
                break;
        }
    } catch (const std::exception& e) {
        LOG_ERROR("Error processing message from peer {}: {}", peer_id, e.what());
    }
}

void BlockchainSync::handleBlockMessage(PeerId peer_id, const Block& block) {
    LOG_DEBUG("Received block {} from peer {}", toHex(block.hash), peer_id);
    
    // Update peer last request time
    {
        std::lock_guard<std::mutex> lock(request_mutex_);
        peer_last_request_[peer_id] = std::chrono::steady_clock::now();
        
        // Remove from pending requests
        auto it = peer_pending_requests_.find(peer_id);
        if (it != peer_pending_requests_.end()) {
            auto& pending = it->second;
            pending.erase(std::remove(pending.begin(), pending.end(), block.hash), pending.end());
        }
    }
    
    // Process the block
    if (processBlockInternal(block)) {
        // Update statistics
        {
            std::lock_guard<std::mutex> lock(stats_mutex_);
            stats_.blocks_downloaded++;
            stats_.last_block_time = std::chrono::steady_clock::now();
        }
        
        notifyProgress();
    }
}

void BlockchainSync::handleInvMessage(PeerId peer_id, const InvMessage& inv) {
    std::vector<uint256> block_hashes;
    
    for (const auto& item : inv.inventory) {
        if (item.type == 2) { // MSG_BLOCK
            block_hashes.push_back(item.hash);
        }
    }
    
    if (!block_hashes.empty()) {
        requestBlocksFromPeer(peer_id, block_hashes);
    }
}

void BlockchainSync::handleHeadersMessage(PeerId peer_id, const std::vector<BlockHeader>& headers) {
    // Handle headers message if needed
    // This would be used for header-first sync
}

bool BlockchainSync::requestNextBlocks() {
    // This is a simplified implementation
    // In a real implementation, you would:
    // 1. Check what blocks you need
    // 2. Request them from peers
    // 3. Handle the responses
    
    return false; // No more blocks to request for now
}

bool BlockchainSync::requestBlocksFromPeer(PeerId peer_id, const std::vector<uint256>& block_hashes) {
    auto peer = peer_manager_->getPeer(peer_id);
    if (!peer || !peer->isHandshakeComplete()) {
        return false;
    }
    
    // Create GetData message
    GetDataMessage getdata;
    for (const auto& hash : block_hashes) {
        InvVector inv;
        inv.type = 2; // MSG_BLOCK
        inv.hash = hash;
        getdata.inventory.push_back(inv);
    }
    
    // Send request
    peer->sendGetData(getdata);
    
    // Track pending request
    {
        std::lock_guard<std::mutex> lock(request_mutex_);
        peer_pending_requests_[peer_id].insert(
            peer_pending_requests_[peer_id].end(),
            block_hashes.begin(), block_hashes.end()
        );
    }
    
    LOG_DEBUG("Requested {} blocks from peer {}", block_hashes.size(), peer_id);
    return true;
}

bool BlockchainSync::processBlockInternal(const Block& block) {
    // Check if block is already processed
    if (isBlockInChain(block.hash)) {
        return true;
    }
    
    // Validate block
    if (!validateBlock(block)) {
        LOG_WARN("Block validation failed: {}", toHex(block.hash));
        return false;
    }
    
    // Check if parent is in chain
    if (!isBlockInChain(block.header.prev_block_hash)) {
        // Add to orphan blocks
        addOrphanBlock(block);
        return false;
    }
    
    // Connect block to chain
    if (!connectBlock(block)) {
        LOG_WARN("Failed to connect block: {}", toHex(block.hash));
        return false;
    }
    
    // Store block in database
    if (!database_->storeBlock(block)) {
        LOG_ERROR("Failed to store block: {}", toHex(block.hash));
        return false;
    }
    
    // Update chain tip
    uint32_t new_height = current_height_ + 1;
    updateChainTip(block.hash, new_height);
    
    // Update statistics
    {
        std::lock_guard<std::mutex> lock(stats_mutex_);
        stats_.blocks_processed++;
        stats_.transactions_processed += block.transactions.size();
    }
    
    LOG_DEBUG("Processed block {} at height {}", toHex(block.hash), new_height);
    return true;
}

bool BlockchainSync::validateBlock(const Block& block) {
    // Basic validation - in a real implementation, this would be much more comprehensive
    
    // Check block size
    if (block.transactions.empty()) {
        LOG_WARN("Block has no transactions");
        return false;
    }
    
    // Check merkle root
    uint256 calculated_merkle = calculateMerkleRoot(block.transactions);
    if (calculated_merkle != block.header.merkle_root) {
        LOG_WARN("Invalid merkle root");
        return false;
    }
    
    // Check block hash
    uint256 calculated_hash = calculateBlockHash(block.header);
    if (calculated_hash != block.hash) {
        LOG_WARN("Invalid block hash");
        return false;
    }
    
    return true;
}

bool BlockchainSync::connectBlock(const Block& block) {
    // In a real implementation, this would:
    // 1. Update UTXO set
    // 2. Validate transactions
    // 3. Update chain state
    
    // For now, just mark as processed
    {
        std::lock_guard<std::mutex> lock(chain_mutex_);
        processed_blocks_.insert(block.hash);
    }
    
    return true;
}

bool BlockchainSync::disconnectBlock(const Block& block) {
    // In a real implementation, this would:
    // 1. Revert UTXO changes
    // 2. Update chain state
    
    {
        std::lock_guard<std::mutex> lock(chain_mutex_);
        processed_blocks_.erase(block.hash);
    }
    
    return true;
}

void BlockchainSync::updateChainTip(const uint256& block_hash, uint32_t height) {
    {
        std::lock_guard<std::mutex> lock(chain_mutex_);
        current_tip_ = block_hash;
        current_height_ = height;
    }
    
    // Store in database
    database_->storeChainTip(block_hash, height);
    
    // Store block index
    uint256 prev_hash;
    if (height > 0) {
        database_->getBlockIndex(height - 1, prev_hash);
    }
    database_->storeBlockIndex(height, block_hash, prev_hash, 0); // Timestamp will be updated
}

void BlockchainSync::addOrphanBlock(const Block& block) {
    std::lock_guard<std::mutex> lock(orphan_mutex_);
    
    // Check orphan limit
    if (orphan_blocks_.size() >= max_orphans_) {
        // Remove oldest orphan
        auto oldest = orphan_blocks_.begin();
        for (auto it = orphan_blocks_.begin(); it != orphan_blocks_.end(); ++it) {
            if (it->second.header.timestamp < oldest->second.header.timestamp) {
                oldest = it;
            }
        }
        orphan_blocks_.erase(oldest);
    }
    
    orphan_blocks_[block.hash] = block;
    LOG_DEBUG("Added orphan block: {}", toHex(block.hash));
}

void BlockchainSync::removeOrphanBlock(const uint256& block_hash) {
    std::lock_guard<std::mutex> lock(orphan_mutex_);
    orphan_blocks_.erase(block_hash);
}

void BlockchainSync::cleanupOrphans() {
    std::lock_guard<std::mutex> lock(orphan_mutex_);
    
    auto now = getCurrentTimestamp();
    auto it = orphan_blocks_.begin();
    
    while (it != orphan_blocks_.end()) {
        // Remove orphans older than 1 hour
        if (now - it->second.header.timestamp > 3600) {
            it = orphan_blocks_.erase(it);
        } else {
            ++it;
        }
    }
}

void BlockchainSync::updateProgress() {
    // Update statistics
    {
        std::lock_guard<std::mutex> lock(stats_mutex_);
        stats_.current_height = current_height_;
        // target_height would be updated from peer responses
    }
}

void BlockchainSync::notifyProgress() {
    if (progress_callback_) {
        SyncStats stats = getStats();
        progress_callback_(stats);
    }
}

void BlockchainSync::notifyError(const std::string& error) {
    if (error_callback_) {
        error_callback_(error);
    }
}

void BlockchainSync::notifyComplete() {
    if (complete_callback_) {
        complete_callback_();
    }
}

// SyncManager implementation
SyncManager::SyncManager(std::shared_ptr<PeerManager> peer_manager, 
                         std::shared_ptr<DBOperations> database)
    : sync_(std::make_unique<BlockchainSync>(peer_manager, database))
{
}

SyncManager::~SyncManager() = default;

void SyncManager::startSync() {
    sync_->startSync();
}

void SyncManager::stopSync() {
    sync_->stopSync();
}

void SyncManager::pauseSync() {
    sync_->pauseSync();
}

void SyncManager::resumeSync() {
    sync_->resumeSync();
}

bool SyncManager::isSyncing() const {
    return sync_->isSyncing();
}

bool SyncManager::isPaused() const {
    return sync_->isPaused();
}

void SyncManager::setBatchSize(uint32_t size) {
    sync_->setBatchSize(size);
}

uint32_t SyncManager::getBatchSize() const {
    return sync_->getBatchSize();
}

void SyncManager::setMaxOrphans(size_t max) {
    sync_->setMaxOrphans(max);
}

size_t SyncManager::getMaxOrphans() const {
    return sync_->getMaxOrphans();
}

void SyncManager::setSyncTimeout(std::chrono::seconds timeout) {
    sync_->setSyncTimeout(timeout);
}

std::chrono::seconds SyncManager::getSyncTimeout() const {
    return sync_->getSyncTimeout();
}

void SyncManager::setProgressCallback(const ProgressCallback& callback) {
    sync_->setProgressCallback(callback);
}

void SyncManager::setErrorCallback(const ErrorCallback& callback) {
    sync_->setErrorCallback(callback);
}

void SyncManager::setCompleteCallback(const CompleteCallback& callback) {
    sync_->setCompleteCallback(callback);
}

SyncStats SyncManager::getStats() const {
    return sync_->getStats();
}

uint32_t SyncManager::getCurrentHeight() const {
    return sync_->getCurrentHeight();
}

uint32_t SyncManager::getTargetHeight() const {
    return sync_->getTargetHeight();
}

double SyncManager::getSyncProgress() const {
    return sync_->getSyncProgress();
}

bool SyncManager::requestBlocks(const std::vector<uint256>& block_hashes) {
    return sync_->requestBlocks(block_hashes);
}

bool SyncManager::requestBlocksFromHeight(uint32_t start_height, uint32_t count) {
    return sync_->requestBlocksFromHeight(start_height, count);
}

bool SyncManager::processBlock(const Block& block) {
    return sync_->processBlock(block);
}

bool SyncManager::isBlockInChain(const uint256& block_hash) const {
    return sync_->isBlockInChain(block_hash);
}

bool SyncManager::isBlockOrphan(const uint256& block_hash) const {
    return sync_->isBlockOrphan(block_hash);
}

std::vector<uint256> SyncManager::getOrphanBlocks() const {
    return sync_->getOrphanBlocks();
}

bool SyncManager::connectOrphanBlocks() {
    return sync_->connectOrphanBlocks();
}

bool SyncManager::initializeGenesisBlock() {
    return sync_->initializeGenesisBlock();
}

} // namespace BitcoinCrawler
