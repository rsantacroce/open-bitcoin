#pragma once

#include "protocol/messages.h"
#include "storage/database.h"
#include "network/peer.h"
#include "utils/types.h"
#include <memory>
#include <vector>
#include <unordered_map>
#include <unordered_set>
#include <queue>
#include <mutex>
#include <atomic>
#include <thread>
#include <chrono>
#include <functional>

namespace BitcoinCrawler {

struct SyncStats {
    uint32_t blocks_downloaded;
    uint32_t blocks_processed;
    uint32_t transactions_processed;
    uint32_t current_height;
    uint32_t target_height;
    uint64_t bytes_downloaded;
    std::chrono::steady_clock::time_point start_time;
    std::chrono::steady_clock::time_point last_block_time;
    
    SyncStats() : blocks_downloaded(0), blocks_processed(0), transactions_processed(0),
                  current_height(0), target_height(0), bytes_downloaded(0),
                  start_time(std::chrono::steady_clock::now()),
                  last_block_time(std::chrono::steady_clock::now()) {}
};

class BlockchainSync {
public:
    using ProgressCallback = std::function<void(const SyncStats&)>;
    using ErrorCallback = std::function<void(const std::string&)>;
    using CompleteCallback = std::function<void()>;
    
    BlockchainSync(std::shared_ptr<PeerManager> peer_manager, 
                   std::shared_ptr<DBOperations> database);
    ~BlockchainSync();
    
    // Sync control
    void startSync();
    void stopSync();
    void pauseSync();
    void resumeSync();
    bool isSyncing() const { return syncing_; }
    bool isPaused() const { return paused_; }
    
    // Configuration
    void setBatchSize(uint32_t size) { batch_size_ = size; }
    uint32_t getBatchSize() const { return batch_size_; }
    
    void setMaxOrphans(size_t max) { max_orphans_ = max; }
    size_t getMaxOrphans() const { return max_orphans_; }
    
    void setSyncTimeout(std::chrono::seconds timeout) { sync_timeout_ = timeout; }
    std::chrono::seconds getSyncTimeout() const { return sync_timeout_; }
    
    // Callbacks
    void setProgressCallback(const ProgressCallback& callback) { progress_callback_ = callback; }
    void setErrorCallback(const ErrorCallback& callback) { error_callback_ = callback; }
    void setCompleteCallback(const CompleteCallback& callback) { complete_callback_ = callback; }
    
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
    static Block getGenesisBlock();
    bool initializeGenesisBlock();
    
private:
    void syncLoop();
    void processMessage(PeerId peer_id, MessageType type, const std::vector<uint8_t>& payload);
    void handleBlockMessage(PeerId peer_id, const Block& block);
    void handleInvMessage(PeerId peer_id, const InvMessage& inv);
    void handleHeadersMessage(PeerId peer_id, const std::vector<BlockHeader>& headers);
    
    bool requestNextBlocks();
    bool requestBlocksFromPeer(PeerId peer_id, const std::vector<uint256>& block_hashes);
    bool processBlockInternal(const Block& block);
    bool validateBlock(const Block& block);
    bool connectBlock(const Block& block);
    bool disconnectBlock(const Block& block);
    
    void updateChainTip(const uint256& block_hash, uint32_t height);
    void addOrphanBlock(const Block& block);
    void removeOrphanBlock(const uint256& block_hash);
    void cleanupOrphans();
    
    void updateProgress();
    void notifyProgress();
    void notifyError(const std::string& error);
    void notifyComplete();
    
    std::shared_ptr<PeerManager> peer_manager_;
    std::shared_ptr<DBOperations> database_;
    
    // Sync state
    std::atomic<bool> syncing_;
    std::atomic<bool> paused_;
    std::atomic<bool> should_stop_;
    std::thread sync_thread_;
    
    // Configuration
    std::atomic<uint32_t> batch_size_;
    std::atomic<size_t> max_orphans_;
    std::chrono::seconds sync_timeout_;
    
    // Statistics
    mutable std::mutex stats_mutex_;
    SyncStats stats_;
    
    // Chain state
    mutable std::mutex chain_mutex_;
    uint256 current_tip_;
    uint32_t current_height_;
    std::unordered_set<uint256> processed_blocks_;
    std::unordered_map<uint256, Block> orphan_blocks_;
    std::queue<uint256> pending_blocks_;
    
    // Peer state
    std::unordered_map<PeerId, std::chrono::steady_clock::time_point> peer_last_request_;
    std::unordered_map<PeerId, std::vector<uint256>> peer_pending_requests_;
    
    // Callbacks
    ProgressCallback progress_callback_;
    ErrorCallback error_callback_;
    CompleteCallback complete_callback_;
    
    // Thread safety
    mutable std::mutex request_mutex_;
    mutable std::mutex orphan_mutex_;
};

class SyncManager {
public:
    using ProgressCallback = std::function<void(const SyncStats&)>;
    using ErrorCallback = std::function<void(const std::string&)>;
    using CompleteCallback = std::function<void()>;
    
    SyncManager(std::shared_ptr<PeerManager> peer_manager, 
                std::shared_ptr<DBOperations> database);
    ~SyncManager();
    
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
    
private:
    std::unique_ptr<BlockchainSync> sync_;
};

} // namespace BitcoinCrawler
