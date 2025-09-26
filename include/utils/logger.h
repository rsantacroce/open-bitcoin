#pragma once

#include <memory>
#include <string>
#include <spdlog/spdlog.h>
#include <spdlog/sinks/stdout_color_sinks.h>
#include <spdlog/sinks/basic_file_sink.h>

namespace BitcoinCrawler {

class Logger {
public:
    static void initialize(const std::string& log_level = "info", 
                          const std::string& log_file = "bitcoin_crawler.log");
    
    static std::shared_ptr<spdlog::logger> getLogger(const std::string& name = "bitcoin-crawler");
    
    static void setLevel(const std::string& level);
    static void setFile(const std::string& filename);

private:
    static std::shared_ptr<spdlog::logger> logger_;
    static bool initialized_;
};

// Convenience macros
#define LOG_TRACE(...) BitcoinCrawler::Logger::getLogger()->trace(__VA_ARGS__)
#define LOG_DEBUG(...) BitcoinCrawler::Logger::getLogger()->debug(__VA_ARGS__)
#define LOG_INFO(...)  BitcoinCrawler::Logger::getLogger()->info(__VA_ARGS__)
#define LOG_WARN(...)  BitcoinCrawler::Logger::getLogger()->warn(__VA_ARGS__)
#define LOG_ERROR(...) BitcoinCrawler::Logger::getLogger()->error(__VA_ARGS__)
#define LOG_CRITICAL(...) BitcoinCrawler::Logger::getLogger()->critical(__VA_ARGS__)

} // namespace BitcoinCrawler
