#!/bin/bash
# Crash Team Racing Expanded Build Script (Linux)
# Requires gcc-multilib, Ninja and the 32-bit (:i386) X11/GL/ALSA dev packages

set -e

if ! command -v gcc &>/dev/null; then
    echo "ERROR: gcc not found"
    echo "Install: sudo apt install gcc-multilib"
    echo "         plus the :i386 development packages listed in the README (SDL builds 32-bit)"
    exit 1
fi

if ! command -v ninja &>/dev/null; then
    echo "ERROR: ninja not found"
    echo "Install: sudo apt install ninja-build"
    exit 1
fi

cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON -DCMAKE_EXPORT_COMPILE_COMMANDS=ON -DCMAKE_C_FLAGS="-m32" -DCMAKE_EXE_LINKER_FLAGS="-m32" "$@"
cmake --build build

echo ""
echo "Build succeeded: build/crash_team_racing_expanded"
