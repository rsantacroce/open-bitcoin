cmake_minimum_required(VERSION 3.16)
project(bitcoin-crawler VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Find required packages
find_package(Boost REQUIRED COMPONENTS system)
find_package(PkgConfig REQUIRED)
find_package(Threads REQUIRED)

# Find LevelDB
pkg_check_modules(LEVELDB REQUIRED leveldb)

# Find OpenSSL
find_package(OpenSSL REQUIRED)

# Find nlohmann/json
find_package(nlohmann_json REQUIRED)

# Find spdlog
find_package(spdlog REQUIRED)

# Include directories
include_directories(include)
include_directories(src)

# Source files
set(SOURCES
    src/main.cpp
    src/config.cpp
    src/protocol/messages.cpp
    src/protocol/serialization.cpp
    src/protocol/crypto.cpp
    src/network/peer.cpp
    src/network/connection.cpp
    src/network/discovery.cpp
    src/storage/database.cpp
    src/storage/schema.cpp
    src/sync/blockchain.cpp
    src/sync/manager.cpp
    src/utils/logger.cpp
)

# Header files
set(HEADERS
    include/config.h
    include/protocol/messages.h
    include/protocol/serialization.h
    include/protocol/crypto.h
    include/network/peer.h
    include/network/connection.h
    include/network/discovery.h
    include/storage/database.h
    include/storage/schema.h
    include/sync/blockchain.h
    include/sync/manager.h
    include/utils/logger.h
    include/utils/types.h
)

# Create executable
add_executable(bitcoin-crawler ${SOURCES} ${HEADERS})

# Link libraries
target_link_libraries(bitcoin-crawler
    ${Boost_LIBRARIES}
    ${LEVELDB_LIBRARIES}
    OpenSSL::SSL
    OpenSSL::Crypto
    nlohmann_json::nlohmann_json
    spdlog::spdlog
    Threads::Threads
)

# Include directories for target
target_include_directories(bitcoin-crawler PRIVATE
    ${Boost_INCLUDE_DIRS}
    ${LEVELDB_INCLUDE_DIRS}
)

# Compiler flags
target_compile_options(bitcoin-crawler PRIVATE
    ${LEVELDB_CFLAGS_OTHER}
)

# Set output directory
set_target_properties(bitcoin-crawler PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)

# Installation
install(TARGETS bitcoin-crawler DESTINATION bin)
