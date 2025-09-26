# Bitcoin Network Crawler

A C++ application that implements a Bitcoin network crawler with the ability to connect to Bitcoin seed nodes, discover peers, and download the complete blockchain to a local database.

## Features

- **Bitcoin P2P Protocol**: Full implementation of Bitcoin's peer-to-peer protocol
- **Network Layer**: Asynchronous networking with Boost.Asio
- **Peer Discovery**: Automatic discovery and management of Bitcoin peers
- **Blockchain Sync**: Download and store the complete Bitcoin blockchain
- **Database Storage**: Efficient storage using LevelDB
- **Modular Design**: Clean, extensible architecture
- **Comprehensive Logging**: Detailed logging with spdlog
- **Configuration Management**: Flexible configuration system

## Architecture

The application is built with a modular architecture:

- **Protocol Layer**: Bitcoin message definitions and serialization
- **Network Layer**: Peer connections and message handling
- **Storage Layer**: Database operations with LevelDB
- **Sync Layer**: Blockchain synchronization logic
- **Application Layer**: Main application and configuration

## Dependencies

- **C++17** or later
- **CMake** 3.16 or later
- **Boost** (system, asio)
- **LevelDB** 1.23
- **OpenSSL** 1.1.1
- **nlohmann/json** 3.11.2
- **spdlog** 1.11.0

## Building

### Prerequisites

Install the required dependencies:

#### Ubuntu/Debian
```bash
sudo apt-get update
sudo apt-get install build-essential cmake libboost-all-dev libleveldb-dev libssl-dev nlohmann-json3-dev libspdlog-dev
```

#### macOS
```bash
brew install cmake boost leveldb openssl nlohmann-json spdlog
```

#### Windows (vcpkg)
```bash
vcpkg install boost leveldb openssl nlohmann-json spdlog
```

### Build Instructions

1. Clone the repository:
```bash
git clone <repository-url>
cd bitcoin-crawler
```

2. Create build directory:
```bash
mkdir build
cd build
```

3. Configure with CMake:
```bash
cmake ..
```

4. Build the project:
```bash
make -j$(nproc)
```

### Using Conan (Alternative)

If you prefer using Conan for dependency management:

```bash
conan install . --build=missing
cmake .. -DCMAKE_TOOLCHAIN_FILE=conan_toolchain.cmake
make -j$(nproc)
```

## Usage

### Basic Usage

Run the crawler with default settings:
```bash
./bitcoin-crawler
```

### Configuration

Create a configuration file `bitcoin_crawler.conf`:
```ini
# Database configuration
db_path=./bitcoin_data

# Network configuration
max_peers=8
connection_timeout=30
request_timeout=60
max_retries=3

# Sync configuration
sync_batch_size=100
max_orphan_blocks=1000

# Logging
log_level=info
log_file=bitcoin_crawler.log

# Bitcoin network
user_agent=/BitcoinCrawler:1.0.0/
local_port=0
```

### Command Line Options

```bash
./bitcoin-crawler [options]

Options:
  --db-path PATH      Database storage path (default: ./bitcoin_data)
  --max-peers N       Maximum number of peers (default: 8)
  --log-level LEVEL   Log level: debug, info, warn, error (default: info)
  --help              Show this help message
```

### Example Output

```
[2024-01-15 10:30:45.123] [info] [main] Bitcoin Crawler starting...
[2024-01-15 10:30:45.124] [info] [main] Configuration:
[2024-01-15 10:30:45.124] [info] [main]   Database path: ./bitcoin_data
[2024-01-15 10:30:45.124] [info] [main]   Max peers: 8
[2024-01-15 10:30:45.124] [info] [main]   Sync batch size: 100
[2024-01-15 10:30:45.125] [info] [main] Bitcoin Crawler initialized successfully
[2024-01-15 10:30:45.126] [info] [main] Starting Bitcoin Crawler...
[2024-01-15 10:30:45.127] [info] [sync] Started blockchain sync...
[2024-01-15 10:30:45.128] [info] [network] Started peer discovery
[2024-01-15 10:30:45.129] [info] [network] Connecting to seed nodes...
[2024-01-15 10:30:45.130] [info] [network] Connected to seed.bitcoin.sipa.be:8333
[2024-01-15 10:30:45.131] [info] [sync] Sync progress: 0.00% (height: 0/800000)
```

