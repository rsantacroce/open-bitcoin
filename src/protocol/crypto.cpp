#include "protocol/crypto.h"
#include "utils/logger.h"
#include <openssl/sha.h>
#include <openssl/ripemd.h>
#include <algorithm>
#include <sstream>

namespace BitcoinCrawler {

uint256 sha256(const uint8_t* data, size_t size) {
    uint256 hash;
    SHA256(data, size, hash.data());
    return hash;
}

uint256 sha256(const std::vector<uint8_t>& data) {
    return sha256(data.data(), data.size());
}

uint256 sha256(const std::string& data) {
    return sha256(reinterpret_cast<const uint8_t*>(data.c_str()), data.length());
}

uint256 doubleSha256(const uint8_t* data, size_t size) {
    uint256 first_hash = sha256(data, size);
    return sha256(first_hash.data(), first_hash.size());
}

uint256 doubleSha256(const std::vector<uint8_t>& data) {
    return doubleSha256(data.data(), data.size());
}

uint256 doubleSha256(const std::string& data) {
    return doubleSha256(reinterpret_cast<const uint8_t*>(data.c_str()), data.length());
}

uint160 ripemd160(const uint8_t* data, size_t size) {
    uint160 hash;
    RIPEMD160(data, size, hash.data());
    return hash;
}

uint160 ripemd160(const std::vector<uint8_t>& data) {
    return ripemd160(data.data(), data.size());
}

uint160 ripemd160(const std::string& data) {
    return ripemd160(reinterpret_cast<const uint8_t*>(data.c_str()), data.length());
}

uint160 hash160(const uint8_t* data, size_t size) {
    uint256 sha_hash = sha256(data, size);
    return ripemd160(sha_hash.data(), sha_hash.size());
}

uint160 hash160(const std::vector<uint8_t>& data) {
    return hash160(data.data(), data.size());
}

uint160 hash160(const std::string& data) {
    return hash160(reinterpret_cast<const uint8_t*>(data.c_str()), data.length());
}

uint256 calculateMerkleRoot(const std::vector<uint256>& hashes) {
    if (hashes.empty()) {
        return uint256{};
    }
    
    if (hashes.size() == 1) {
        return hashes[0];
    }
    
    std::vector<uint256> current_level = hashes;
    
    while (current_level.size() > 1) {
        std::vector<uint256> next_level;
        next_level.reserve((current_level.size() + 1) / 2);
        
        for (size_t i = 0; i < current_level.size(); i += 2) {
            std::vector<uint8_t> combined(64);
            
            // Copy first hash
            std::copy(current_level[i].begin(), current_level[i].end(), combined.begin());
            
            // Copy second hash (or duplicate first if odd number)
            if (i + 1 < current_level.size()) {
                std::copy(current_level[i + 1].begin(), current_level[i + 1].end(), combined.begin() + 32);
            } else {
                std::copy(current_level[i].begin(), current_level[i].end(), combined.begin() + 32);
            }
            
            next_level.push_back(doubleSha256(combined));
        }
        
        current_level = std::move(next_level);
    }
    
    return current_level[0];
}

uint256 calculateMerkleRoot(const std::vector<Transaction>& transactions) {
    std::vector<uint256> tx_hashes;
    tx_hashes.reserve(transactions.size());
    
    for (const auto& tx : transactions) {
        tx_hashes.push_back(calculateTxHash(tx));
    }
    
    return calculateMerkleRoot(tx_hashes);
}

uint256 calculateTxHash(const Transaction& tx) {
    // Serialize transaction for hashing
    Serializer ser;
    ser.writeTransaction(tx);
    return doubleSha256(ser.getData());
}

uint256 calculateBlockHash(const BlockHeader& header) {
    // Serialize block header for hashing
    Serializer ser;
    ser.writeBlockHeader(header);
    return doubleSha256(ser.getData());
}

std::string hashToAddress(const uint160& hash, bool testnet) {
    // This is a simplified implementation for P2PKH addresses
    // In a real implementation, you'd need proper base58check encoding
    std::vector<uint8_t> address_bytes;
    
    if (testnet) {
        address_bytes.push_back(0x6F); // Testnet version byte
    } else {
        address_bytes.push_back(0x00); // Mainnet version byte
    }
    
    address_bytes.insert(address_bytes.end(), hash.begin(), hash.end());
    
    // Calculate checksum
    uint256 checksum = doubleSha256(address_bytes);
    address_bytes.insert(address_bytes.end(), checksum.begin(), checksum.begin() + 4);
    
    return base58Encode(address_bytes);
}

uint160 addressToHash(const std::string& address) {
    // This is a simplified implementation
    // In a real implementation, you'd need proper base58check decoding
    std::vector<uint8_t> decoded = base58Decode(address);
    
    if (decoded.size() < 25) {
        throw std::runtime_error("Invalid address length");
    }
    
    // Verify checksum
    std::vector<uint8_t> payload(decoded.begin(), decoded.end() - 4);
    std::vector<uint8_t> checksum(decoded.end() - 4, decoded.end());
    
    uint256 calculated_checksum = doubleSha256(payload);
    if (!std::equal(checksum.begin(), checksum.end(), calculated_checksum.begin())) {
        throw std::runtime_error("Invalid address checksum");
    }
    
    // Extract hash (skip version byte)
    uint160 hash;
    std::copy(decoded.begin() + 1, decoded.end() - 4, hash.begin());
    return hash;
}

std::string base58Encode(const std::vector<uint8_t>& data) {
    const std::string alphabet = "123456789ABCDEFGHJKLMNPQRSTUVWXYZabcdefghijkmnopqrstuvwxyz";
    
    std::vector<uint8_t> digits;
    digits.reserve(data.size() * 138 / 100 + 1); // log(256) / log(58) ≈ 1.37
    
    // Convert to base58
    for (uint8_t byte : data) {
        uint32_t carry = byte;
        for (size_t i = 0; i < digits.size(); ++i) {
            carry += 256 * digits[i];
            digits[i] = carry % 58;
            carry /= 58;
        }
        while (carry > 0) {
            digits.push_back(carry % 58);
            carry /= 58;
        }
    }
    
    // Handle leading zeros
    for (size_t i = 0; i < data.size() && data[i] == 0; ++i) {
        digits.push_back(0);
    }
    
    // Convert to string
    std::string result;
    result.reserve(digits.size());
    for (auto it = digits.rbegin(); it != digits.rend(); ++it) {
        result += alphabet[*it];
    }
    
    return result;
}

std::vector<uint8_t> base58Decode(const std::string& encoded) {
    const std::string alphabet = "123456789ABCDEFGHJKLMNPQRSTUVWXYZabcdefghijkmnopqrstuvwxyz";
    
    std::vector<uint8_t> result;
    result.reserve(encoded.length() * 733 / 1000 + 1); // log(58) / log(256) ≈ 0.73
    
    // Convert from base58
    for (char c : encoded) {
        size_t pos = alphabet.find(c);
        if (pos == std::string::npos) {
            throw std::runtime_error("Invalid base58 character");
        }
        
        uint32_t carry = pos;
        for (size_t i = 0; i < result.size(); ++i) {
            carry += 58 * result[i];
            result[i] = carry % 256;
            carry /= 256;
        }
        while (carry > 0) {
            result.push_back(carry % 256);
            carry /= 256;
        }
    }
    
    // Handle leading zeros
    for (size_t i = 0; i < encoded.length() && encoded[i] == '1'; ++i) {
        result.push_back(0);
    }
    
    std::reverse(result.begin(), result.end());
    return result;
}

uint32_t calculateChecksum(const std::vector<uint8_t>& data) {
    if (data.empty()) {
        return 0;
    }
    
    uint256 hash = doubleSha256(data);
    return static_cast<uint32_t>(hash[0]) |
           (static_cast<uint32_t>(hash[1]) << 8) |
           (static_cast<uint32_t>(hash[2]) << 16) |
           (static_cast<uint32_t>(hash[3]) << 24);
}

bool verifyChecksum(const std::vector<uint8_t>& data, uint32_t checksum) {
    return calculateChecksum(data) == checksum;
}

uint256 bitcoinHash(const std::vector<uint8_t>& data) {
    return doubleSha256(data);
}

uint256 bitcoinHash(const uint8_t* data, size_t size) {
    return doubleSha256(data, size);
}

} // namespace BitcoinCrawler
