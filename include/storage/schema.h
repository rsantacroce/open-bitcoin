#pragma once

#include "utils/types.h"
#include "protocol/messages.h"
#include <string>
#include <vector>
#include <array>

namespace BitcoinCrawler {

// Database key prefixes
namespace DBKeys {
    constexpr char BLOCK_PREFIX = 'B';
    constexpr char TX_PREFIX = 'T';
    constexpr char BLOCK_INDEX_PREFIX = 'I';
    constexpr char CHAIN_TIP_PREFIX = 'C';
    constexpr char UTXO_PREFIX = 'U';
    constexpr char ORPHAN_PREFIX = 'O';
    constexpr char PEER_PREFIX = 'P';
    constexpr char CONFIG_PREFIX = 'F';
}

// Database key builders
class DBKeyBuilder {
public:
    static std::string blockKey(const uint256& block_hash);
    static std::string txKey(const uint256& tx_hash);
    static std::string blockIndexKey(BlockHeight height);
    static std::string chainTipKey();
    static std::string utxoKey(const uint256& tx_hash, uint32_t output_index);
    static std::string orphanKey(const uint256& block_hash);
    static std::string peerKey(const std::string& address);
    static std::string configKey(const std::string& name);
};

// Database value serialization
class DBValueBuilder {
public:
    // Block serialization
    static std::vector<uint8_t> serializeBlock(const Block& block);
    static Block deserializeBlock(const std::vector<uint8_t>& data);
    
    // Transaction serialization
    static std::vector<uint8_t> serializeTransaction(const Transaction& tx);
    static Transaction deserializeTransaction(const std::vector<uint8_t>& data);
    
    // Block index serialization
    static std::vector<uint8_t> serializeBlockIndex(const uint256& block_hash, 
                                                   const uint256& prev_hash,
                                                   uint32_t height,
                                                   uint32_t timestamp);
    static struct BlockIndexInfo {
        uint256 block_hash;
        uint256 prev_hash;
        uint32_t height;
        uint32_t timestamp;
    } deserializeBlockIndex(const std::vector<uint8_t>& data);
    
    // Chain tip serialization
    static std::vector<uint8_t> serializeChainTip(const uint256& block_hash, uint32_t height);
    static struct ChainTipInfo {
        uint256 block_hash;
        uint32_t height;
    } deserializeChainTip(const std::vector<uint8_t>& data);
    
    // UTXO serialization
    static std::vector<uint8_t> serializeUTXO(const TxOut& output, uint32_t height);
    static struct UTXOInfo {
        TxOut output;
        uint32_t height;
    } deserializeUTXO(const std::vector<uint8_t>& data);
    
    // Orphan block serialization
    static std::vector<uint8_t> serializeOrphan(const Block& block, uint32_t timestamp);
    static struct OrphanInfo {
        Block block;
        uint32_t timestamp;
    } deserializeOrphan(const std::vector<uint8_t>& data);
    
    // Peer serialization
    static std::vector<uint8_t> serializePeer(const std::string& host, uint16_t port, 
                                            uint64_t services, uint32_t last_seen);
    static struct PeerInfo {
        std::string host;
        uint16_t port;
        uint64_t services;
        uint32_t last_seen;
    } deserializePeer(const std::vector<uint8_t>& data);
    
    // Config serialization
    static std::vector<uint8_t> serializeConfig(const std::string& value);
    static std::string deserializeConfig(const std::vector<uint8_t>& data);
};

// Database statistics
struct DBStats {
    size_t block_count;
    size_t tx_count;
    size_t utxo_count;
    size_t orphan_count;
    size_t peer_count;
    uint64_t total_size;
    uint32_t chain_height;
    uint256 chain_tip;
    
    DBStats() : block_count(0), tx_count(0), utxo_count(0), 
                orphan_count(0), peer_count(0), total_size(0), 
                chain_height(0) {}
};

// Database operations interface
class DBOperations {
public:
    virtual ~DBOperations() = default;
    
    // Block operations
    virtual bool storeBlock(const Block& block) = 0;
    virtual bool getBlock(const uint256& block_hash, Block& block) = 0;
    virtual bool hasBlock(const uint256& block_hash) = 0;
    virtual bool removeBlock(const uint256& block_hash) = 0;
    
    // Transaction operations
    virtual bool storeTransaction(const Transaction& tx) = 0;
    virtual bool getTransaction(const uint256& tx_hash, Transaction& tx) = 0;
    virtual bool hasTransaction(const uint256& tx_hash) = 0;
    virtual bool removeTransaction(const uint256& tx_hash) = 0;
    
    // Block index operations
    virtual bool storeBlockIndex(BlockHeight height, const uint256& block_hash,
                                const uint256& prev_hash, uint32_t timestamp) = 0;
    virtual bool getBlockIndex(BlockHeight height, uint256& block_hash) = 0;
    virtual bool getBlockIndexInfo(BlockHeight height, DBValueBuilder::BlockIndexInfo& info) = 0;
    virtual bool hasBlockIndex(BlockHeight height) = 0;
    
    // Chain operations
    virtual bool storeChainTip(const uint256& block_hash, uint32_t height) = 0;
    virtual bool getChainTip(uint256& block_hash, uint32_t& height) = 0;
    virtual uint32_t getChainHeight() = 0;
    
    // UTXO operations
    virtual bool storeUTXO(const uint256& tx_hash, uint32_t output_index, 
                          const TxOut& output, uint32_t height) = 0;
    virtual bool getUTXO(const uint256& tx_hash, uint32_t output_index, 
                        TxOut& output, uint32_t& height) = 0;
    virtual bool hasUTXO(const uint256& tx_hash, uint32_t output_index) = 0;
    virtual bool removeUTXO(const uint256& tx_hash, uint32_t output_index) = 0;
    
    // Orphan operations
    virtual bool storeOrphan(const Block& block, uint32_t timestamp) = 0;
    virtual bool getOrphan(const uint256& block_hash, Block& block, uint32_t& timestamp) = 0;
    virtual bool hasOrphan(const uint256& block_hash) = 0;
    virtual bool removeOrphan(const uint256& block_hash) = 0;
    virtual std::vector<uint256> getOrphanHashes() = 0;
    
    // Peer operations
    virtual bool storePeer(const std::string& host, uint16_t port, 
                          uint64_t services, uint32_t last_seen) = 0;
    virtual bool getPeer(const std::string& address, DBValueBuilder::PeerInfo& info) = 0;
    virtual bool hasPeer(const std::string& address) = 0;
    virtual bool removePeer(const std::string& address) = 0;
    virtual std::vector<std::string> getPeerAddresses() = 0;
    
    // Config operations
    virtual bool storeConfig(const std::string& name, const std::string& value) = 0;
    virtual bool getConfig(const std::string& name, std::string& value) = 0;
    virtual bool hasConfig(const std::string& name) = 0;
    virtual bool removeConfig(const std::string& name) = 0;
    
    // Utility operations
    virtual bool clear() = 0;
    virtual DBStats getStats() = 0;
    virtual bool compact() = 0;
    virtual bool repair() = 0;
};

} // namespace BitcoinCrawler
