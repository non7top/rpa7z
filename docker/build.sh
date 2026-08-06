#!/usr/bin/env bash
# Builds the Rpa7z.dll Windows plugin (mingw-w64 cross-compile), the NSIS
# installer, and runs the native pickle/RPA parser unit tests -- entirely
# inside Docker, so there's no need to install mingw-w64/cmake/nsis on the
# host.
#
# Usage: docker/build.sh [extra cmake --build args...]

set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/.."

VERSION="$(git describe --tags --always --dirty 2>/dev/null || echo 0.0.0-dev)"

IMAGE=rpa7z-build
docker build -t "$IMAGE" -f docker/Dockerfile docker

docker run --rm \
    -u "$(id -u):$(id -g)" \
    -e HOME=/tmp \
    -e VERSION="$VERSION" \
    -v "$PWD:/work" \
    -w /work \
    "$IMAGE" \
    bash -c '
        set -euo pipefail
        git config --global --add safe.directory /work

        echo "== native build + tests =="
        cmake -S . -B build-native
        cmake --build build-native -j"$(nproc)"
        ctest --test-dir build-native --output-on-failure

        echo "== Windows cross-build (mingw-w64) =="
        cmake -S . -B build-win -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-w64-x86_64.toolchain.cmake -DCMAKE_BUILD_TYPE=Release
        cmake --build build-win -j"$(nproc)"

        echo "== installer (NSIS) =="
        (cd installer && makensis -DVERSION="$VERSION" Rpa7z.nsi)

        echo "== done =="
        ls -la build-win/Rpa7z.dll installer/Rpa7zSetup.exe
    '
