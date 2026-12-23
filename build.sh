#!/usr/bin/env bash
# =============================================================================
# SimNoC - Build Script
# =============================================================================
set -e

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BUILD_DIR="${SCRIPT_DIR}/build"
BUILD_TYPE="Release"

# Detect automatic conflict: if CMakeCache.txt exists and points to a
# different source directory, remove the build directory to avoid errors.
if [[ -f "${BUILD_DIR}/CMakeCache.txt" ]]; then
    CACHE_SOURCE_DIR=$(grep "^CMAKE_HOME_DIRECTORY:" "${BUILD_DIR}/CMakeCache.txt" 2>/dev/null | cut -d= -f2- || echo "")
    if [[ -n "${CACHE_SOURCE_DIR}" && "${CACHE_SOURCE_DIR}" != "${SCRIPT_DIR}" ]]; then
        echo "[WARNING] CMakeCache.txt points to a different directory (${CACHE_SOURCE_DIR})."
        echo "[INFO] Removing build directory to avoid conflicts..."
        rm -rf "${BUILD_DIR}"
    fi
fi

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
echo "  ./${BUILD_DIR}/SimNoC ../configs/config_mesh4x4_vc.txt"
echo ""
echo "Reports will be written to: ${SCRIPT_DIR}/Reports/"