#include "network/connection.h"
#include "utils/logger.h"
#include "protocol/serialization.h"
#include "protocol/crypto.h"
#include <boost/asio/ip/tcp.hpp>
#include <boost/asio/placeholders.hpp>
#include <chrono>

namespace BitcoinCrawler {

Connection::Connection(boost::asio::io_context& io_context)
    : io_context_(io_context)
    , socket_(io_context)
    , resolver_(io_context)
    , port_(0)
    , peer_id_(0)
    , connected_(false)
    , handshake_complete_(false)
    , header_bytes_read_(0)
    , payload_bytes_read_(0)
    , bytes_received_(0)
    , bytes_sent_(0)
    , messages_received_(0)
    , messages_sent_(0)
    , version_sent_(false)
    , version_received_(false)
    , verack_sent_(false)
    , verack_received_(false)
{
    read_buffer_.resize(24); // Message header size
}

Connection::~Connection() {
    disconnect();
}

void Connection::connect(const std::string& host, uint16_t port, const ConnectCallback& callback) {
    if (connected_) {
        if (callback) callback(false);
        return;
    }
    
    host_ = host;
    port_ = port;
    connect_callback_ = callback;
    
    LOG_INFO("Connecting to {}:{}", host, port);
    
    boost::asio::ip::tcp::resolver::query query(host, std::to_string(port));
    resolver_.async_resolve(query, 
        [this](const boost::system::error_code& error, 
                boost::asio::ip::tcp::resolver::iterator iterator) {
            if (!error) {
                boost::asio::async_connect(socket_, iterator,
                    [this](const boost::system::error_code& error,
                            boost::asio::ip::tcp::endpoint endpoint) {
                        handleConnect(error);
                    });
            } else {
                LOG_ERROR("Failed to resolve {}:{} - {}", host_, port_, error.message());
                if (connect_callback_) connect_callback_(false);
            }
        });
}

void Connection::disconnect() {
    if (connected_) {
        connected_ = false;
        handshake_complete_ = false;
        
        boost::system::error_code error;
        socket_.close(error);
        
        LOG_INFO("Disconnected from {}:{}", host_, port_);
    }
}

void Connection::handleConnect(const boost::system::error_code& error) {
    if (!error) {
        connected_ = true;
        LOG_INFO("Connected to {}:{}", host_, port_);
        
        // Start reading messages
        startRead();
        
        if (connect_callback_) {
            connect_callback_(true);
        }
    } else {
        LOG_ERROR("Failed to connect to {}:{} - {}", host_, port_, error.message());
        if (connect_callback_) {
            connect_callback_(false);
        }
    }
}

void Connection::startRead() {
    if (!connected_) return;
    
    header_bytes_read_ = 0;
    boost::asio::async_read(socket_, 
        boost::asio::buffer(read_buffer_.data(), 24),
        [this](const boost::system::error_code& error, size_t bytes_transferred) {
            handleReadHeader(error, bytes_transferred);
        });
}

void Connection::handleReadHeader(const boost::system::error_code& error, size_t bytes_transferred) {
    if (error) {
        LOG_ERROR("Error reading header from {}:{} - {}", host_, port_, error.message());
        if (error_callback_) {
            error_callback_(error.message());
        }
        return;
    }
    
    header_bytes_read_ += bytes_transferred;
    bytes_received_ += bytes_transferred;
    
    if (header_bytes_read_ < 24) {
        // Need more data for header
        boost::asio::async_read(socket_,
            boost::asio::buffer(read_buffer_.data() + header_bytes_read_, 24 - header_bytes_read_),
            [this](const boost::system::error_code& error, size_t bytes_transferred) {
                handleReadHeader(error, bytes_transferred);
            });
        return;
    }
    
    // Parse header
    try {
        Deserializer deser(read_buffer_);
        current_header_ = deser.readMessageHeader();
        
        // Convert from network byte order
        current_header_.magic = ntoh32(current_header_.magic);
        current_header_.length = ntoh32(current_header_.length);
        current_header_.checksum = ntoh32(current_header_.checksum);
        
        // Validate magic bytes
        if (current_header_.magic != BITCOIN_MAGIC_MAINNET) {
            LOG_ERROR("Invalid magic bytes from {}:{} - expected 0x{:08X}, got 0x{:08X}", 
                     host_, port_, BITCOIN_MAGIC_MAINNET, current_header_.magic);
            if (error_callback_) {
                error_callback_("Invalid magic bytes");
            }
            return;
        }
        
        // Validate message size
        if (current_header_.length > MAX_MESSAGE_SIZE) {
            LOG_ERROR("Message too large from {}:{} - {} bytes", 
                     host_, port_, current_header_.length);
            if (error_callback_) {
                error_callback_("Message too large");
            }
            return;
        }
        
        // Read payload if present
        if (current_header_.length > 0) {
            current_payload_.resize(current_header_.length);
            payload_bytes_read_ = 0;
            
            boost::asio::async_read(socket_,
                boost::asio::buffer(current_payload_.data(), current_header_.length),
                [this](const boost::system::error_code& error, size_t bytes_transferred) {
                    handleReadPayload(error, bytes_transferred);
                });
        } else {
            // No payload, process message immediately
            processMessage();
            startRead();
        }
        
    } catch (const std::exception& e) {
        LOG_ERROR("Error parsing header from {}:{} - {}", host_, port_, e.what());
        if (error_callback_) {
            error_callback_(e.what());
        }
    }
}

void Connection::handleReadPayload(const boost::system::error_code& error, size_t bytes_transferred) {
    if (error) {
        LOG_ERROR("Error reading payload from {}:{} - {}", host_, port_, error.message());
        if (error_callback_) {
            error_callback_(error.message());
        }
        return;
    }
    
    payload_bytes_read_ += bytes_transferred;
    bytes_received_ += bytes_transferred;
    
    if (payload_bytes_read_ < current_header_.length) {
        // Need more data for payload
        boost::asio::async_read(socket_,
            boost::asio::buffer(current_payload_.data() + payload_bytes_read_, 
                               current_header_.length - payload_bytes_read_),
            [this](const boost::system::error_code& error, size_t bytes_transferred) {
                handleReadPayload(error, bytes_transferred);
            });
        return;
    }
    
    // Verify checksum
    uint32_t calculated_checksum = calculateChecksum(current_payload_);
    if (calculated_checksum != current_header_.checksum) {
        LOG_ERROR("Invalid checksum from {}:{} - expected 0x{:08X}, got 0x{:08X}", 
                 host_, port_, calculated_checksum, current_header_.checksum);
        if (error_callback_) {
            error_callback_("Invalid checksum");
        }
        return;
    }
    
    // Process message
    processMessage();
    
    // Start reading next message
    startRead();
}

void Connection::processMessage() {
    try {
        // Determine message type
        std::string command(current_header_.command, 12);
        // Remove null padding
        command.erase(command.find('\0'));
        
        MessageType type = stringToMessageType(command);
        
        LOG_DEBUG("Received {} message from {}:{} ({} bytes)", 
                 command, host_, port_, current_header_.length);
        
        messages_received_++;
        
        // Handle handshake messages
        if (type == MessageType::VERSION) {
            if (!version_received_) {
                Deserializer deser(current_payload_);
                VersionMessage version = deser.readVersionMessage();
                
                LOG_INFO("Received version {} from {}:{}", version.version, host_, port_);
                
                // Send verack
                if (!verack_sent_) {
                    sendVerack();
                    verack_sent_ = true;
                }
                
                version_received_ = true;
                
                if (verack_sent_ && verack_received_) {
                    handshake_complete_ = true;
                    LOG_INFO("Handshake completed with {}:{}", host_, port_);
                }
            }
        } else if (type == MessageType::VERACK) {
            if (!verack_received_) {
                LOG_INFO("Received verack from {}:{}", host_, port_);
                verack_received_ = true;
                
                if (version_sent_ && verack_sent_) {
                    handshake_complete_ = true;
                    LOG_INFO("Handshake completed with {}:{}", host_, port_);
                }
            }
        }
        
        // Call message callback
        if (message_callback_) {
            message_callback_(type, current_payload_);
        }
        
    } catch (const std::exception& e) {
        LOG_ERROR("Error processing message from {}:{} - {}", host_, port_, e.what());
        if (error_callback_) {
            error_callback_(e.what());
        }
    }
}

void Connection::sendMessage(MessageType type, const std::vector<uint8_t>& payload) {
    if (!connected_) {
        LOG_WARN("Cannot send message - not connected to {}:{}", host_, port_);
        return;
    }
    
    try {
        std::vector<uint8_t> message = serializeMessage(type, payload);
        sendData(message);
        
        LOG_DEBUG("Sent {} message to {}:{} ({} bytes)", 
                 messageTypeToString(type), host_, port_, message.size());
        
        messages_sent_++;
        
    } catch (const std::exception& e) {
        LOG_ERROR("Error sending message to {}:{} - {}", host_, port_, e.what());
        if (error_callback_) {
            error_callback_(e.what());
        }
    }
}

void Connection::sendVersion(const VersionMessage& version) {
    if (version_sent_) {
        LOG_WARN("Version already sent to {}:{}", host_, port_);
        return;
    }
    
    try {
        Serializer ser;
        ser.writeVersionMessage(version);
        sendMessage(MessageType::VERSION, ser.getData());
        version_sent_ = true;
        
        LOG_INFO("Sent version to {}:{}", host_, port_);
        
    } catch (const std::exception& e) {
        LOG_ERROR("Error sending version to {}:{} - {}", host_, port_, e.what());
    }
}

void Connection::sendVerack() {
    sendMessage(MessageType::VERACK, {});
    LOG_DEBUG("Sent verack to {}:{}", host_, port_);
}

void Connection::sendPing(uint64_t nonce) {
    PingMessage ping;
    ping.nonce = nonce;
    
    Serializer ser;
    ser.writePingMessage(ping);
    sendMessage(MessageType::PING, ser.getData());
}

void Connection::sendPong(uint64_t nonce) {
    PongMessage pong;
    pong.nonce = nonce;
    
    Serializer ser;
    ser.writePongMessage(pong);
    sendMessage(MessageType::PONG, ser.getData());
}

void Connection::sendGetBlocks(const GetBlocksMessage& getblocks) {
    Serializer ser;
    ser.writeGetBlocksMessage(getblocks);
    sendMessage(MessageType::GETBLOCKS, ser.getData());
}

void Connection::sendGetData(const GetDataMessage& getdata) {
    Serializer ser;
    ser.writeGetDataMessage(getdata);
    sendMessage(MessageType::GETDATA, ser.getData());
}

void Connection::sendGetAddr() {
    sendMessage(MessageType::GETADDR, {});
}

void Connection::sendData(const std::vector<uint8_t>& data) {
    std::lock_guard<std::mutex> lock(write_mutex_);
    
    write_buffer_.insert(write_buffer_.end(), data.begin(), data.end());
    
    if (write_buffer_.size() == data.size()) {
        // First write
        boost::asio::async_write(socket_, 
            boost::asio::buffer(write_buffer_),
            [this](const boost::system::error_code& error, size_t bytes_transferred) {
                handleWrite(error, bytes_transferred);
            });
    }
}

void Connection::handleWrite(const boost::system::error_code& error, size_t bytes_transferred) {
    if (error) {
        LOG_ERROR("Error writing to {}:{} - {}", host_, port_, error.message());
        if (error_callback_) {
            error_callback_(error.message());
        }
        return;
    }
    
    bytes_sent_ += bytes_transferred;
    
    std::lock_guard<std::mutex> lock(write_mutex_);
    
    // Remove sent data from buffer
    write_buffer_.erase(write_buffer_.begin(), write_buffer_.begin() + bytes_transferred);
    
    // Send remaining data if any
    if (!write_buffer_.empty()) {
        boost::asio::async_write(socket_,
            boost::asio::buffer(write_buffer_),
            [this](const boost::system::error_code& error, size_t bytes_transferred) {
                handleWrite(error, bytes_transferred);
            });
    }
}

} // namespace BitcoinCrawler
