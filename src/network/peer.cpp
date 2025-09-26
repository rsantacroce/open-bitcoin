#include "network/peer.h"
#include "utils/logger.h"
#include "protocol/serialization.h"
#include <chrono>
#include <random>

namespace BitcoinCrawler {

// Peer implementation
Peer::Peer(PeerId id, std::shared_ptr<Connection> connection)
    : id_(id)
    , connection_(connection)
    , version_sent_(false)
    , version_received_(false)
    , verack_sent_(false)
    , verack_received_(false)
    , last_ping_(std::chrono::steady_clock::now())
    , ping_pending_(false)
    , last_ping_nonce_(0)
{
    connection_->setId(id);
    
    // Set up connection callbacks
    connection_->setMessageCallback([this](MessageType type, const std::vector<uint8_t>& payload) {
        handleMessage(type, payload);
    });
    
    connection_->setErrorCallback([this](const std::string& error) {
        handleDisconnect(error);
    });
}

Peer::~Peer() {
    disconnect();
}

void Peer::connect(const std::string& host, uint16_t port) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    if (isConnected()) {
        LOG_WARN("Peer {} already connected to {}:{}", id_, host, port);
        return;
    }
    
    connection_->connect(host, port, [this](bool success) {
        handleConnect(success);
    });
}

void Peer::disconnect() {
    std::lock_guard<std::mutex> lock(mutex_);
    
    if (connection_) {
        connection_->disconnect();
    }
}

bool Peer::isConnected() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return connection_ && connection_->isConnected();
}

bool Peer::isHandshakeComplete() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return version_sent_ && version_received_ && verack_sent_ && verack_received_;
}

void Peer::setMessageCallback(const MessageCallback& callback) {
    std::lock_guard<std::mutex> lock(mutex_);
    message_callback_ = callback;
}

void Peer::setDisconnectCallback(const DisconnectCallback& callback) {
    std::lock_guard<std::mutex> lock(mutex_);
    disconnect_callback_ = callback;
}

void Peer::sendMessage(MessageType type, const std::vector<uint8_t>& payload) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    if (!connection_ || !connection_->isConnected()) {
        LOG_WARN("Cannot send message to peer {} - not connected", id_);
        return;
    }
    
    connection_->sendMessage(type, payload);
}

void Peer::sendVersion(const VersionMessage& version) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    if (version_sent_) {
        LOG_WARN("Version already sent to peer {}", id_);
        return;
    }
    
    connection_->sendVersion(version);
    version_sent_ = true;
}

void Peer::sendVerack() {
    std::lock_guard<std::mutex> lock(mutex_);
    
    if (verack_sent_) {
        LOG_WARN("Verack already sent to peer {}", id_);
        return;
    }
    
    connection_->sendVerack();
    verack_sent_ = true;
}

void Peer::sendPing() {
    std::lock_guard<std::mutex> lock(mutex_);
    
    if (!connection_ || !connection_->isConnected()) {
        return;
    }
    
    // Generate random nonce
    static std::random_device rd;
    static std::mt19937_64 gen(rd());
    last_ping_nonce_ = gen();
    
    connection_->sendPing(last_ping_nonce_);
    last_ping_ = std::chrono::steady_clock::now();
    ping_pending_ = true;
}

void Peer::sendPong(uint64_t nonce) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    if (!connection_ || !connection_->isConnected()) {
        return;
    }
    
    connection_->sendPong(nonce);
}

void Peer::sendGetBlocks(const GetBlocksMessage& getblocks) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    if (!connection_ || !connection_->isConnected()) {
        return;
    }
    
    connection_->sendGetBlocks(getblocks);
}

void Peer::sendGetData(const GetDataMessage& getdata) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    if (!connection_ || !connection_->isConnected()) {
        return;
    }
    
    connection_->sendGetData(getdata);
}

void Peer::sendGetAddr() {
    std::lock_guard<std::mutex> lock(mutex_);
    
    if (!connection_ || !connection_->isConnected()) {
        return;
    }
    
    connection_->sendGetAddr();
}

std::string Peer::getHost() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return connection_ ? connection_->getHost() : "";
}

uint16_t Peer::getPort() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return connection_ ? connection_->getPort() : 0;
}

std::string Peer::getAddress() const {
    std::string host = getHost();
    uint16_t port = getPort();
    return host.empty() ? "" : host + ":" + std::to_string(port);
}

