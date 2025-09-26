#include "protocol/serialization.h"
#include "utils/logger.h"
#include <cstring>
#include <stdexcept>
#include <openssl/sha.h>

namespace BitcoinCrawler {

// Serializer implementation
Serializer::Serializer() : data_() {
    data_.reserve(1024); // Reserve some space
}

Serializer::Serializer(const std::vector<uint8_t>& data) : data_(data) {}

void Serializer::ensureCapacity(size_t additional_bytes) {
    if (data_.size() + additional_bytes > data_.capacity()) {
        data_.reserve(data_.capacity() * 2 + additional_bytes);
    }
}

void Serializer::writeUint8(uint8_t value) {
    ensureCapacity(1);
    data_.push_back(value);
}

void Serializer::writeUint16(uint16_t value) {
    ensureCapacity(2);
    data_.push_back(static_cast<uint8_t>(value & 0xFF));
    data_.push_back(static_cast<uint8_t>((value >> 8) & 0xFF));
}

void Serializer::writeUint32(uint32_t value) {
    ensureCapacity(4);
    data_.push_back(static_cast<uint8_t>(value & 0xFF));
    data_.push_back(static_cast<uint8_t>((value >> 8) & 0xFF));
    data_.push_back(static_cast<uint8_t>((value >> 16) & 0xFF));
    data_.push_back(static_cast<uint8_t>((value >> 24) & 0xFF));
}

void Serializer::writeUint64(uint64_t value) {
    ensureCapacity(8);
    data_.push_back(static_cast<uint8_t>(value & 0xFF));
    data_.push_back(static_cast<uint8_t>((value >> 8) & 0xFF));
    data_.push_back(static_cast<uint8_t>((value >> 16) & 0xFF));
    data_.push_back(static_cast<uint8_t>((value >> 24) & 0xFF));
    data_.push_back(static_cast<uint8_t>((value >> 32) & 0xFF));
    data_.push_back(static_cast<uint8_t>((value >> 40) & 0xFF));
    data_.push_back(static_cast<uint8_t>((value >> 48) & 0xFF));
    data_.push_back(static_cast<uint8_t>((value >> 56) & 0xFF));
}

void Serializer::writeInt32(int32_t value) {
    writeUint32(static_cast<uint32_t>(value));
}

void Serializer::writeInt64(int64_t value) {
    writeUint64(static_cast<uint64_t>(value));
}

void Serializer::writeVarInt(uint64_t value) {
    if (value < 0xFD) {
        writeUint8(static_cast<uint8_t>(value));
    } else if (value <= 0xFFFF) {
        writeUint8(0xFD);
        writeUint16(static_cast<uint16_t>(value));
    } else if (value <= 0xFFFFFFFF) {
        writeUint8(0xFE);
        writeUint32(static_cast<uint32_t>(value));
    } else {
        writeUint8(0xFF);
        writeUint64(value);
    }
}

void Serializer::writeVarString(const std::string& str) {
    writeVarInt(str.length());
    writeBytes(reinterpret_cast<const uint8_t*>(str.c_str()), str.length());
}

void Serializer::writeVarString(const std::vector<uint8_t>& data) {
    writeVarInt(data.size());
    writeBytes(data);
}

void Serializer::writeHash(const uint256& hash) {
    writeBytes(hash.data(), hash.size());
}

void Serializer::writeHash(const uint160& hash) {
    writeBytes(hash.data(), hash.size());
}

void Serializer::writeBytes(const std::vector<uint8_t>& data) {
    writeBytes(data.data(), data.size());
}

void Serializer::writeBytes(const uint8_t* data, size_t size) {
    ensureCapacity(size);
    data_.insert(data_.end(), data, data + size);
}

void Serializer::writeMessageHeader(MessageType type, uint32_t payload_size) {
    MessageHeader header;
    header.magic = hton32(BITCOIN_MAGIC_MAINNET);
    
    std::string cmd = messageTypeToString(type);
    std::strncpy(header.command, cmd.c_str(), 11);
    header.command[11] = '\0';
    
    header.length = hton32(payload_size);
    header.checksum = 0; // Will be calculated later
    
    writeUint32(header.magic);
    writeBytes(reinterpret_cast<const uint8_t*>(header.command), 12);
    writeUint32(header.length);
    writeUint32(header.checksum);
}

void Serializer::writeVersionMessage(const VersionMessage& msg) {
    writeInt32(msg.version);
    writeUint64(msg.services);
    writeInt64(msg.timestamp);
    writeUint64(msg.addr_recv_services);
    writeBytes(msg.addr_recv_ip.data(), 16);
    writeUint16(msg.addr_recv_port);
    writeUint64(msg.addr_from_services);
    writeBytes(msg.addr_from_ip.data(), 16);
    writeUint16(msg.addr_from_port);
    writeUint64(msg.nonce);
    writeVarString(msg.user_agent);
    writeInt32(msg.start_height);
    writeUint8(msg.relay ? 1 : 0);
}

void Serializer::writeInvMessage(const InvMessage& msg) {
    writeVarInt(msg.inventory.size());
    for (const auto& inv : msg.inventory) {
        writeUint32(inv.type);
        writeHash(inv.hash);
    }
}

void Serializer::writeGetDataMessage(const GetDataMessage& msg) {
    writeVarInt(msg.inventory.size());
    for (const auto& inv : msg.inventory) {
        writeUint32(inv.type);
        writeHash(inv.hash);
    }
}

void Serializer::writeGetBlocksMessage(const GetBlocksMessage& msg) {
    writeInt32(msg.version);
    writeVarInt(msg.block_locator_hashes.size());
    for (const auto& hash : msg.block_locator_hashes) {
        writeHash(hash);
    }
    writeHash(msg.hash_stop);
}

void Serializer::writeTransaction(const Transaction& tx) {
    writeInt32(tx.version);
    writeVarInt(tx.inputs.size());
    for (const auto& input : tx.inputs) {
        serializeTxIn(*this, input);
    }
    writeVarInt(tx.outputs.size());
    for (const auto& output : tx.outputs) {
        serializeTxOut(*this, output);
    }
    writeUint32(tx.lock_time);
}

void Serializer::writeBlockHeader(const BlockHeader& header) {
    writeInt32(header.version);
    writeHash(header.prev_block_hash);
    writeHash(header.merkle_root);
    writeUint32(header.timestamp);
    writeUint32(header.bits);
    writeUint32(header.nonce);
}

void Serializer::writeBlock(const Block& block) {
    writeBlockHeader(block.header);
    writeVarInt(block.transactions.size());
    for (const auto& tx : block.transactions) {
        writeTransaction(tx);
    }
}

void Serializer::writeAddrMessage(const AddrMessage& msg) {
    writeVarInt(msg.addresses.size());
    for (const auto& addr : msg.addresses) {
        serializeNetworkAddress(*this, addr);
    }
}

void Serializer::writePingMessage(const PingMessage& msg) {
    writeUint64(msg.nonce);
}

void Serializer::writePongMessage(const PongMessage& msg) {
    writeUint64(msg.nonce);
}

// Deserializer implementation
Deserializer::Deserializer(const std::vector<uint8_t>& data) : data_(data), pos_(0) {}

Deserializer::Deserializer(const uint8_t* data, size_t size) : data_(data, data + size), pos_(0) {}

void Deserializer::checkBounds(size_t bytes_needed) {
    if (pos_ + bytes_needed > data_.size()) {
        throw std::runtime_error("Deserializer: Not enough data to read");
    }
}

uint8_t Deserializer::readUint8() {
    checkBounds(1);
    return data_[pos_++];
}

uint16_t Deserializer::readUint16() {
    checkBounds(2);
    uint16_t value = static_cast<uint16_t>(data_[pos_]) |
                    (static_cast<uint16_t>(data_[pos_ + 1]) << 8);
    pos_ += 2;
    return value;
}

uint32_t Deserializer::readUint32() {
    checkBounds(4);
    uint32_t value = static_cast<uint32_t>(data_[pos_]) |
                    (static_cast<uint32_t>(data_[pos_ + 1]) << 8) |
                    (static_cast<uint32_t>(data_[pos_ + 2]) << 16) |
                    (static_cast<uint32_t>(data_[pos_ + 3]) << 24);
    pos_ += 4;
    return value;
}

uint64_t Deserializer::readUint64() {
    checkBounds(8);
    uint64_t value = static_cast<uint64_t>(data_[pos_]) |
                    (static_cast<uint64_t>(data_[pos_ + 1]) << 8) |
                    (static_cast<uint64_t>(data_[pos_ + 2]) << 16) |
                    (static_cast<uint64_t>(data_[pos_ + 3]) << 24) |
                    (static_cast<uint64_t>(data_[pos_ + 4]) << 32) |
                    (static_cast<uint64_t>(data_[pos_ + 5]) << 40) |
                    (static_cast<uint64_t>(data_[pos_ + 6]) << 48) |
                    (static_cast<uint64_t>(data_[pos_ + 7]) << 56);
    pos_ += 8;
    return value;
}

int32_t Deserializer::readInt32() {
    return static_cast<int32_t>(readUint32());
}

int64_t Deserializer::readInt64() {
    return static_cast<int64_t>(readUint64());
}

uint64_t Deserializer::readVarInt() {
    uint8_t prefix = readUint8();
    if (prefix < 0xFD) {
        return prefix;
    } else if (prefix == 0xFD) {
        return readUint16();
    } else if (prefix == 0xFE) {
        return readUint32();
    } else {
        return readUint64();
    }
}

std::string Deserializer::readVarString() {
    uint64_t length = readVarInt();
    checkBounds(length);
    std::string result(reinterpret_cast<const char*>(data_.data() + pos_), length);
    pos_ += length;
    return result;
}

std::vector<uint8_t> Deserializer::readVarBytes() {
    uint64_t length = readVarInt();
    checkBounds(length);
    std::vector<uint8_t> result(data_.begin() + pos_, data_.begin() + pos_ + length);
    pos_ += length;
    return result;
}

uint256 Deserializer::readHash() {
    checkBounds(32);
    uint256 hash;
    std::copy(data_.begin() + pos_, data_.begin() + pos_ + 32, hash.begin());
    pos_ += 32;
    return hash;
}

uint160 Deserializer::readHash160() {
    checkBounds(20);
    uint160 hash;
    std::copy(data_.begin() + pos_, data_.begin() + pos_ + 20, hash.begin());
    pos_ += 20;
    return hash;
}

std::vector<uint8_t> Deserializer::readBytes(size_t size) {
    checkBounds(size);
    std::vector<uint8_t> result(data_.begin() + pos_, data_.begin() + pos_ + size);
    pos_ += size;
    return result;
}

MessageHeader Deserializer::readMessageHeader() {
    MessageHeader header;
    header.magic = readUint32();
    std::vector<uint8_t> cmd_bytes = readBytes(12);
    std::memcpy(header.command, cmd_bytes.data(), 12);
    header.length = readUint32();
    header.checksum = readUint32();
    return header;
}

VersionMessage Deserializer::readVersionMessage() {
    VersionMessage msg;
    msg.version = readInt32();
    msg.services = readUint64();
    msg.timestamp = readInt64();
    msg.addr_recv_services = readUint64();
    std::vector<uint8_t> ip_bytes = readBytes(16);
    std::copy(ip_bytes.begin(), ip_bytes.end(), msg.addr_recv_ip.begin());
    msg.addr_recv_port = readUint16();
    msg.addr_from_services = readUint64();
    ip_bytes = readBytes(16);
    std::copy(ip_bytes.begin(), ip_bytes.end(), msg.addr_from_ip.begin());
    msg.addr_from_port = readUint16();
    msg.nonce = readUint64();
    msg.user_agent = readVarString();
    msg.start_height = readInt32();
    msg.relay = readUint8() != 0;
    return msg;
}

InvMessage Deserializer::readInvMessage() {
    InvMessage msg;
    uint64_t count = readVarInt();
    msg.inventory.reserve(count);
    for (uint64_t i = 0; i < count; ++i) {
        InvVector inv;
        inv.type = readUint32();
        inv.hash = readHash();
        msg.inventory.push_back(inv);
    }
    return msg;
}

GetDataMessage Deserializer::readGetDataMessage() {
    GetDataMessage msg;
    uint64_t count = readVarInt();
    msg.inventory.reserve(count);
    for (uint64_t i = 0; i < count; ++i) {
        InvVector inv;
        inv.type = readUint32();
        inv.hash = readHash();
        msg.inventory.push_back(inv);
    }
    return msg;
}

GetBlocksMessage Deserializer::readGetBlocksMessage() {
    GetBlocksMessage msg;
    msg.version = readInt32();
    uint64_t count = readVarInt();
    msg.block_locator_hashes.reserve(count);
    for (uint64_t i = 0; i < count; ++i) {
        msg.block_locator_hashes.push_back(readHash());
    }
    msg.hash_stop = readHash();
    return msg;
}

Transaction Deserializer::readTransaction() {
    Transaction tx;
    tx.version = readInt32();
    
    uint64_t input_count = readVarInt();
    tx.inputs.reserve(input_count);
    for (uint64_t i = 0; i < input_count; ++i) {
        tx.inputs.push_back(deserializeTxIn(*this));
    }
    
    uint64_t output_count = readVarInt();
    tx.outputs.reserve(output_count);
    for (uint64_t i = 0; i < output_count; ++i) {
        tx.outputs.push_back(deserializeTxOut(*this));
    }
    
    tx.lock_time = readUint32();
    return tx;
}

BlockHeader Deserializer::readBlockHeader() {
    BlockHeader header;
    header.version = readInt32();
    header.prev_block_hash = readHash();
    header.merkle_root = readHash();
    header.timestamp = readUint32();
    header.bits = readUint32();
    header.nonce = readUint32();
    return header;
}

Block Deserializer::readBlock() {
    Block block;
    block.header = readBlockHeader();
    
    uint64_t tx_count = readVarInt();
    block.transactions.reserve(tx_count);
    for (uint64_t i = 0; i < tx_count; ++i) {
        block.transactions.push_back(readTransaction());
    }
    
    return block;
}

AddrMessage Deserializer::readAddrMessage() {
    AddrMessage msg;
    uint64_t count = readVarInt();
    msg.addresses.reserve(count);
    for (uint64_t i = 0; i < count; ++i) {
        msg.addresses.push_back(deserializeNetworkAddress(*this));
    }
    return msg;
}

PingMessage Deserializer::readPingMessage() {
    PingMessage msg;
    msg.nonce = readUint64();
    return msg;
}

PongMessage Deserializer::readPongMessage() {
    PongMessage msg;
    msg.nonce = readUint64();
    return msg;
}

// Utility functions
std::vector<uint8_t> serializeMessage(MessageType type, const std::vector<uint8_t>& payload, uint32_t magic) {
    Serializer ser;
    ser.writeMessageHeader(type, payload.size());
    ser.writeBytes(payload);
    
    // Calculate and update checksum
    std::vector<uint8_t> data = ser.moveData();
    uint32_t checksum = calculateChecksum(payload);
    
    // Update checksum in header (bytes 20-23)
    data[20] = static_cast<uint8_t>(checksum & 0xFF);
    data[21] = static_cast<uint8_t>((checksum >> 8) & 0xFF);
    data[22] = static_cast<uint8_t>((checksum >> 16) & 0xFF);
    data[23] = static_cast<uint8_t>((checksum >> 24) & 0xFF);
    
    return data;
}

std::pair<MessageHeader, std::vector<uint8_t>> deserializeMessage(const std::vector<uint8_t>& data) {
    if (data.size() < 24) {
        throw std::runtime_error("Message too short for header");
    }
    
    Deserializer deser(data);
    MessageHeader header = deser.readMessageHeader();
    
    uint32_t payload_size = ntoh32(header.length);
    if (data.size() < 24 + payload_size) {
        throw std::runtime_error("Message incomplete");
    }
    
    std::vector<uint8_t> payload = deser.readBytes(payload_size);
    
    return {header, payload};
}

// Network address serialization helpers
void serializeNetworkAddress(Serializer& ser, const NetworkAddress& addr) {
    ser.writeUint32(addr.time);
    ser.writeUint64(addr.services);
    ser.writeBytes(addr.ip.data(), 16);
    ser.writeUint16(addr.port);
}

NetworkAddress deserializeNetworkAddress(Deserializer& deser) {
    NetworkAddress addr;
    addr.time = deser.readUint32();
    addr.services = deser.readUint64();
    std::vector<uint8_t> ip_bytes = deser.readBytes(16);
    std::copy(ip_bytes.begin(), ip_bytes.end(), addr.ip.begin());
    addr.port = deser.readUint16();
    return addr;
}

// Transaction serialization helpers
void serializeTxIn(Serializer& ser, const TxIn& input) {
    ser.writeHash(input.prevout_hash);
    ser.writeUint32(input.prevout_index);
    ser.writeVarString(input.script_sig);
    ser.writeUint32(input.sequence);
}

TxIn deserializeTxIn(Deserializer& deser) {
    TxIn input;
    input.prevout_hash = deser.readHash();
    input.prevout_index = deser.readUint32();
    input.script_sig = deser.readVarBytes();
    input.sequence = deser.readUint32();
    return input;
}

void serializeTxOut(Serializer& ser, const TxOut& output) {
    ser.writeInt64(output.value);
    ser.writeVarString(output.script_pubkey);
}

TxOut deserializeTxOut(Deserializer& deser) {
    TxOut output;
    output.value = deser.readInt64();
    output.script_pubkey = deser.readVarBytes();
    return output;
}

} // namespace BitcoinCrawler
