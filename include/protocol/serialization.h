#pragma once

#include "protocol/messages.h"
#include "utils/types.h"
#include <vector>
#include <string>
#include <cstdint>

namespace BitcoinCrawler {

class Serializer {
public:
    Serializer();
    explicit Serializer(const std::vector<uint8_t>& data);
    
    // Basic serialization
    void writeUint8(uint8_t value);
    void writeUint16(uint16_t value);
    void writeUint32(uint32_t value);
    void writeUint64(uint64_t value);
    void writeInt32(int32_t value);
    void writeInt64(int64_t value);
    
    // Bitcoin-specific serialization
    void writeVarInt(uint64_t value);
    void writeVarString(const std::string& str);
    void writeVarString(const std::vector<uint8_t>& data);
    void writeHash(const uint256& hash);
    void writeHash(const uint160& hash);
    void writeBytes(const std::vector<uint8_t>& data);
    void writeBytes(const uint8_t* data, size_t size);
    
    // Message serialization
    void writeMessageHeader(MessageType type, uint32_t payload_size);
    void writeVersionMessage(const VersionMessage& msg);
    void writeInvMessage(const InvMessage& msg);
    void writeGetDataMessage(const GetDataMessage& msg);
    void writeGetBlocksMessage(const GetBlocksMessage& msg);
    void writeTransaction(const Transaction& tx);
    void writeBlockHeader(const BlockHeader& header);
    void writeBlock(const Block& block);
    void writeAddrMessage(const AddrMessage& msg);
    void writePingMessage(const PingMessage& msg);
    void writePongMessage(const PongMessage& msg);
    
    // Get serialized data
    const std::vector<uint8_t>& getData() const { return data_; }
    std::vector<uint8_t>&& moveData() { return std::move(data_); }
    size_t size() const { return data_.size(); }
    
private:
    std::vector<uint8_t> data_;
    void ensureCapacity(size_t additional_bytes);
};

class Deserializer {
public:
    Deserializer(const std::vector<uint8_t>& data);
    Deserializer(const uint8_t* data, size_t size);
    
    // Basic deserialization
    uint8_t readUint8();
    uint16_t readUint16();
    uint32_t readUint32();
    uint64_t readUint64();
    int32_t readInt32();
    int64_t readInt64();
    
    // Bitcoin-specific deserialization
    uint64_t readVarInt();
    std::string readVarString();
    std::vector<uint8_t> readVarBytes();
    uint256 readHash();
    uint160 readHash160();
    std::vector<uint8_t> readBytes(size_t size);
    
    // Message deserialization
    MessageHeader readMessageHeader();
    VersionMessage readVersionMessage();
    InvMessage readInvMessage();
    GetDataMessage readGetDataMessage();
    GetBlocksMessage readGetBlocksMessage();
    Transaction readTransaction();
    BlockHeader readBlockHeader();
    Block readBlock();
    AddrMessage readAddrMessage();
    PingMessage readPingMessage();
    PongMessage readPongMessage();
    
    // Utility
    bool hasMoreData() const { return pos_ < data_.size(); }
    size_t remainingBytes() const { return data_.size() - pos_; }
    void seek(size_t position) { pos_ = position; }
    size_t position() const { return pos_; }
    
private:
    std::vector<uint8_t> data_;
    size_t pos_;
    
    void checkBounds(size_t bytes_needed);
};

// Utility functions
std::vector<uint8_t> serializeMessage(MessageType type, const std::vector<uint8_t>& payload, uint32_t magic = BITCOIN_MAGIC_MAINNET);
std::pair<MessageHeader, std::vector<uint8_t>> deserializeMessage(const std::vector<uint8_t>& data);

// Network address serialization helpers
void serializeNetworkAddress(Serializer& ser, const NetworkAddress& addr);
NetworkAddress deserializeNetworkAddress(Deserializer& deser);

// Transaction serialization helpers
void serializeTxIn(Serializer& ser, const TxIn& input);
TxIn deserializeTxIn(Deserializer& deser);

void serializeTxOut(Serializer& ser, const TxOut& output);
TxOut deserializeTxOut(Deserializer& deser);

} // namespace BitcoinCrawler
