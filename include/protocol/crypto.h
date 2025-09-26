#pragma once

#include "utils/types.h"
#include <vector>
#include <string>

namespace BitcoinCrawler {

// Hash functions
uint256 sha256(const uint8_t* data, size_t size);
uint256 sha256(const std::vector<uint8_t>& data);
uint256 sha256(const std::string& data);

uint256 doubleSha256(const uint8_t* data, size_t size);
uint256 doubleSha256(const std::vector<uint8_t>& data);
uint256 doubleSha256(const std::string& data);

uint160 ripemd160(const uint8_t* data, size_t size);
uint160 ripemd160(const std::vector<uint8_t>& data);
uint160 ripemd160(const std::string& data);

uint160 hash160(const uint8_t* data, size_t size);
uint160 hash160(const std::vector<uint8_t>& data);
uint160 hash160(const std::string& data);

// Merkle tree functions
uint256 calculateMerkleRoot(const std::vector<uint256>& hashes);
uint256 calculateMerkleRoot(const std::vector<Transaction>& transactions);

// Transaction hash calculation
uint256 calculateTxHash(const Transaction& tx);
uint256 calculateBlockHash(const BlockHeader& header);

// Address generation (for future wallet functionality)
std::string hashToAddress(const uint160& hash, bool testnet = false);
uint160 addressToHash(const std::string& address);

// Base58 encoding/decoding
std::string base58Encode(const std::vector<uint8_t>& data);
std::vector<uint8_t> base58Decode(const std::string& encoded);

// Checksum functions
uint32_t calculateChecksum(const std::vector<uint8_t>& data);
bool verifyChecksum(const std::vector<uint8_t>& data, uint32_t checksum);

// Bitcoin-specific hash functions
uint256 bitcoinHash(const std::vector<uint8_t>& data);
uint256 bitcoinHash(const uint8_t* data, size_t size);

} // namespace BitcoinCrawler