size_t Peer::getBytesReceived() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return connection_ ? connection_->getBytesReceived() : 0;
}

size_t Peer::getBytesSent() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return connection_ ? connection_->getBytesSent() : 0;
}

size_t Peer::getMessagesReceived() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return connection_ ? connection_->getMessagesReceived() : 0;
}

size_t Peer::getMessagesSent() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return connection_ ? connection_->getMessagesSent() : 0;
}

void Peer::updateLastPing() {
    std::lock_guard<std::mutex> lock(mutex_);
    last_ping_ = std::chrono::steady_clock::now();
}

void Peer::handleMessage(MessageType type, const std::vector<uint8_t>& payload) {
    try {
        // Handle handshake messages
        if (type == MessageType::VERSION) {
            if (!version_received_) {
                Deserializer deser(payload);
                version_ = deser.readVersionMessage();
                version_received_ = true;
                
                LOG_INFO("Received version {} from peer {} ({})", 
                        version_.version, id_, getAddress());
                
                // Send verack
                if (!verack_sent_) {
                    sendVerack();
                }
            }
        } else if (type == MessageType::VERACK) {
            if (!verack_received_) {
                verack_received_ = true;
                LOG_INFO("Received verack from peer {} ({})", id_, getAddress());
            }
        } else if (type == MessageType::PING) {
            Deserializer deser(payload);
            PingMessage ping = deser.readPingMessage();
            sendPong(ping.nonce);
        } else if (type == MessageType::PONG) {
            Deserializer deser(payload);
            PongMessage pong = deser.readPongMessage();
            
            if (pong.nonce == last_ping_nonce_) {
                ping_pending_ = false;
                updateLastPing();
                LOG_DEBUG("Received pong from peer {} ({})", id_, getAddress());
            }
        }
        
        // Forward to callback
        if (message_callback_) {
            message_callback_(id_, type, payload);
        }
        
    } catch (const std::exception& e) {
        LOG_ERROR("Error handling message from peer {} - {}", id_, e.what());
    }
}

void Peer::handleDisconnect(const std::string& error) {
    LOG_INFO("Peer {} disconnected: {}", id_, error);
    
    if (disconnect_callback_) {
        disconnect_callback_(id_);
    }
}

void Peer::handleConnect(bool success) {
    if (success) {
        LOG_INFO("Peer {} connected to {}", id_, getAddress());
    } else {
        LOG_ERROR("Failed to connect peer {} to {}", id_, getAddress());
        
        if (disconnect_callback_) {
            disconnect_callback_(id_);
        }
    }
}

// PeerManager implementation
PeerManager::PeerManager(boost::asio::io_context& io_context)
    : io_context_(io_context)
    , next_peer_id_(1)
    , max_peers_(8)
{
}

PeerManager::~PeerManager() {
    disconnectAll();
}

PeerId PeerManager::addPeer(const std::string& host, uint16_t port) {
    std::lock_guard<std::mutex> lock(peers_mutex_);
    
    if (peers_.size() >= max_peers_) {
        LOG_WARN("Cannot add peer {}:{} - maximum peers reached ({})", host, port, max_peers_);
        return 0;
    }
    
    PeerId id = next_peer_id_++;
    auto connection = std::make_shared<Connection>(io_context_);
    auto peer = std::make_shared<Peer>(id, connection);
    
    // Set up peer callbacks
    peer->setMessageCallback([this](PeerId peer_id, MessageType type, const std::vector<uint8_t>& payload) {
        handlePeerMessage(peer_id, type, payload);
    });
    
    peer->setDisconnectCallback([this](PeerId peer_id) {
        handlePeerDisconnect(peer_id);
    });
    
    peers_[id] = peer;
    
    LOG_INFO("Added peer {}:{} with ID {}", host, port, id);
    return id;
}

void PeerManager::removePeer(PeerId peer_id) {
    std::lock_guard<std::mutex> lock(peers_mutex_);
    
    auto it = peers_.find(peer_id);
    if (it != peers_.end()) {
        it->second->disconnect();
        peers_.erase(it);
        LOG_INFO("Removed peer {}", peer_id);
    }
}

