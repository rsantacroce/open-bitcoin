#pragma once

#include "sync/blockchain.h"
#include "network/peer.h"
#include "network/discovery.h"
#include "storage/database.h"
#include "config.h"
#include <memory>
#include <atomic>
#include <thread>
#include <chrono>

namespace BitcoinCrawler {

class SyncManager {
public:
    using ProgressCallback = std::function<void(const SyncStats&)>;
    using ErrorCallback = std::function<void(const std::string&)>;
    using CompleteCallback = std::function<void()>;
    
    SyncManager(boost::asio::io_context& io_context);
    ~SyncManager();
    
    // Initialization
    bool initialize(const Config& config);
    void shutdown();
    bool isInitialized() const { return initialized_; }
    
    // Sync control
    void startSync();
    void stopSync();
    void pauseSync();
    void resumeSync();
    bool isSyncing() const;
    bool isPaused() const;
    
    // Configuration
    void setBatchSize(uint32_t size);
    uint32_t getBatchSize() const;
    
    void setMaxOrphans(size_t max);
    size_t getMaxOrphans() const;
    
    void setSyncTimeout(std::chrono::seconds timeout);
    std::chrono::seconds getSyncTimeout() const;
    
    // Callbacks
    void setProgressCallback(const ProgressCallback& callback);
    void setErrorCallback(const ErrorCallback& callback);
    void setCompleteCallback(const CompleteCallback& callback);
    
    // Statistics
    SyncStats getStats() const;
    uint32_t getCurrentHeight() const;
    uint32_t getTargetHeight() const;
    double getSyncProgress() const;
    
    // Manual operations
    bool requestBlocks(const std::vector<uint256>& block_hashes);
    bool requestBlocksFromHeight(uint32_t start_height, uint32_t count);
    bool processBlock(const Block& block);
    
    // Chain management
    bool isBlockInChain(const uint256& block_hash) const;
    bool isBlockOrphan(const uint256& block_hash) const;
    std::vector<uint256> getOrphanBlocks() const;
    bool connectOrphanBlocks();
    
    // Genesis block
    bool initializeGenesisBlock();
    
    // Peer management
    std::vector<PeerId> getConnectedPeers() const;
    std::vector<PeerId> getHandshakedPeers() const;
    size_t getConnectedPeerCount() const;
    
    // Database operations
    DBStats getDatabaseStats() const;
    bool compactDatabase();
    bool repairDatabase();
    
private:
    void setupCallbacks();
    void handlePeerConnect(PeerId peer_id, bool success);
    void handlePeerDisconnect(PeerId peer_id);
    void handlePeerMessage(PeerId peer_id, MessageType type, const std::vector<uint8_t>& payload);
    
    void startPeerDiscovery();
    void stopPeerDiscovery();
    
    void startPeerConnections();
    void connectToSeedNodes();
    
    void monitorSync();
    void printSyncStatus();
    
    boost::asio::io_context& io_context_;
    
    // Components
    std::shared_ptr<PeerManager> peer_manager_;
    std::shared_ptr<PeerDiscovery> peer_discovery_;
    std::shared_ptr<DBOperations> database_;
    std::unique_ptr<BlockchainSync> blockchain_sync_;
    
    // Configuration
    Config config_;
    std::atomic<bool> initialized_;
    
    // Monitoring
    std::thread monitor_thread_;
    std::atomic<bool> should_monitor_;
    
    // Callbacks
    ProgressCallback progress_callback_;
    ErrorCallback error_callback_;
    CompleteCallback complete_callback_;
};

} // namespace BitcoinCrawler
