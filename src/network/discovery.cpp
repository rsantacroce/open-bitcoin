#include "network/discovery.h"
#include "utils/logger.h"
#include "protocol/serialization.h"
#include <algorithm>
#include <thread>
#include <chrono>

namespace BitcoinCrawler {

PeerDiscovery::PeerDiscovery(std::shared_ptr<PeerManager> peer_manager)
    : peer_manager_(peer_manager)
    , discovering_(false)
    , should_stop_(false)
    , max_addresses_(1000)
    , discovery_interval_(std::chrono::seconds(300)) // 5 minutes
    , max_failures_(3)
    , rng_(rd_())
{
}

PeerDiscovery::~PeerDiscovery() {
    stopDiscovery();
}

void PeerDiscovery::addSeedNode(const std::string& host, uint16_t port) {
    PeerAddress addr(host, port);
    seed_nodes_.push_back(addr);
    LOG_INFO("Added seed node: {}", addr.toString());
}

void PeerDiscovery::setSeedNodes(const std::vector<std::string>& seed_nodes) {
    seed_nodes_.clear();
    
    for (const std::string& seed : seed_nodes) {
        size_t colon_pos = seed.find(':');
        if (colon_pos != std::string::npos) {
            std::string host = seed.substr(0, colon_pos);
            uint16_t port = static_cast<uint16_t>(std::stoi(seed.substr(colon_pos + 1)));
            addSeedNode(host, port);
        }
    }
}

void PeerDiscovery::clearSeedNodes() {
    seed_nodes_.clear();
}

void PeerDiscovery::startDiscovery() {
    if (discovering_) {
        LOG_WARN("Peer discovery already started");
        return;
    }
    
    discovering_ = true;
    should_stop_ = false;
    
    discovery_thread_ = std::thread([this]() {
        discoveryLoop();
    });
    
    LOG_INFO("Started peer discovery");
}

void PeerDiscovery::stopDiscovery() {
    if (!discovering_) {
        return;
    }
    
    should_stop_ = true;
    discovering_ = false;
    
    if (discovery_thread_.joinable()) {
        discovery_thread_.join();
    }
    
    LOG_INFO("Stopped peer discovery");
}

void PeerDiscovery::addAddress(const PeerAddress& address) {
    if (!address.isValid()) {
        return;
    }
    
    std::lock_guard<std::mutex> lock(addresses_mutex_);
    
    std::string key = address.toString();
    auto it = addresses_.find(key);
    
    if (it != addresses_.end()) {
        // Update existing address
        it->second.services = address.services;
        it->second.last_seen = address.last_seen;
    } else {
        // Add new address
        if (addresses_.size() >= max_addresses_) {
            // Remove oldest address
            auto oldest = std::min_element(addresses_.begin(), addresses_.end(),
                [](const auto& a, const auto& b) {
                    return a.second.last_seen < b.second.last_seen;
                });
            addresses_.erase(oldest);
        }
        
        addresses_[key] = address;
        LOG_DEBUG("Added peer address: {}", key);
        
        if (address_callback_) {
            address_callback_(address);
        }
    }
}

void PeerDiscovery::addAddresses(const std::vector<PeerAddress>& addresses) {
    for (const auto& addr : addresses) {
        addAddress(addr);
    }
}

void PeerDiscovery::removeAddress(const std::string& host, uint16_t port) {
    std::lock_guard<std::mutex> lock(addresses_mutex_);
    
    std::string key = host + ":" + std::to_string(port);
    auto it = addresses_.find(key);
    if (it != addresses_.end()) {
        addresses_.erase(it);
        LOG_DEBUG("Removed peer address: {}", key);
    }
}

void PeerDiscovery::banAddress(const std::string& host, uint16_t port) {
    std::lock_guard<std::mutex> lock(addresses_mutex_);
    
    std::string key = host + ":" + std::to_string(port);
    auto it = addresses_.find(key);
    if (it != addresses_.end()) {
        it->second.banned = true;
        LOG_INFO("Banned peer address: {}", key);
    }
}

void PeerDiscovery::unbanAddress(const std::string& host, uint16_t port) {
    std::lock_guard<std::mutex> lock(addresses_mutex_);
    
    std::string key = host + ":" + std::to_string(port);
    auto it = addresses_.find(key);
    if (it != addresses_.end()) {
        it->second.banned = false;
        it->second.failures = 0;
        LOG_INFO("Unbanned peer address: {}", key);
    }
}

std::vector<PeerAddress> PeerDiscovery::getAddresses() const {
    std::lock_guard<std::mutex> lock(addresses_mutex_);
    
    std::vector<PeerAddress> result;
    result.reserve(addresses_.size());
    
    for (const auto& pair : addresses_) {
        result.push_back(pair.second);
    }
    
    return result;
}

std::vector<PeerAddress> PeerDiscovery::getGoodAddresses() const {
    std::lock_guard<std::mutex> lock(addresses_mutex_);
    
    std::vector<PeerAddress> result;
    result.reserve(addresses_.size());
    
    for (const auto& pair : addresses_) {
        if (pair.second.isValid() && !pair.second.banned && 
            pair.second.failures < max_failures_) {
            result.push_back(pair.second);
        }
    }
    
    return result;
}

PeerAddress PeerDiscovery::getRandomAddress() const {
    auto addresses = getGoodAddresses();
    
    if (addresses.empty()) {
        return PeerAddress();
    }
    
    std::uniform_int_distribution<size_t> dist(0, addresses.size() - 1);
    return addresses[dist(rng_)];
}

std::vector<PeerAddress> PeerDiscovery::getRandomAddresses(size_t count) const {
    auto addresses = getGoodAddresses();
    
    if (addresses.empty() || count == 0) {
        return {};
    }
    
    // Shuffle and take first count elements
    std::shuffle(addresses.begin(), addresses.end(), rng_);
    
    if (count > addresses.size()) {
        count = addresses.size();
    }
    
    return std::vector<PeerAddress>(addresses.begin(), addresses.begin() + count);
}

size_t PeerDiscovery::getAddressCount() const {
    std::lock_guard<std::mutex> lock(addresses_mutex_);
    return addresses_.size();
}

size_t PeerDiscovery::getGoodAddressCount() const {
    return getGoodAddresses().size();
}

size_t PeerDiscovery::getBannedAddressCount() const {
    std::lock_guard<std::mutex> lock(addresses_mutex_);
    
    size_t count = 0;
    for (const auto& pair : addresses_) {
        if (pair.second.banned) {
            count++;
        }
    }
    return count;
}

void PeerDiscovery::discoveryLoop() {
    LOG_INFO("Peer discovery loop started");
    
    // Initial connection to seed nodes
    connectToSeedNodes();
    
    while (!should_stop_) {
        try {
            // Request addresses from connected peers
            auto connected_peers = peer_manager_->getHandshakedPeers();
            for (PeerId peer_id : connected_peers) {
                requestAddresses(peer_id);
            }
            
            // Clean up old/bad addresses
            cleanupAddresses();
            
            // Wait for next discovery cycle
            std::this_thread::sleep_for(discovery_interval_);
            
        } catch (const std::exception& e) {
            LOG_ERROR("Error in peer discovery loop: {}", e.what());
            std::this_thread::sleep_for(std::chrono::seconds(10));
        }
    }
    
    LOG_INFO("Peer discovery loop stopped");
}

void PeerDiscovery::connectToSeedNodes() {
    LOG_INFO("Connecting to seed nodes...");
    
    for (const auto& seed : seed_nodes_) {
        if (should_stop_) break;
        
        PeerId peer_id = peer_manager_->addPeer(seed.host, seed.port);
        if (peer_id != 0) {
            peer_manager_->connectToPeer(peer_id);
        }
    }
}

void PeerDiscovery::requestAddresses(PeerId peer_id) {
    auto peer = peer_manager_->getPeer(peer_id);
    if (peer && peer->isHandshakeComplete()) {
        peer->sendGetAddr();
    }
}

void PeerDiscovery::processAddressMessage(PeerId peer_id, const AddrMessage& addr_msg) {
    std::vector<PeerAddress> new_addresses;
    new_addresses.reserve(addr_msg.addresses.size());
    
    for (const auto& net_addr : addr_msg.addresses) {
        PeerAddress addr;
        addr.host = ipToString(net_addr.ip);
        addr.port = net_addr.port;
        addr.services = net_addr.services;
        addr.last_seen = net_addr.time;
        
        if (addr.isValid()) {
            new_addresses.push_back(addr);
        }
    }
    
    if (!new_addresses.empty()) {
        addAddresses(new_addresses);
        LOG_DEBUG("Processed {} addresses from peer {}", new_addresses.size(), peer_id);
    }
}

void PeerDiscovery::cleanupAddresses() {
    std::lock_guard<std::mutex> lock(addresses_mutex_);
    
    auto now = getCurrentTimestamp();
    auto it = addresses_.begin();
    
    while (it != addresses_.end()) {
        const auto& addr = it->second;
        
        // Remove addresses that are too old or have too many failures
        bool should_remove = false;
        
        if (addr.banned) {
            // Keep banned addresses for a while, then remove them
            if (now - addr.last_seen > 24 * 60 * 60) { // 24 hours
                should_remove = true;
            }
        } else if (addr.failures >= max_failures_) {
            // Ban addresses with too many failures
            it->second.banned = true;
            LOG_DEBUG("Banned address due to failures: {}", it->first);
        } else if (now - addr.last_seen > 7 * 24 * 60 * 60) { // 7 days
            // Remove very old addresses
            should_remove = true;
        }
        
        if (should_remove) {
            it = addresses_.erase(it);
        } else {
            ++it;
        }
    }
}

void PeerDiscovery::updateAddressStats(const std::string& host, uint16_t port, bool success) {
    std::lock_guard<std::mutex> lock(addresses_mutex_);
    
    std::string key = host + ":" + std::to_string(port);
    auto it = addresses_.find(key);
    
    if (it != addresses_.end()) {
        if (success) {
            it->second.failures = 0;
            it->second.last_seen = getCurrentTimestamp();
        } else {
            it->second.failures++;
            it->second.attempts++;
        }
    }
}

// Helper function to convert IP address to string
std::string ipToString(const std::array<uint8_t, 16>& ip) {
    // Check if it's IPv4 (first 12 bytes are 0)
    bool is_ipv4 = true;
    for (int i = 0; i < 12; ++i) {
        if (ip[i] != 0) {
            is_ipv4 = false;
            break;
        }
    }
    
    if (is_ipv4) {
        // IPv4 address
        return std::to_string(ip[12]) + "." +
               std::to_string(ip[13]) + "." +
               std::to_string(ip[14]) + "." +
               std::to_string(ip[15]);
    } else {
        // IPv6 address (simplified)
        std::stringstream ss;
        ss << std::hex;
        for (int i = 0; i < 16; i += 2) {
            if (i > 0) ss << ":";
            ss << static_cast<int>(ip[i]) << static_cast<int>(ip[i + 1]);
        }
        return ss.str();
    }
}

} // namespace BitcoinCrawler