std::shared_ptr<Peer> PeerManager::getPeer(PeerId peer_id) {
    std::lock_guard<std::mutex> lock(peers_mutex_);
    
    auto it = peers_.find(peer_id);
    return (it != peers_.end()) ? it->second : nullptr;
}

std::vector<PeerId> PeerManager::getConnectedPeers() const {
    std::lock_guard<std::mutex> lock(peers_mutex_);
    
    std::vector<PeerId> connected;
    for (const auto& pair : peers_) {
        if (pair.second->isConnected()) {
            connected.push_back(pair.first);
        }
    }
    return connected;
}

std::vector<PeerId> PeerManager::getHandshakedPeers() const {
    std::lock_guard<std::mutex> lock(peers_mutex_);
    
    std::vector<PeerId> handshaked;
    for (const auto& pair : peers_) {
        if (pair.second->isHandshakeComplete()) {
            handshaked.push_back(pair.first);
        }
    }
    return handshaked;
}

void PeerManager::connectToPeer(PeerId peer_id) {
    auto peer = getPeer(peer_id);
    if (peer) {
        peer->connect(peer->getHost(), peer->getPort());
    }
}

void PeerManager::disconnectPeer(PeerId peer_id) {
    auto peer = getPeer(peer_id);
    if (peer) {
        peer->disconnect();
    }
}

void PeerManager::disconnectAll() {
    std::lock_guard<std::mutex> lock(peers_mutex_);
    
    for (auto& pair : peers_) {
        pair.second->disconnect();
    }
    peers_.clear();
}

void PeerManager::setMessageCallback(const MessageCallback& callback) {
    message_callback_ = callback;
}

void PeerManager::setPeerConnectCallback(const PeerConnectCallback& callback) {
    peer_connect_callback_ = callback;
}

void PeerManager::setPeerDisconnectCallback(const PeerDisconnectCallback& callback) {
    peer_disconnect_callback_ = callback;
}

void PeerManager::broadcastMessage(MessageType type, const std::vector<uint8_t>& payload) {
    broadcastMessage(type, payload, {});
}

void PeerManager::broadcastMessage(MessageType type, const std::vector<uint8_t>& payload, 
                                  const std::vector<PeerId>& exclude_peers) {
    std::lock_guard<std::mutex> lock(peers_mutex_);
    
    for (const auto& pair : peers_) {
        if (pair.second->isConnected()) {
            // Check if peer should be excluded
            bool exclude = false;
            for (PeerId exclude_id : exclude_peers) {
                if (exclude_id == pair.first) {
                    exclude = true;
                    break;
                }
            }
            
            if (!exclude) {
                pair.second->sendMessage(type, payload);
            }
        }
    }
}

size_t PeerManager::getConnectedPeerCount() const {
    return getConnectedPeers().size();
}

size_t PeerManager::getTotalBytesReceived() const {
    std::lock_guard<std::mutex> lock(peers_mutex_);
    
    size_t total = 0;
    for (const auto& pair : peers_) {
        total += pair.second->getBytesReceived();
    }
    return total;
}

size_t PeerManager::getTotalBytesSent() const {
    std::lock_guard<std::mutex> lock(peers_mutex_);
    
    size_t total = 0;
    for (const auto& pair : peers_) {
        total += pair.second->getBytesSent();
    }
    return total;
}

size_t PeerManager::getTotalMessagesReceived() const {
    std::lock_guard<std::mutex> lock(peers_mutex_);
    
    size_t total = 0;
    for (const auto& pair : peers_) {
        total += pair.second->getMessagesReceived();
    }
    return total;
}

size_t PeerManager::getTotalMessagesSent() const {
    std::lock_guard<std::mutex> lock(peers_mutex_);
    
    size_t total = 0;
    for (const auto& pair : peers_) {
        total += pair.second->getMessagesSent();
    }
    return total;
}

void PeerManager::handlePeerMessage(PeerId peer_id, MessageType type, const std::vector<uint8_t>& payload) {
    if (message_callback_) {
        message_callback_(peer_id, type, payload);
    }
}

void PeerManager::handlePeerConnect(PeerId peer_id, bool success) {
    if (peer_connect_callback_) {
        peer_connect_callback_(peer_id, success);
    }
}

void PeerManager::handlePeerDisconnect(PeerId peer_id) {
    if (peer_disconnect_callback_) {
        peer_disconnect_callback_(peer_id);
    }
}

} // namespace BitcoinCrawler
