#include "utils/logger.h"
#include <iostream>

namespace BitcoinCrawler {

std::shared_ptr<spdlog::logger> Logger::logger_ = nullptr;
bool Logger::initialized_ = false;

void Logger::initialize(const std::string& log_level, const std::string& log_file) {
    if (initialized_) {
        return;
    }
    
    try {
        // Create console sink
        auto console_sink = std::make_shared<spdlog::sinks::stdout_color_sink_mt>();
        console_sink->set_level(spdlog::level::trace);
        console_sink->set_pattern("[%Y-%m-%d %H:%M:%S.%e] [%^%l%$] [%t] %v");
        
        // Create file sink
        auto file_sink = std::make_shared<spdlog::sinks::basic_file_sink_mt>(log_file, true);
        file_sink->set_level(spdlog::level::trace);
        file_sink->set_pattern("[%Y-%m-%d %H:%M:%S.%e] [%l] [%t] %v");
        
        // Create logger with both sinks
        logger_ = std::make_shared<spdlog::logger>("bitcoin-crawler", 
                                                   spdlog::sinks_init_list{console_sink, file_sink});
        logger_->set_level(spdlog::level::trace);
        
        // Set as default logger
        spdlog::set_default_logger(logger_);
        
        // Set the requested log level
        setLevel(log_level);
        
        initialized_ = true;
        LOG_INFO("Logger initialized with level: {}", log_level);
        
    } catch (const spdlog::spdlog_ex& ex) {
        std::cerr << "Log initialization failed: " << ex.what() << std::endl;
        throw;
    }
}

std::shared_ptr<spdlog::logger> Logger::getLogger(const std::string& name) {
    if (!initialized_) {
        initialize();
    }
    
    if (name == "bitcoin-crawler") {
        return logger_;
    }
    
    // Create named logger
    auto named_logger = spdlog::get(name);
    if (!named_logger) {
        named_logger = spdlog::default_logger()->clone(name);
    }
    
    return named_logger;
}

void Logger::setLevel(const std::string& level) {
    if (!initialized_) {
        initialize();
    }
    
    spdlog::level::level_enum log_level;
    
    if (level == "trace") {
        log_level = spdlog::level::trace;
    } else if (level == "debug") {
        log_level = spdlog::level::debug;
    } else if (level == "info") {
        log_level = spdlog::level::info;
    } else if (level == "warn") {
        log_level = spdlog::level::warn;
    } else if (level == "error") {
        log_level = spdlog::level::err;
    } else if (level == "critical") {
        log_level = spdlog::level::critical;
    } else {
        log_level = spdlog::level::info;
        LOG_WARN("Unknown log level '{}', using 'info'", level);
    }
    
    spdlog::set_level(log_level);
    LOG_INFO("Log level set to: {}", level);
}

void Logger::setFile(const std::string& filename) {
    if (!initialized_) {
        initialize();
    }
    
    try {
        auto file_sink = std::make_shared<spdlog::sinks::basic_file_sink_mt>(filename, true);
        file_sink->set_level(spdlog::level::trace);
        file_sink->set_pattern("[%Y-%m-%d %H:%M:%S.%e] [%l] [%t] %v");
        
        logger_->sinks().push_back(file_sink);
        LOG_INFO("Added file sink: {}", filename);
        
    } catch (const spdlog::spdlog_ex& ex) {
        LOG_ERROR("Failed to add file sink '{}': {}", filename, ex.what());
    }
}

} // namespace BitcoinCrawler
