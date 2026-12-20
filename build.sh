#!/usr/bin/env bash
# =============================================================================
# SimNoC - Build Script
# =============================================================================
# Builds the SimNoC simulator using CMake and SystemC.
#
# Usage:
#   ./build.sh            # Default: Release build
#   ./build.sh clean      # Remove build directory and rebuild
#   ./build.sh debug      # Debug build with symbols
# =============================================================================

set -e

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BUILD_DIR="${SCRIPT_DIR}/build"
BUILD_TYPE="Release"

# Parse arguments
if [[ "${1:-}" == "clean" ]]; then
    echo "[INFO] Cleaning build directory..."
    rm -rf "${BUILD_DIR}"
    mkdir -p "${BUILD_DIR}"
    cd "${BUILD_DIR}"
    cmake -DCMAKE_BUILD_TYPE="${BUILD_TYPE}" ..
    make -j"$(sysctl -n hw.ncpu 2>/dev/null || nproc)"
    echo "[INFO] Build complete. Executable: ${BUILD_DIR}/SimNoC"
    exit 0
fi

if [[ "${1:-}" == "debug" ]]; then
    BUILD_TYPE="Debug"
fi

# Create build directory if it doesn't exist
mkdir -p "${BUILD_DIR}"
cd "${BUILD_DIR}"

echo "[INFO] Configuring SimNoC (Build type: ${BUILD_TYPE})..."
cmake -DCMAKE_BUILD_TYPE="${BUILD_TYPE}" ..

echo "[INFO] Building SimNoC..."
make -j"$(sysctl -n hw.ncpu 2>/dev/null || nproc)"

echo "[INFO] Build complete. Executable: ${BUILD_DIR}/SimNoC"
echo ""
echo "Usage example:"
echo "  ./${BUILD_DIR}/SimNoC ../configs/config.txt"
echo "  ./${BUILD_DIR}/SimNoC ../configs/config_ring4.txt"
echo ""
echo "Reports will be written to: ../Reports/"