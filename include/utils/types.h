#pragma once

#include <cstdint>
#include <vector>
#include <string>
#include <array>
#include <chrono>

namespace BitcoinCrawler {

// Bitcoin-specific type definitions
using uint256 = std::array<uint8_t, 32>;  // 256-bit hash
using uint160 = std::array<uint8_t, 20>;  // 160-bit hash
using uint128 = std::array<uint8_t, 16>;  // 128-bit hash

// Network types
using PeerId = uint32_t;
using BlockHeight = uint32_t;
using Timestamp = uint32_t;

// Bitcoin protocol constants
constexpr uint32_t BITCOIN_MAGIC_MAINNET = 0xD9B4BEF9;
constexpr uint32_t BITCOIN_MAGIC_TESTNET = 0x0709110B;
constexpr uint32_t BITCOIN_MAGIC_REGTEST = 0xDAB5BFFA;

constexpr uint32_t PROTOCOL_VERSION = 70015;
constexpr uint32_t MIN_PROTOCOL_VERSION = 70001;

constexpr size_t MAX_MESSAGE_SIZE = 0x02000000;  // 32MB
constexpr size_t MAX_GETDATA_SIZE = 1000;
constexpr size_t MAX_INV_SIZE = 50000;

// Block and transaction limits
constexpr size_t MAX_BLOCK_SIZE = 1000000;  // 1MB
constexpr size_t MAX_TX_SIZE = 100000;      // 100KB
constexpr size_t MAX_SCRIPT_SIZE = 10000;   // 10KB

// Time constants
constexpr std::chrono::seconds BLOCK_TIME{600};  // 10 minutes average
constexpr std::chrono::seconds PING_INTERVAL{20 * 60};  // 20 minutes
constexpr std::chrono::seconds PEER_TIMEOUT{90 * 60};   // 90 minutes

// Utility functions
std::string toHex(const uint8_t* data, size_t size);
std::string toHex(const std::vector<uint8_t>& data);
std::string toHex(const uint256& hash);

std::vector<uint8_t> fromHex(const std::string& hex);
uint256 fromHexToHash(const std::string& hex);

// Endianness conversion
uint32_t hton32(uint32_t host);
uint32_t ntoh32(uint32_t net);
uint64_t hton64(uint64_t host);
uint64_t ntoh64(uint64_t net);

// Time utilities
Timestamp getCurrentTimestamp();
std::chrono::system_clock::time_point timestampToTimePoint(Timestamp timestamp);
Timestamp timePointToTimestamp(const std::chrono::system_clock::time_point& tp);

} // namespace BitcoinCrawler
