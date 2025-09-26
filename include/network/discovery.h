#pragma once

#include "network/peer.h"
#include "protocol/messages.h"
#include "utils/types.h"
#include <string>
#include <vector>
#include <unordered_set>
#include <chrono>
#include <memory>
#include <mutex>
#include <random>

namespace BitcoinCrawler {

struct PeerAddress {
    std::string host;
    uint16_t port;
    uint64_t services;
    uint32_t last_seen;
    uint32_t attempts;
    uint32_t failures;
    bool banned;
    
    PeerAddress() : port(0), services(0), last_seen(0), attempts(0), failures(0), banned(false) {}
    PeerAddress(const std::string& h, uint16_t p) 
        : host(h), port(p), services(0), last_seen(0), attempts(0), failures(0), banned(false) {}
    
    std::string toString() const {
        return host + ":" + std::to_string(port);
    }
    
    bool isValid() const {
        return !host.empty() && port > 0 && !banned;
    }
};

class PeerDiscovery {
public:
    using AddressCallback = std::function<void(const PeerAddress&)>;
    
    PeerDiscovery(std::shared_ptr<PeerManager> peer_manager);
    ~PeerDiscovery();
    
    // Seed node management
    void addSeedNode(const std::string& host, uint16_t port);
    void setSeedNodes(const std::vector<std::string>& seed_nodes);
    void clearSeedNodes();
    
    // Peer discovery
    void startDiscovery();
    void stopDiscovery();
    bool isDiscovering() const { return discovering_; }
    
    // Address management
    void addAddress(const PeerAddress& address);
    void addAddresses(const std::vector<PeerAddress>& addresses);
    void removeAddress(const std::string& host, uint16_t port);
    void banAddress(const std::string& host, uint16_t port);
    void unbanAddress(const std::string& host, uint16_t port);
    
    // Address retrieval
    std::vector<PeerAddress> getAddresses() const;
    std::vector<PeerAddress> getGoodAddresses() const;
    PeerAddress getRandomAddress() const;
    std::vector<PeerAddress> getRandomAddresses(size_t count) const;
    
    // Statistics
    size_t getAddressCount() const;
    size_t getGoodAddressCount() const;
    size_t getBannedAddressCount() const;
    
    // Configuration
    void setMaxAddresses(size_t max) { max_addresses_ = max; }
    size_t getMaxAddresses() const { return max_addresses_; }
    
    void setDiscoveryInterval(std::chrono::seconds interval) { discovery_interval_ = interval; }
    std::chrono::seconds getDiscoveryInterval() const { return discovery_interval_; }
    
    void setMaxFailures(uint32_t max) { max_failures_ = max; }
    uint32_t getMaxFailures() const { return max_failures_; }
    
    // Callbacks
    void setAddressCallback(const AddressCallback& callback) { address_callback_ = callback; }
    
private:
    void discoveryLoop();
    void connectToSeedNodes();
    void requestAddresses(PeerId peer_id);
    void processAddressMessage(PeerId peer_id, const AddrMessage& addr_msg);
    void cleanupAddresses();
    void updateAddressStats(const std::string& host, uint16_t port, bool success);
    
    std::shared_ptr<PeerManager> peer_manager_;
    std::vector<PeerAddress> seed_nodes_;
    std::unordered_map<std::string, PeerAddress> addresses_;
    
    std::atomic<bool> discovering_;
    std::atomic<bool> should_stop_;
    std::thread discovery_thread_;
    
    std::atomic<size_t> max_addresses_;
    std::chrono::seconds discovery_interval_;
    std::atomic<uint32_t> max_failures_;
    
    AddressCallback address_callback_;
    
    mutable std::mutex addresses_mutex_;
    mutable std::random_device rd_;
    mutable std::mt19937_64 rng_;
};

} // namespace BitcoinCrawler
