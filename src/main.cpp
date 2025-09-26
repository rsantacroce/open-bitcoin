#include "config.h"
#include "sync/manager.h"
#include "utils/logger.h"
#include "utils/types.h"
#include <boost/asio.hpp>
#include <iostream>
#include <csignal>
#include <atomic>
#include <thread>
#include <chrono>

namespace BitcoinCrawler {

class BitcoinCrawlerApp {
public:
    BitcoinCrawlerApp() : running_(false) {
        // Set up signal handlers
        std::signal(SIGINT, signalHandler);
        std::signal(SIGTERM, signalHandler);
    }
    
    ~BitcoinCrawlerApp() {
        shutdown();
    }
    
    bool initialize(int argc, char* argv[]) {
        try {
            // Load configuration
            auto& config_manager = ConfigManager::getInstance();
            config_manager.loadFromArgs(argc, argv);
            config_manager.loadFromFile("bitcoin_crawler.conf");
            
            const auto& config = config_manager.getConfig();
            
            // Initialize logging
            Logger::initialize(config.log_level, config.log_file);
            LOG_INFO("Bitcoin Crawler starting...");
            
            // Print configuration
            printConfiguration(config);
            
            // Initialize IO context
            io_context_ = std::make_unique<boost::asio::io_context>();
            
            // Initialize sync manager
            sync_manager_ = std::make_unique<SyncManager>(*io_context_);
            if (!sync_manager_->initialize(config)) {
                LOG_ERROR("Failed to initialize sync manager");
                return false;
            }
            
            // Set up callbacks
            setupCallbacks();
            
            running_ = true;
            LOG_INFO("Bitcoin Crawler initialized successfully");
            return true;
            
        } catch (const std::exception& e) {
            LOG_ERROR("Failed to initialize Bitcoin Crawler: {}", e.what());
            return false;
        }
    }
    
    void run() {
        if (!running_) {
            LOG_ERROR("Bitcoin Crawler not initialized");
            return;
        }
        
        LOG_INFO("Starting Bitcoin Crawler...");
        
        try {
            // Start sync
            sync_manager_->startSync();
            
            // Run IO context in a separate thread
            std::thread io_thread([this]() {
                try {
                    io_context_->run();
                } catch (const std::exception& e) {
                    LOG_ERROR("IO context error: {}", e.what());
                }
            });
            
            // Main loop
            while (running_ && !should_exit_) {
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
                
                // Check if sync is complete
                if (sync_manager_->isSyncing() && 
                    sync_manager_->getSyncProgress() >= 1.0) {
                    LOG_INFO("Blockchain sync completed!");
                    break;
                }
            }
            
            // Stop sync
            sync_manager_->stopSync();
            
            // Stop IO context
            io_context_->stop();
            if (io_thread.joinable()) {
                io_thread.join();
            }
            
            LOG_INFO("Bitcoin Crawler stopped");
            
        } catch (const std::exception& e) {
            LOG_ERROR("Error in main loop: {}", e.what());
        }
    }
    
    void shutdown() {
        if (!running_) {
            return;
        }
        
        LOG_INFO("Shutting down Bitcoin Crawler...");
        
        running_ = false;
        should_exit_ = true;
        
        if (sync_manager_) {
            sync_manager_->shutdown();
        }
        
        if (io_context_) {
            io_context_->stop();
        }
        
        LOG_INFO("Bitcoin Crawler shutdown complete");
    }
    
    static void signalHandler(int signal) {
        LOG_INFO("Received signal {}, shutting down...", signal);
        if (instance_) {
            instance_->shutdown();
        }
    }
    
    static void setInstance(BitcoinCrawlerApp* app) {
        instance_ = app;
    }
    
private:
    void printConfiguration(const Config& config) {
        LOG_INFO("Configuration:");
        LOG_INFO("  Database path: {}", config.db_path);
        LOG_INFO("  Max peers: {}", config.max_peers);
        LOG_INFO("  Sync batch size: {}", config.sync_batch_size);
        LOG_INFO("  Log level: {}", config.log_level);
        LOG_INFO("  User agent: {}", config.user_agent);
        LOG_INFO("  Seed nodes: {}", config.seed_nodes.size());
        for (const auto& seed : config.seed_nodes) {
            LOG_INFO("    - {}", seed);
        }
    }
    
    void setupCallbacks() {
        // Progress callback
        sync_manager_->setProgressCallback([this](const SyncStats& stats) {
            static auto last_progress_time = std::chrono::steady_clock::now();
            auto now = std::chrono::steady_clock::now();
            
            // Print progress every 10 seconds
            if (now - last_progress_time >= std::chrono::seconds(10)) {
                double progress = sync_manager_->getSyncProgress();
                LOG_INFO("Sync progress: {:.2f}% (height: {}/{})", 
                        progress * 100.0, stats.current_height, stats.target_height);
                last_progress_time = now;
            }
        });
        
        // Error callback
        sync_manager_->setErrorCallback([this](const std::string& error) {
            LOG_ERROR("Sync error: {}", error);
        });
        
        // Complete callback
        sync_manager_->setCompleteCallback([this]() {
            LOG_INFO("Blockchain sync completed!");
        });
    }
    
    std::unique_ptr<boost::asio::io_context> io_context_;
    std::unique_ptr<SyncManager> sync_manager_;
    std::atomic<bool> running_;
    std::atomic<bool> should_exit_;
    
    static BitcoinCrawlerApp* instance_;
};

BitcoinCrawlerApp* BitcoinCrawlerApp::instance_ = nullptr;

} // namespace BitcoinCrawler

int main(int argc, char* argv[]) {
    try {
        // Create application instance
        BitcoinCrawler::BitcoinCrawlerApp app;
        BitcoinCrawler::BitcoinCrawlerApp::setInstance(&app);
        
        // Initialize application
        if (!app.initialize(argc, argv)) {
            std::cerr << "Failed to initialize Bitcoin Crawler" << std::endl;
            return 1;
        }
        
        // Run application
        app.run();
        
        return 0;
        
    } catch (const std::exception& e) {
        std::cerr << "Fatal error: " << e.what() << std::endl;
        return 1;
    } catch (...) {
        std::cerr << "Unknown fatal error" << std::endl;
        return 1;
    }
}
