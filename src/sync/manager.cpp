#include "sync/manager.h"
#include "utils/logger.h"
#include "storage/database.h"
#include <thread>
#include <chrono>

namespace BitcoinCrawler {

SyncManager::SyncManager(boost::asio::io_context& io_context)
    : io_context_(io_context)
    , initialized_(false)
    , should_monitor_(false)
{
}

SyncManager::~SyncManager() {
    shutdown();
}

bool SyncManager::initialize(const Config& config) {
    if (initialized_) {
        LOG_WARN("SyncManager already initialized");
        return true;
    }
    
    config_ = config;
    
    try {
        // Initialize database
        if (!DatabaseManager::getInstance().initialize(config.db_path)) {
            LOG_ERROR("Failed to initialize database");
            return false;
        }
        
        database_ = DatabaseManager::getInstance().getDatabase();
        
        // Initialize peer manager
        peer_manager_ = std::make_shared<PeerManager>(io_context_);
        peer_manager_->setMaxPeers(config.max_peers);
        
        // Initialize peer discovery
        peer_discovery_ = std::make_shared<PeerDiscovery>(peer_manager_);
        peer_discovery_->setSeedNodes(config.seed_nodes);
        peer_discovery_->setMaxAddresses(1000);
        
        // Initialize blockchain sync
        blockchain_sync_ = std::make_unique<BlockchainSync>(peer_manager_, database_);
        blockchain_sync_->setBatchSize(config.sync_batch_size);
        blockchain_sync_->setMaxOrphans(config.max_orphan_blocks);
        
        // Set up callbacks
        setupCallbacks();
        
        initialized_ = true;
        LOG_INFO("SyncManager initialized successfully");
        return true;
        
    } catch (const std::exception& e) {
        LOG_ERROR("Failed to initialize SyncManager: {}", e.what());
        return false;
    }
}

void SyncManager::shutdown() {
    if (!initialized_) {
        return;
    }
    
    LOG_INFO("Shutting down SyncManager...");
    
    // Stop monitoring
    should_monitor_ = false;
    if (monitor_thread_.joinable()) {
        monitor_thread_.join();
    }
    
    // Stop sync
    if (blockchain_sync_) {
        blockchain_sync_->stopSync();
    }
    
    // Stop peer discovery
    if (peer_discovery_) {
        peer_discovery_->stopDiscovery();
    }
    
    // Disconnect all peers
    if (peer_manager_) {
        peer_manager_->disconnectAll();
    }
    
    // Shutdown database
    DatabaseManager::getInstance().shutdown();
    
    initialized_ = false;
    LOG_INFO("SyncManager shutdown complete");
}

void SyncManager::startSync() {
    if (!initialized_) {
        LOG_ERROR("SyncManager not initialized");
        return;
    }
    
    if (blockchain_sync_->isSyncing()) {
        LOG_WARN("Sync already started");
        return;
    }
    
    LOG_INFO("Starting blockchain sync...");
    
    // Start peer discovery
    startPeerDiscovery();
    
    // Start peer connections
    startPeerConnections();
    
    // Start blockchain sync
    blockchain_sync_->startSync();
    
    // Start monitoring
    should_monitor_ = true;
    monitor_thread_ = std::thread([this]() {
        monitorSync();
    });
    
    LOG_INFO("Blockchain sync started");
}

void SyncManager::stopSync() {
    if (!initialized_) {
        return;
    }
    
    LOG_INFO("Stopping blockchain sync...");
    
    // Stop monitoring
    should_monitor_ = false;
    if (monitor_thread_.joinable()) {
        monitor_thread_.join();
    }
    
    // Stop blockchain sync
    if (blockchain_sync_) {
        blockchain_sync_->stopSync();
    }
    
    // Stop peer discovery
    stopPeerDiscovery();
    
    LOG_INFO("Blockchain sync stopped");
}

void SyncManager::pauseSync() {
    if (blockchain_sync_) {
        blockchain_sync_->pauseSync();
    }
}

void SyncManager::resumeSync() {
    if (blockchain_sync_) {
        blockchain_sync_->resumeSync();
    }
}

bool SyncManager::isSyncing() const {
    return blockchain_sync_ && blockchain_sync_->isSyncing();
}

bool SyncManager::isPaused() const {
    return blockchain_sync_ && blockchain_sync_->isPaused();
}

void SyncManager::setBatchSize(uint32_t size) {
    if (blockchain_sync_) {
        blockchain_sync_->setBatchSize(size);
    }
}

uint32_t SyncManager::getBatchSize() const {
    return blockchain_sync_ ? blockchain_sync_->getBatchSize() : 0;
}

void SyncManager::setMaxOrphans(size_t max) {
    if (blockchain_sync_) {
        blockchain_sync_->setMaxOrphans(max);
    }
}

size_t SyncManager::getMaxOrphans() const {
    return blockchain_sync_ ? blockchain_sync_->getMaxOrphans() : 0;
}

void SyncManager::setSyncTimeout(std::chrono::seconds timeout) {
    if (blockchain_sync_) {
        blockchain_sync_->setSyncTimeout(timeout);
    }
}

std::chrono::seconds SyncManager::getSyncTimeout() const {
    return blockchain_sync_ ? blockchain_sync_->getSyncTimeout() : std::chrono::seconds(0);
}

void SyncManager::setProgressCallback(const ProgressCallback& callback) {
    progress_callback_ = callback;
    if (blockchain_sync_) {
        blockchain_sync_->setProgressCallback(callback);
    }
}

void SyncManager::setErrorCallback(const ErrorCallback& callback) {
    error_callback_ = callback;
    if (blockchain_sync_) {
        blockchain_sync_->setErrorCallback(callback);
    }
}

void SyncManager::setCompleteCallback(const CompleteCallback& callback) {
    complete_callback_ = callback;
    if (blockchain_sync_) {
        blockchain_sync_->setCompleteCallback(callback);
    }
}

SyncStats SyncManager::getStats() const {
    return blockchain_sync_ ? blockchain_sync_->getStats() : SyncStats();
}

uint32_t SyncManager::getCurrentHeight() const {
    return blockchain_sync_ ? blockchain_sync_->getCurrentHeight() : 0;
}

uint32_t SyncManager::getTargetHeight() const {
    return blockchain_sync_ ? blockchain_sync_->getTargetHeight() : 0;
}

double SyncManager::getSyncProgress() const {
    return blockchain_sync_ ? blockchain_sync_->getSyncProgress() : 0.0;
}

bool SyncManager::requestBlocks(const std::vector<uint256>& block_hashes) {
    return blockchain_sync_ ? blockchain_sync_->requestBlocks(block_hashes) : false;
}

bool SyncManager::requestBlocksFromHeight(uint32_t start_height, uint32_t count) {
    return blockchain_sync_ ? blockchain_sync_->requestBlocksFromHeight(start_height, count) : false;
}

bool SyncManager::processBlock(const Block& block) {
    return blockchain_sync_ ? blockchain_sync_->processBlock(block) : false;
}

bool SyncManager::isBlockInChain(const uint256& block_hash) const {
    return blockchain_sync_ ? blockchain_sync_->isBlockInChain(block_hash) : false;
}

bool SyncManager::isBlockOrphan(const uint256& block_hash) const {
    return blockchain_sync_ ? blockchain_sync_->isBlockOrphan(block_hash) : false;
}

std::vector<uint256> SyncManager::getOrphanBlocks() const {
    return blockchain_sync_ ? blockchain_sync_->getOrphanBlocks() : std::vector<uint256>();
}

bool SyncManager::connectOrphanBlocks() {
    return blockchain_sync_ ? blockchain_sync_->connectOrphanBlocks() : false;
}

bool SyncManager::initializeGenesisBlock() {
    return blockchain_sync_ ? blockchain_sync_->initializeGenesisBlock() : false;
}

std::vector<PeerId> SyncManager::getConnectedPeers() const {
    return peer_manager_ ? peer_manager_->getConnectedPeers() : std::vector<PeerId>();
}

std::vector<PeerId> SyncManager::getHandshakedPeers() const {
    return peer_manager_ ? peer_manager_->getHandshakedPeers() : std::vector<PeerId>();
}

size_t SyncManager::getConnectedPeerCount() const {
    return peer_manager_ ? peer_manager_->getConnectedPeerCount() : 0;
}

DBStats SyncManager::getDatabaseStats() const {
    return database_ ? database_->getStats() : DBStats();
}

bool SyncManager::compactDatabase() {
    if (!database_) return false;
    
    LOG_INFO("Compacting database...");
    bool result = database_->compact();
    if (result) {
        LOG_INFO("Database compaction completed");
    } else {
        LOG_ERROR("Database compaction failed");
    }
    return result;
}

bool SyncManager::repairDatabase() {
    if (!database_) return false;
    
    LOG_INFO("Repairing database...");
    bool result = database_->repair();
    if (result) {
        LOG_INFO("Database repair completed");
    } else {
        LOG_ERROR("Database repair failed");
    }
    return result;
}

void SyncManager::setupCallbacks() {
    if (!peer_manager_) return;
    
    // Set up peer callbacks
    peer_manager_->setPeerConnectCallback([this](PeerId peer_id, bool success) {
        handlePeerConnect(peer_id, success);
    });
    
    peer_manager_->setPeerDisconnectCallback([this](PeerId peer_id) {
        handlePeerDisconnect(peer_id);
    });
    
    peer_manager_->setMessageCallback([this](PeerId peer_id, MessageType type, const std::vector<uint8_t>& payload) {
        handlePeerMessage(peer_id, type, payload);
    });
}

void SyncManager::handlePeerConnect(PeerId peer_id, bool success) {
    if (success) {
        LOG_INFO("Peer {} connected", peer_id);
        
        // Send version message
        auto peer = peer_manager_->getPeer(peer_id);
        if (peer) {
            VersionMessage version;
            version.version = config_.protocol_version;
            version.services = 1; // NODE_NETWORK
            version.timestamp = getCurrentTimestamp();
            version.addr_recv_services = 1;
            version.addr_recv_port = config_.bitcoin_port;
            version.addr_from_services = 1;
            version.addr_from_port = config_.local_port;
            version.nonce = 0; // Will be set by peer
            version.user_agent = config_.user_agent;
            version.start_height = getCurrentHeight();
            version.relay = true;
            
            peer->sendVersion(version);
        }
    } else {
        LOG_WARN("Failed to connect peer {}", peer_id);
    }
}

void SyncManager::handlePeerDisconnect(PeerId peer_id) {
    LOG_INFO("Peer {} disconnected", peer_id);
}

void SyncManager::handlePeerMessage(PeerId peer_id, MessageType type, const std::vector<uint8_t>& payload) {
    // Forward to blockchain sync
    if (blockchain_sync_) {
        // The blockchain sync will handle the message
        // This is just a placeholder for additional processing
    }
}

void SyncManager::startPeerDiscovery() {
    if (peer_discovery_) {
        peer_discovery_->startDiscovery();
        LOG_INFO("Started peer discovery");
    }
}

void SyncManager::stopPeerDiscovery() {
    if (peer_discovery_) {
        peer_discovery_->stopDiscovery();
        LOG_INFO("Stopped peer discovery");
    }
}

void SyncManager::startPeerConnections() {
    connectToSeedNodes();
}

void SyncManager::connectToSeedNodes() {
    if (!peer_manager_) return;
    
    LOG_INFO("Connecting to seed nodes...");
    
    for (const auto& seed : config_.seed_nodes) {
        size_t colon_pos = seed.find(':');
        if (colon_pos != std::string::npos) {
            std::string host = seed.substr(0, colon_pos);
            uint16_t port = static_cast<uint16_t>(std::stoi(seed.substr(colon_pos + 1)));
            
            PeerId peer_id = peer_manager_->addPeer(host, port);
            if (peer_id != 0) {
                peer_manager_->connectToPeer(peer_id);
            }
        }
    }
}

void SyncManager::monitorSync() {
    LOG_INFO("Started sync monitoring");
    
    auto last_status_time = std::chrono::steady_clock::now();
    const auto status_interval = std::chrono::seconds(30);
    
    while (should_monitor_) {
        try {
            auto now = std::chrono::steady_clock::now();
            
            // Print status periodically
            if (now - last_status_time >= status_interval) {
                printSyncStatus();
                last_status_time = now;
            }
            
            // Check for errors
            if (getConnectedPeerCount() == 0 && isSyncing()) {
                LOG_WARN("No peers connected, attempting to reconnect...");
                connectToSeedNodes();
            }
            
            // Small delay
            std::this_thread::sleep_for(std::chrono::seconds(1));
            
        } catch (const std::exception& e) {
            LOG_ERROR("Error in sync monitoring: {}", e.what());
            std::this_thread::sleep_for(std::chrono::seconds(5));
        }
    }
    
    LOG_INFO("Stopped sync monitoring");
}

void SyncManager::printSyncStatus() {
    if (!isSyncing()) {
        return;
    }
    
    auto stats = getStats();
    auto db_stats = getDatabaseStats();
    
    LOG_INFO("Sync Status:");
    LOG_INFO("  Height: {}/{} ({:.2f}%)", 
             stats.current_height, stats.target_height, getSyncProgress() * 100.0);
    LOG_INFO("  Blocks: {} downloaded, {} processed", 
             stats.blocks_downloaded, stats.blocks_processed);
    LOG_INFO("  Transactions: {} processed", stats.transactions_processed);
    LOG_INFO("  Peers: {} connected, {} handshaked", 
             getConnectedPeerCount(), getHandshakedPeers().size());
    LOG_INFO("  Database: {} blocks, {} txs, {} orphans", 
             db_stats.block_count, db_stats.tx_count, db_stats.orphan_count);
    
    if (stats.blocks_downloaded > 0) {
        auto duration = std::chrono::steady_clock::now() - stats.start_time;
        auto seconds = std::chrono::duration_cast<std::chrono::seconds>(duration).count();
        double blocks_per_second = static_cast<double>(stats.blocks_downloaded) / seconds;
        LOG_INFO("  Speed: {:.2f} blocks/sec", blocks_per_second);
    }
}

} // namespace BitcoinCrawler