## Project Structure

```
bitcoin-crawler/
├── src/
│   ├── main.cpp              # Application entry point
│   ├── config.cpp            # Configuration management
│   ├── protocol/
│   │   ├── messages.cpp      # Protocol message definitions
│   │   ├── serialization.cpp # Binary serialization
│   │   └── crypto.cpp        # Cryptographic functions
│   ├── network/
│   │   ├── peer.cpp          # Peer connection management
│   │   ├── connection.cpp    # Low-level networking
│   │   └── discovery.cpp     # Peer discovery
│   ├── storage/
│   │   ├── database.cpp      # Database operations
│   │   └── schema.cpp        # Data models
│   ├── sync/
│   │   ├── blockchain.cpp    # Block synchronization
│   │   └── manager.cpp       # Sync coordination
│   └── utils/
│       ├── logger.cpp        # Logging utilities
│       └── types.cpp         # Common type definitions
├── include/                  # Public headers
├── CMakeLists.txt           # CMake build configuration
├── conanfile.txt            # Conan dependencies
└── README.md
```

## Key Components

### Protocol Layer
- **Message Definitions**: Complete Bitcoin protocol message structures
- **Serialization**: Binary serialization/deserialization with proper endianness
- **Crypto**: SHA256, RIPEMD160, and Bitcoin-specific hash functions

### Network Layer
- **Connection Management**: Asynchronous TCP connections with Boost.Asio
- **Peer Management**: Connection pooling and peer lifecycle management
- **Discovery**: Automatic peer discovery from seed nodes

### Storage Layer
- **LevelDB Integration**: Efficient key-value storage
- **Schema Design**: Optimized data layout for blockchain data
- **Batch Operations**: Efficient bulk operations

### Sync Layer
- **Blockchain Sync**: Download and process blocks chronologically
- **Orphan Handling**: Manage orphan blocks and chain reorganization
- **Progress Tracking**: Real-time sync progress monitoring

## Configuration

The application supports extensive configuration through:

1. **Command Line Arguments**: Override default settings
2. **Configuration File**: Persistent settings in `bitcoin_crawler.conf`
3. **Environment Variables**: System-level configuration

## Logging

Comprehensive logging with multiple levels:
- **TRACE**: Detailed debugging information
- **DEBUG**: General debugging information
- **INFO**: General information messages
- **WARN**: Warning messages
- **ERROR**: Error messages
- **CRITICAL**: Critical error messages

Logs are written to both console and file by default.

## Error Handling

Robust error handling throughout the application:
- **Network Errors**: Connection failures, timeouts, protocol errors
- **Database Errors**: Storage failures, corruption, recovery
- **Protocol Errors**: Malformed messages, validation failures
- **Sync Errors**: Block validation, chain reorganization

## Performance

The application is designed for efficiency:
- **Asynchronous I/O**: Non-blocking network operations
- **Batch Processing**: Efficient block and transaction processing
- **Memory Management**: RAII and smart pointers
- **Database Optimization**: LevelDB tuning for blockchain data

## Future Extensibility

The modular design allows for easy extension:
- **Block Validation**: Add comprehensive block and transaction validation
- **Mempool Management**: Track pending transactions
- **RPC Interface**: Add JSON-RPC API
- **Wallet Functionality**: Basic wallet operations
- **Mining Support**: Block mining capabilities

## Limitations

This is a learning/research project with some limitations:
- **Basic Validation**: Limited block and transaction validation
- **No Consensus**: Does not participate in Bitcoin consensus
- **No Wallet**: No wallet functionality included
- **No RPC**: No remote procedure call interface

## Contributing

Contributions are welcome! Please:
1. Fork the repository
2. Create a feature branch
3. Make your changes
4. Add tests if applicable
5. Submit a pull request

## License

This project is for educational purposes. Please respect Bitcoin's open source nature and use responsibly.

## Disclaimer

This software is for educational and research purposes only. It is not intended for production use and may not be suitable for handling real Bitcoin transactions or funds.
