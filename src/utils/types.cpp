#include "utils/types.h"
#include <iomanip>
#include <sstream>
#include <chrono>
#include <algorithm>

namespace BitcoinCrawler {

std::string toHex(const uint8_t* data, size_t size) {
    std::stringstream ss;
    ss << std::hex << std::setfill('0');
    for (size_t i = 0; i < size; ++i) {
        ss << std::setw(2) << static_cast<int>(data[i]);
    }
    return ss.str();
}

std::string toHex(const std::vector<uint8_t>& data) {
    return toHex(data.data(), data.size());
}

std::string toHex(const uint256& hash) {
    return toHex(hash.data(), hash.size());
}

std::vector<uint8_t> fromHex(const std::string& hex) {
    std::vector<uint8_t> result;
    result.reserve(hex.length() / 2);
    
    for (size_t i = 0; i < hex.length(); i += 2) {
        std::string byte_str = hex.substr(i, 2);
        uint8_t byte = static_cast<uint8_t>(std::stoul(byte_str, nullptr, 16));
        result.push_back(byte);
    }
    
    return result;
}

uint256 fromHexToHash(const std::string& hex) {
    uint256 hash{};
    auto bytes = fromHex(hex);
    if (bytes.size() == 32) {
        std::copy(bytes.begin(), bytes.end(), hash.begin());
    }
    return hash;
}

uint32_t hton32(uint32_t host) {
    return htonl(host);
}

uint32_t ntoh32(uint32_t net) {
    return ntohl(net);
}

uint64_t hton64(uint64_t host) {
    return htobe64(host);
}

uint64_t ntoh64(uint64_t net) {
    return be64toh(net);
}

Timestamp getCurrentTimestamp() {
    auto now = std::chrono::system_clock::now();
    auto duration = now.time_since_epoch();
    auto seconds = std::chrono::duration_cast<std::chrono::seconds>(duration);
    return static_cast<Timestamp>(seconds.count());
}

std::chrono::system_clock::time_point timestampToTimePoint(Timestamp timestamp) {
    return std::chrono::system_clock::time_point(std::chrono::seconds(timestamp));
}

Timestamp timePointToTimestamp(const std::chrono::system_clock::time_point& tp) {
    auto duration = tp.time_since_epoch();
    auto seconds = std::chrono::duration_cast<std::chrono::seconds>(duration);
    return static_cast<Timestamp>(seconds.count());
}

} // namespace BitcoinCrawler
