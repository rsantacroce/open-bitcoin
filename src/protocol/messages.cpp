#include "protocol/messages.h"
#include "utils/logger.h"
#include <cstring>
#include <algorithm>

namespace BitcoinCrawler {

std::string messageTypeToString(MessageType type) {
    switch (type) {
        case MessageType::VERSION: return "version";
        case MessageType::VERACK: return "verack";
        case MessageType::ADDR: return "addr";
        case MessageType::INV: return "inv";
        case MessageType::GETDATA: return "getdata";
        case MessageType::GETBLOCKS: return "getblocks";
        case MessageType::GETHEADERS: return "getheaders";
        case MessageType::TX: return "tx";
        case MessageType::BLOCK: return "block";
        case MessageType::HEADERS: return "headers";
        case MessageType::GETADDR: return "getaddr";
        case MessageType::MEMPOOL: return "mempool";
        case MessageType::PING: return "ping";
        case MessageType::PONG: return "pong";
        case MessageType::REJECT: return "reject";
        case MessageType::SENDHEADERS: return "sendheaders";
        case MessageType::FEEFILTER: return "feefilter";
        case MessageType::SENDCMPCT: return "sendcmpct";
        case MessageType::CMPCTBLOCK: return "cmpctblock";
        case MessageType::GETBLOCKTXN: return "getblocktxn";
        case MessageType::BLOCKTXN: return "blocktxn";
        default: return "unknown";
    }
}

MessageType stringToMessageType(const std::string& str) {
    if (str == "version") return MessageType::VERSION;
    if (str == "verack") return MessageType::VERACK;
    if (str == "addr") return MessageType::ADDR;
    if (str == "inv") return MessageType::INV;
    if (str == "getdata") return MessageType::GETDATA;
    if (str == "getblocks") return MessageType::GETBLOCKS;
    if (str == "getheaders") return MessageType::GETHEADERS;
    if (str == "tx") return MessageType::TX;
    if (str == "block") return MessageType::BLOCK;
    if (str == "headers") return MessageType::HEADERS;
    if (str == "getaddr") return MessageType::GETADDR;
    if (str == "mempool") return MessageType::MEMPOOL;
    if (str == "ping") return MessageType::PING;
    if (str == "pong") return MessageType::PONG;
    if (str == "reject") return MessageType::REJECT;
    if (str == "sendheaders") return MessageType::SENDHEADERS;
    if (str == "feefilter") return MessageType::FEEFILTER;
    if (str == "sendcmpct") return MessageType::SENDCMPCT;
    if (str == "cmpctblock") return MessageType::CMPCTBLOCK;
    if (str == "getblocktxn") return MessageType::GETBLOCKTXN;
    if (str == "blocktxn") return MessageType::BLOCKTXN;
    return MessageType::VERSION; // Default fallback
}

uint32_t calculateChecksum(const std::vector<uint8_t>& data) {
    if (data.empty()) {
        return 0;
    }
    
    // Bitcoin uses double SHA256 for checksum, but only first 4 bytes
    std::vector<uint8_t> hash1(32);
    std::vector<uint8_t> hash2(32);
    
    // First SHA256
    SHA256(data.data(), data.size(), hash1.data());
    
    // Second SHA256
    SHA256(hash1.data(), hash1.size(), hash2.data());
    
    // Return first 4 bytes as little-endian uint32_t
    return static_cast<uint32_t>(hash2[0]) |
           (static_cast<uint32_t>(hash2[1]) << 8) |
           (static_cast<uint32_t>(hash2[2]) << 16) |
           (static_cast<uint32_t>(hash2[3]) << 24);
}

} // namespace BitcoinCrawler
