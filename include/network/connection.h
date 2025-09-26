#pragma once

#include <boost/asio.hpp>
#include <memory>
#include <functional>
#include <vector>
#include <string>
#include <atomic>
#include <mutex>
#include "protocol/messages.h"
#include "utils/types.h"

namespace BitcoinCrawler {

class Connection {
public:
    using MessageCallback = std::function<void(MessageType, const std::vector<uint8_t>&)>;
    using ErrorCallback = std::function<void(const std::string&)>;
    using ConnectCallback = std::function<void(bool)>;
    
    Connection(boost::asio::io_context& io_context);
    ~Connection();
    
    // Connection management
    void connect(const std::string& host, uint16_t port, 
                const ConnectCallback& callback = nullptr);
    void disconnect();
    bool isConnected() const { return connected_; }
    
    // Message handling
    void setMessageCallback(const MessageCallback& callback) { message_callback_ = callback; }
    void setErrorCallback(const ErrorCallback& callback) { error_callback_ = callback; }
    
    // Sending messages
    void sendMessage(MessageType type, const std::vector<uint8_t>& payload);
    void sendVersion(const VersionMessage& version);
    void sendVerack();
    void sendPing(uint64_t nonce);
    void sendPong(uint64_t nonce);
    void sendGetBlocks(const GetBlocksMessage& getblocks);
    void sendGetData(const GetDataMessage& getdata);
    void sendGetAddr();
    
    // Peer information
    std::string getHost() const { return host_; }
    uint16_t getPort() const { return port_; }
    PeerId getId() const { return peer_id_; }
    void setId(PeerId id) { peer_id_ = id; }
    
    // Statistics
    size_t getBytesReceived() const { return bytes_received_; }
    size_t getBytesSent() const { return bytes_sent_; }
    size_t getMessagesReceived() const { return messages_received_; }
    size_t getMessagesSent() const { return messages_sent_; }
    
private:
    void startRead();
    void handleConnect(const boost::system::error_code& error);
    void handleReadHeader(const boost::system::error_code& error, size_t bytes_transferred);
    void handleReadPayload(const boost::system::error_code& error, size_t bytes_transferred);
    void handleWrite(const boost::system::error_code& error, size_t bytes_transferred);
    
    void processMessage();
    void sendData(const std::vector<uint8_t>& data);
    
    boost::asio::io_context& io_context_;
    boost::asio::ip::tcp::socket socket_;
    boost::asio::ip::tcp::resolver resolver_;
    
    std::string host_;
    uint16_t port_;
    PeerId peer_id_;
    
    std::atomic<bool> connected_;
    std::atomic<bool> handshake_complete_;
    
    // Read buffer
    std::vector<uint8_t> read_buffer_;
    MessageHeader current_header_;
    std::vector<uint8_t> current_payload_;
    size_t header_bytes_read_;
    size_t payload_bytes_read_;
    
    // Write buffer
    std::vector<uint8_t> write_buffer_;
    std::mutex write_mutex_;
    
    // Callbacks
    MessageCallback message_callback_;
    ErrorCallback error_callback_;
    ConnectCallback connect_callback_;
    
    // Statistics
    std::atomic<size_t> bytes_received_;
    std::atomic<size_t> bytes_sent_;
    std::atomic<size_t> messages_received_;
    std::atomic<size_t> messages_sent_;
    
    // Handshake state
    bool version_sent_;
    bool version_received_;
    bool verack_sent_;
    bool verack_received_;
};

} // namespace BitcoinCrawler
