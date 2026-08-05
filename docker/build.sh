#!/usr/bin/env bash
# Builds the Rpa7z.dll Windows plugin (mingw-w64 cross-compile) and runs the
# native pickle/RPA parser unit tests, entirely inside Docker -- no need to
# install mingw-w64/cmake on the host.
#
# Usage: docker/build.sh [extra cmake --build args...]

set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/.."

IMAGE=rpa7z-build
docker build -t "$IMAGE" -f docker/Dockerfile docker

docker run --rm \
    -u "$(id -u):$(id -g)" \
    -e HOME=/tmp \
    -v "$PWD:/work" \
    -w /work \
    "$IMAGE" \
    bash -c '
        set -euo pipefail
        echo "== native build + tests =="
        cmake -S . -B build-native
        cmake --build build-native -j"$(nproc)"
        ctest --test-dir build-native --output-on-failure

        echo "== Windows cross-build (mingw-w64) =="
        cmake -S . -B build-win -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-w64-x86_64.toolchain.cmake -DCMAKE_BUILD_TYPE=Release
        cmake --build build-win -j"$(nproc)"

        echo "== done =="
        ls -la build-win/Rpa7z.dll
    '
