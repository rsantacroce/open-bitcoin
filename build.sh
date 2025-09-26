#!/bin/bash

# Bitcoin Crawler Build Script
# This script automates the build process for the Bitcoin Crawler

set -e  # Exit on any error

# Colors for output
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
NC='\033[0m' # No Color

# Function to print colored output
print_status() {
    echo -e "${GREEN}[INFO]${NC} $1"
}

print_warning() {
    echo -e "${YELLOW}[WARN]${NC} $1"
}

print_error() {
    echo -e "${RED}[ERROR]${NC} $1"
}

# Check if we're in the right directory
if [ ! -f "CMakeLists.txt" ]; then
    print_error "CMakeLists.txt not found. Please run this script from the project root directory."
    exit 1
fi

# Parse command line arguments
BUILD_TYPE="Release"
CLEAN_BUILD=false
USE_CONAN=false
JOBS=$(nproc)

while [[ $# -gt 0 ]]; do
    case $1 in
        -d|--debug)
            BUILD_TYPE="Debug"
            shift
            ;;
        -c|--clean)
            CLEAN_BUILD=true
            shift
            ;;
        --conan)
            USE_CONAN=true
            shift
            ;;
        -j|--jobs)
            JOBS="$2"
            shift 2
            ;;
        -h|--help)
            echo "Usage: $0 [OPTIONS]"
            echo "Options:"
            echo "  -d, --debug     Build in Debug mode (default: Release)"
            echo "  -c, --clean     Clean build directory before building"
            echo "  --conan         Use Conan for dependency management"
            echo "  -j, --jobs N    Number of parallel jobs (default: $(nproc))"
            echo "  -h, --help      Show this help message"
            exit 0
            ;;
        *)
            print_error "Unknown option: $1"
            exit 1
            ;;
    esac
done

print_status "Building Bitcoin Crawler in $BUILD_TYPE mode"

# Check dependencies
print_status "Checking dependencies..."

# Check for CMake
if ! command -v cmake &> /dev/null; then
    print_error "CMake is required but not installed."
    exit 1
fi

# Check for make or ninja
if command -v ninja &> /dev/null; then
    GENERATOR="Ninja"
    print_status "Using Ninja build system"
else
    GENERATOR="Unix Makefiles"
    print_status "Using Make build system"
fi

# Clean build directory if requested
if [ "$CLEAN_BUILD" = true ]; then
    print_status "Cleaning build directory..."
    rm -rf build
fi

# Create build directory
print_status "Creating build directory..."
mkdir -p build
cd build

# Install dependencies with Conan if requested
if [ "$USE_CONAN" = true ]; then
    print_status "Installing dependencies with Conan..."
    if ! command -v conan &> /dev/null; then
        print_error "Conan is required but not installed."
        exit 1
    fi
    
    conan install .. --build=missing
    CMAKE_ARGS="-DCMAKE_TOOLCHAIN_FILE=conan_toolchain.cmake"
else
    CMAKE_ARGS=""
fi

# Configure with CMake
print_status "Configuring with CMake..."
cmake .. -G "$GENERATOR" -DCMAKE_BUILD_TYPE=$BUILD_TYPE $CMAKE_ARGS

# Build the project
print_status "Building with $JOBS parallel jobs..."
if [ "$GENERATOR" = "Ninja" ]; then
    ninja -j$JOBS
else
    make -j$JOBS
fi

# Check if build was successful
if [ $? -eq 0 ]; then
    print_status "Build completed successfully!"
    print_status "Executable: build/bin/bitcoin-crawler"
    
    # Show file size
    if [ -f "bin/bitcoin-crawler" ]; then
        SIZE=$(du -h bin/bitcoin-crawler | cut -f1)
        print_status "Executable size: $SIZE"
    fi
    
    # Show next steps
    echo
    print_status "Next steps:"
    echo "  1. Create a configuration file: cp bitcoin_crawler.conf.example bitcoin_crawler.conf"
    echo "  2. Run the crawler: ./bin/bitcoin-crawler"
    echo "  3. Check logs: tail -f bitcoin_crawler.log"
    
else
    print_error "Build failed!"
    exit 1
fi
