#include "config.h"
#include <fstream>
#include <iostream>
#include <sstream>
#include <algorithm>

namespace BitcoinCrawler {

ConfigManager& ConfigManager::getInstance() {
    static ConfigManager instance;
    return instance;
}

void ConfigManager::loadFromFile(const std::string& config_file) {
    std::ifstream file(config_file);
    if (!file.is_open()) {
        std::cerr << "Warning: Could not open config file: " << config_file << std::endl;
        return;
    }
    
    std::string line;
    while (std::getline(file, line)) {
        // Skip comments and empty lines
        if (line.empty() || line[0] == '#') {
            continue;
        }
        
        // Parse key=value pairs
        size_t pos = line.find('=');
        if (pos == std::string::npos) {
            continue;
        }
        
        std::string key = line.substr(0, pos);
        std::string value = line.substr(pos + 1);
        
        // Trim whitespace
        key.erase(0, key.find_first_not_of(" \t"));
        key.erase(key.find_last_not_of(" \t") + 1);
        value.erase(0, value.find_first_not_of(" \t"));
        value.erase(value.find_last_not_of(" \t") + 1);
        
        // Parse configuration values
        if (key == "db_path") {
            config_.db_path = value;
        } else if (key == "max_peers") {
            config_.max_peers = std::stoi(value);
        } else if (key == "connection_timeout") {
            config_.connection_timeout = std::chrono::seconds(std::stoi(value));
        } else if (key == "request_timeout") {
            config_.request_timeout = std::chrono::seconds(std::stoi(value));
        } else if (key == "max_retries") {
            config_.max_retries = std::stoi(value);
        } else if (key == "sync_batch_size") {
            config_.sync_batch_size = std::stoi(value);
        } else if (key == "log_level") {
            config_.log_level = value;
        } else if (key == "log_file") {
            config_.log_file = value;
        } else if (key == "user_agent") {
            config_.user_agent = value;
        } else if (key == "local_port") {
            config_.local_port = static_cast<uint16_t>(std::stoi(value));
        }
    }
}

void ConfigManager::loadFromArgs(int argc, char* argv[]) {
    for (int i = 1; i < argc; i++) {
        std::string arg = argv[i];
        
        if (arg == "--db-path" && i + 1 < argc) {
            config_.db_path = argv[++i];
        } else if (arg == "--max-peers" && i + 1 < argc) {
            config_.max_peers = std::stoi(argv[++i]);
        } else if (arg == "--log-level" && i + 1 < argc) {
            config_.log_level = argv[++i];
        } else if (arg == "--help") {
            std::cout << "Bitcoin Crawler Options:\n"
                      << "  --db-path PATH      Database storage path (default: ./bitcoin_data)\n"
                      << "  --max-peers N       Maximum number of peers (default: 8)\n"
                      << "  --log-level LEVEL   Log level: debug, info, warn, error (default: info)\n"
                      << "  --help              Show this help message\n";
            exit(0);
        }
    }
}

void ConfigManager::saveToFile(const std::string& config_file) const {
    std::ofstream file(config_file);
    if (!file.is_open()) {
        std::cerr << "Error: Could not create config file: " << config_file << std::endl;
        return;
    }
    
    file << "# Bitcoin Crawler Configuration\n";
    file << "db_path=" << config_.db_path << "\n";
    file << "max_peers=" << config_.max_peers << "\n";
    file << "connection_timeout=" << config_.connection_timeout.count() << "\n";
    file << "request_timeout=" << config_.request_timeout.count() << "\n";
    file << "max_retries=" << config_.max_retries << "\n";
    file << "sync_batch_size=" << config_.sync_batch_size << "\n";
    file << "log_level=" << config_.log_level << "\n";
    file << "log_file=" << config_.log_file << "\n";
    file << "user_agent=" << config_.user_agent << "\n";
    file << "local_port=" << config_.local_port << "\n";
}

} // namespace BitcoinCrawler
