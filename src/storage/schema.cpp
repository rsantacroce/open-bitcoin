#include "storage/schema.h"
#include "protocol/serialization.h"
#include "protocol/crypto.h"
#include "utils/logger.h"
#include <sstream>

namespace BitcoinCrawler {

// DBKeyBuilder implementation
std::string DBKeyBuilder::blockKey(const uint256& block_hash) {
    std::string key;
    key.reserve(33);
    key.push_back(DBKeys::BLOCK_PREFIX);
    key.append(reinterpret_cast<const char*>(block_hash.data()), 32);
    return key;
}

std::string DBKeyBuilder::txKey(const uint256& tx_hash) {
    std::string key;
    key.reserve(33);
    key.push_back(DBKeys::TX_PREFIX);
    key.append(reinterpret_cast<const char*>(tx_hash.data()), 32);
    return key;
}

std::string DBKeyBuilder::blockIndexKey(BlockHeight height) {
    std::string key;
    key.reserve(5);
    key.push_back(DBKeys::BLOCK_INDEX_PREFIX);
    
    // Store height as big-endian 32-bit integer
    uint32_t be_height = hton32(height);
    key.append(reinterpret_cast<const char*>(&be_height), 4);
    return key;
}

std::string DBKeyBuilder::chainTipKey() {
    std::string key;
    key.reserve(1);
    key.push_back(DBKeys::CHAIN_TIP_PREFIX);
    return key;
}

std::string DBKeyBuilder::utxoKey(const uint256& tx_hash, uint32_t output_index) {
    std::string key;
    key.reserve(37);
    key.push_back(DBKeys::UTXO_PREFIX);
    key.append(reinterpret_cast<const char*>(tx_hash.data()), 32);
    
    // Store output index as big-endian 32-bit integer
    uint32_t be_index = hton32(output_index);
    key.append(reinterpret_cast<const char*>(&be_index), 4);
    return key;
}

std::string DBKeyBuilder::orphanKey(const uint256& block_hash) {
    std::string key;
    key.reserve(33);
    key.push_back(DBKeys::ORPHAN_PREFIX);
    key.append(reinterpret_cast<const char*>(block_hash.data()), 32);
    return key;
}

std::string DBKeyBuilder::peerKey(const std::string& address) {
    std::string key;
    key.reserve(1 + address.length());
    key.push_back(DBKeys::PEER_PREFIX);
    key.append(address);
    return key;
}

std::string DBKeyBuilder::configKey(const std::string& name) {
    std::string key;
    key.reserve(1 + name.length());
    key.push_back(DBKeys::CONFIG_PREFIX);
    key.append(name);
    return key;
}

// DBValueBuilder implementation
std::vector<uint8_t> DBValueBuilder::serializeBlock(const Block& block) {
    Serializer ser;
    ser.writeBlock(block);
    return ser.getData();
}

Block DBValueBuilder::deserializeBlock(const std::vector<uint8_t>& data) {
    Deserializer deser(data);
    return deser.readBlock();
}

std::vector<uint8_t> DBValueBuilder::serializeTransaction(const Transaction& tx) {
    Serializer ser;
    ser.writeTransaction(tx);
    return ser.getData();
}

Transaction DBValueBuilder::deserializeTransaction(const std::vector<uint8_t>& data) {
    Deserializer deser(data);
    return deser.readTransaction();
}

std::vector<uint8_t> DBValueBuilder::serializeBlockIndex(const uint256& block_hash, 
                                                        const uint256& prev_hash,
                                                        uint32_t height,
                                                        uint32_t timestamp) {
    Serializer ser;
    ser.writeHash(block_hash);
    ser.writeHash(prev_hash);
    ser.writeUint32(height);
    ser.writeUint32(timestamp);
    return ser.getData();
}

DBValueBuilder::BlockIndexInfo DBValueBuilder::deserializeBlockIndex(const std::vector<uint8_t>& data) {
    Deserializer deser(data);
    BlockIndexInfo info;
    info.block_hash = deser.readHash();
    info.prev_hash = deser.readHash();
    info.height = deser.readUint32();
    info.timestamp = deser.readUint32();
    return info;
}

std::vector<uint8_t> DBValueBuilder::serializeChainTip(const uint256& block_hash, uint32_t height) {
    Serializer ser;
    ser.writeHash(block_hash);
    ser.writeUint32(height);
    return ser.getData();
}

DBValueBuilder::ChainTipInfo DBValueBuilder::deserializeChainTip(const std::vector<uint8_t>& data) {
    Deserializer deser(data);
    ChainTipInfo info;
    info.block_hash = deser.readHash();
    info.height = deser.readUint32();
    return info;
}

std::vector<uint8_t> DBValueBuilder::serializeUTXO(const TxOut& output, uint32_t height) {
    Serializer ser;
    ser.writeInt64(output.value);
    ser.writeVarString(output.script_pubkey);
    ser.writeUint32(height);
    return ser.getData();
}

DBValueBuilder::UTXOInfo DBValueBuilder::deserializeUTXO(const std::vector<uint8_t>& data) {
    Deserializer deser(data);
    UTXOInfo info;
    info.output.value = deser.readInt64();
    info.output.script_pubkey = deser.readVarBytes();
    info.height = deser.readUint32();
    return info;
}

std::vector<uint8_t> DBValueBuilder::serializeOrphan(const Block& block, uint32_t timestamp) {
    Serializer ser;
    ser.writeBlock(block);
    ser.writeUint32(timestamp);
    return ser.getData();
}

DBValueBuilder::OrphanInfo DBValueBuilder::deserializeOrphan(const std::vector<uint8_t>& data) {
    Deserializer deser(data);
    OrphanInfo info;
    info.block = deser.readBlock();
    info.timestamp = deser.readUint32();
    return info;
}

std::vector<uint8_t> DBValueBuilder::serializePeer(const std::string& host, uint16_t port, 
                                                  uint64_t services, uint32_t last_seen) {
    Serializer ser;
    ser.writeVarString(host);
    ser.writeUint16(port);
    ser.writeUint64(services);
    ser.writeUint32(last_seen);
    return ser.getData();
}

DBValueBuilder::PeerInfo DBValueBuilder::deserializePeer(const std::vector<uint8_t>& data) {
    Deserializer deser(data);
    PeerInfo info;
    info.host = deser.readVarString();
    info.port = deser.readUint16();
    info.services = deser.readUint64();
    info.last_seen = deser.readUint32();
    return info;
}

std::vector<uint8_t> DBValueBuilder::serializeConfig(const std::string& value) {
    Serializer ser;
    ser.writeVarString(value);
    return ser.getData();
}

std::string DBValueBuilder::deserializeConfig(const std::vector<uint8_t>& data) {
    Deserializer deser(data);
    return deser.readVarString();
}

} // namespace BitcoinCrawler
