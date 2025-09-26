#pragma once

#include <string>
#include <vector>
#include <chrono>
#include <memory>

namespace BitcoinCrawler {

struct Config {
    // Database configuration
    std::string db_path = "./bitcoin_data";
    
    // Network configuration
    std::vector<std::string> seed_nodes = {
        "seed.bitcoin.sipa.be:8333",
        "dnsseed.bluematt.me:8333", 
        "dnsseed.bitcoin.dashjr.org:8333",
        "seed.bitcoinstats.com:8333",
        "seed.bitcoin.jonasschnelli.ch:8333"
    };
    
    // Connection settings
    int max_peers = 8;
    std::chrono::seconds connection_timeout{30};
    std::chrono::seconds request_timeout{60};
    int max_retries = 3;
    
    // Sync settings
    int sync_batch_size = 100;
    int max_orphan_blocks = 1000;
    
    // Logging
    std::string log_level = "info";
    std::string log_file = "bitcoin_crawler.log";
    
    // Bitcoin network settings
    uint32_t magic_bytes = 0xD9B4BEF9; // Bitcoin mainnet magic
    uint32_t protocol_version = 70015;
    std::string user_agent = "/BitcoinCrawler:1.0.0/";
    
    // Ports
    uint16_t bitcoin_port = 8333;
    uint16_t local_port = 0; // 0 for random
};

class ConfigManager {
public:
    static ConfigManager& getInstance();
    
    void loadFromFile(const std::string& config_file);
    void loadFromArgs(int argc, char* argv[]);
    void saveToFile(const std::string& config_file) const;
    
    const Config& getConfig() const { return config_; }
    void setConfig(const Config& config) { config_ = config; }
    
private:
    ConfigManager() = default;
    Config config_;
};

} // namespace BitcoinCrawler
