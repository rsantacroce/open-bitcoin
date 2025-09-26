#pragma once

#include "utils/types.h"
#include <vector>
#include <string>
#include <array>
#include <cstdint>

namespace BitcoinCrawler {

// Bitcoin message types
enum class MessageType : uint32_t {
    VERSION = 0x76657273696F6E,  // "version"
    VERACK = 0x6B6361726576,     // "verack"
    ADDR = 0x64647261,           // "addr"
    INV = 0x766E69,              // "inv"
    GETDATA = 0x61746164746567,  // "getdata"
    GETBLOCKS = 0x736B636F6C62746567, // "getblocks"
    GETHEADERS = 0x736472616568746567, // "getheaders"
    TX = 0x7874,                 // "tx"
    BLOCK = 0x6B636F6C62,        // "block"
    HEADERS = 0x736472616568,    // "headers"
    GETADDR = 0x64647261746567,  // "getaddr"
    MEMPOOL = 0x6F6C65706D656D,  // "mempool"
    PING = 0x676E6970,           // "ping"
    PONG = 0x676E6F70,           // "pong"
    REJECT = 0x7463656A6572,     // "reject"
    SENDHEADERS = 0x736472616865646E6573, // "sendheaders"
    FEEFILTER = 0x7265746C6966656566,     // "feefilter"
    SENDCMPCT = 0x7463706D636E6573,       // "sendcmpct"
    CMPCTBLOCK = 0x6B636F6C627463706D63,  // "cmpctblock"
    GETBLOCKTXN = 0x6E7874626C6B6F6C62746567, // "getblocktxn"
    BLOCKTXN = 0x6E7874626C6B6F6C62       // "blocktxn"
};

// Bitcoin message header
struct MessageHeader {
    uint32_t magic;
    char command[12];
    uint32_t length;
    uint32_t checksum;
    
    MessageHeader() : magic(0), length(0), checksum(0) {
        std::fill(command, command + 12, 0);
    }
};

// Version message
struct VersionMessage {
    int32_t version;
    uint64_t services;
    int64_t timestamp;
    uint64_t addr_recv_services;
    std::array<uint8_t, 16> addr_recv_ip;
    uint16_t addr_recv_port;
    uint64_t addr_from_services;
    std::array<uint8_t, 16> addr_from_ip;
    uint16_t addr_from_port;
    uint64_t nonce;
    std::string user_agent;
    int32_t start_height;
    bool relay;
    
    VersionMessage() : version(0), services(0), timestamp(0),
                      addr_recv_services(0), addr_recv_port(0),
                      addr_from_services(0), addr_from_port(0),
                      nonce(0), start_height(0), relay(false) {
        addr_recv_ip.fill(0);
        addr_from_ip.fill(0);
    }
};

// Inventory vector
struct InvVector {
    uint32_t type;
    uint256 hash;
    
    InvVector() : type(0) {}
    InvVector(uint32_t t, const uint256& h) : type(t), hash(h) {}
};

// Inventory message
struct InvMessage {
    std::vector<InvVector> inventory;
};

// GetData message
struct GetDataMessage {
    std::vector<InvVector> inventory;
};

// GetBlocks message
struct GetBlocksMessage {
    int32_t version;
    std::vector<uint256> block_locator_hashes;
    uint256 hash_stop;
    
    GetBlocksMessage() : version(0) {}
};

// Transaction input
struct TxIn {
    uint256 prevout_hash;
    uint32_t prevout_index;
    std::vector<uint8_t> script_sig;
    uint32_t sequence;
    
    TxIn() : prevout_index(0), sequence(0xFFFFFFFF) {}
};

// Transaction output
struct TxOut {
    int64_t value;
    std::vector<uint8_t> script_pubkey;
    
    TxOut() : value(0) {}
};

// Transaction
struct Transaction {
    int32_t version;
    std::vector<TxIn> inputs;
    std::vector<TxOut> outputs;
    uint32_t lock_time;
    uint256 hash;
    
    Transaction() : version(1), lock_time(0) {}
};

// Block header
struct BlockHeader {
    int32_t version;
    uint256 prev_block_hash;
    uint256 merkle_root;
    uint32_t timestamp;
    uint32_t bits;
    uint32_t nonce;
    uint256 hash;
    
    BlockHeader() : version(1), timestamp(0), bits(0), nonce(0) {}
};

// Block
struct Block {
    BlockHeader header;
    std::vector<Transaction> transactions;
    uint256 hash;
    
    Block() {}
};

// Address entry
struct NetworkAddress {
    uint32_t time;
    uint64_t services;
    std::array<uint8_t, 16> ip;
    uint16_t port;
    
    NetworkAddress() : time(0), services(0), port(0) {
        ip.fill(0);
    }
};

// Address message
struct AddrMessage {
    std::vector<NetworkAddress> addresses;
};

// Ping message
struct PingMessage {
    uint64_t nonce;
    
    PingMessage() : nonce(0) {}
};

// Pong message
struct PongMessage {
    uint64_t nonce;
    
    PongMessage() : nonce(0) {}
};

// Utility functions
std::string messageTypeToString(MessageType type);
MessageType stringToMessageType(const std::string& str);
uint32_t calculateChecksum(const std::vector<uint8_t>& data);

} // namespace BitcoinCrawler
