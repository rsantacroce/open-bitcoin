#pragma once

#include "network/connection.h"
#include "protocol/messages.h"
#include "utils/types.h"
#include <memory>
#include <string>
#include <chrono>
#include <atomic>
#include <mutex>
#include <vector>
#include <unordered_map>
#include <functional>

namespace BitcoinCrawler {

class Peer {
public:
    using MessageCallback = std::function<void(PeerId, MessageType, const std::vector<uint8_t>&)>;
    using DisconnectCallback = std::function<void(PeerId)>;
    
    Peer(PeerId id, std::shared_ptr<Connection> connection);
    ~Peer();
    
    // Connection management
    void connect(const std::string& host, uint16_t port);
    void disconnect();
    bool isConnected() const;
    bool isHandshakeComplete() const;
    
    // Message handling
    void setMessageCallback(const MessageCallback& callback);
    void setDisconnectCallback(const DisconnectCallback& callback);
    
    // Sending messages
    void sendMessage(MessageType type, const std::vector<uint8_t>& payload);
    void sendVersion(const VersionMessage& version);
    void sendVerack();
    void sendPing();
    void sendPong(uint64_t nonce);
    void sendGetBlocks(const GetBlocksMessage& getblocks);
    void sendGetData(const GetDataMessage& getdata);
    void sendGetAddr();
    
    // Peer information
    PeerId getId() const { return id_; }
    std::string getHost() const;
    uint16_t getPort() const;
    std::string getAddress() const;
    
    // Statistics
    size_t getBytesReceived() const;
    size_t getBytesSent() const;
    size_t getMessagesReceived() const;
    size_t getMessagesSent() const;
    
    // Handshake state
    bool hasVersion() const { return version_received_; }
    bool hasVerack() const { return verack_received_; }
    const VersionMessage& getVersion() const { return version_; }
    
    // Ping/Pong
    void updateLastPing();
    std::chrono::steady_clock::time_point getLastPing() const { return last_ping_; }
    bool isPingPending() const { return ping_pending_; }
    void setPingPending(bool pending) { ping_pending_ = pending; }
    
private:
    void handleMessage(MessageType type, const std::vector<uint8_t>& payload);
    void handleDisconnect(const std::string& error);
    void handleConnect(bool success);
    
    PeerId id_;
    std::shared_ptr<Connection> connection_;
    
    // Handshake state
    bool version_sent_;
    bool version_received_;
    bool verack_sent_;
    bool verack_received_;
    VersionMessage version_;
    
    // Ping/Pong state
    std::chrono::steady_clock::time_point last_ping_;
    std::atomic<bool> ping_pending_;
    uint64_t last_ping_nonce_;
    
    // Callbacks
    MessageCallback message_callback_;
    DisconnectCallback disconnect_callback_;
    
    // Thread safety
    mutable std::mutex mutex_;
};

class PeerManager {
public:
    using MessageCallback = std::function<void(PeerId, MessageType, const std::vector<uint8_t>&)>;
    using PeerConnectCallback = std::function<void(PeerId, bool)>;
    using PeerDisconnectCallback = std::function<void(PeerId)>;
    
    PeerManager(boost::asio::io_context& io_context);
    ~PeerManager();
    
    // Peer management
    PeerId addPeer(const std::string& host, uint16_t port);
    void removePeer(PeerId peer_id);
    std::shared_ptr<Peer> getPeer(PeerId peer_id);
    std::vector<PeerId> getConnectedPeers() const;
    std::vector<PeerId> getHandshakedPeers() const;
    
    // Connection management
    void connectToPeer(PeerId peer_id);
    void disconnectPeer(PeerId peer_id);
    void disconnectAll();
    
    // Message handling
    void setMessageCallback(const MessageCallback& callback);
    void setPeerConnectCallback(const PeerConnectCallback& callback);
    void setPeerDisconnectCallback(const PeerDisconnectCallback& callback);
    
    // Broadcasting
    void broadcastMessage(MessageType type, const std::vector<uint8_t>& payload);
    void broadcastMessage(MessageType type, const std::vector<uint8_t>& payload, 
                         const std::vector<PeerId>& exclude_peers);
    
    // Statistics
    size_t getConnectedPeerCount() const;
    size_t getTotalBytesReceived() const;
    size_t getTotalBytesSent() const;
    size_t getTotalMessagesReceived() const;
    size_t getTotalMessagesSent() const;
    
    // Configuration
    void setMaxPeers(size_t max_peers) { max_peers_ = max_peers; }
    size_t getMaxPeers() const { return max_peers_; }
    
private:
    void handlePeerMessage(PeerId peer_id, MessageType type, const std::vector<uint8_t>& payload);
    void handlePeerConnect(PeerId peer_id, bool success);
    void handlePeerDisconnect(PeerId peer_id);
    
    boost::asio::io_context& io_context_;
    std::unordered_map<PeerId, std::shared_ptr<Peer>> peers_;
    std::atomic<PeerId> next_peer_id_;
    std::atomic<size_t> max_peers_;
    
    // Callbacks
    MessageCallback message_callback_;
    PeerConnectCallback peer_connect_callback_;
    PeerDisconnectCallback peer_disconnect_callback_;
    
    // Thread safety
    mutable std::mutex peers_mutex_;
};

} // namespace BitcoinCrawler
