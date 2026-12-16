#!/usr/bin/env bash
# Builds the Rpa7z.dll Windows plugin (mingw-w64 cross-compile), the NSIS
# installer, and runs the native pickle/RPA parser unit tests -- entirely
# inside Docker, so there's no need to install mingw-w64/cmake/nsis on the
# host.
#
# Usage: docker/build.sh [extra cmake --build args...]

set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/.."

VERSION="${VERSION:-$(git describe --tags --always --dirty 2>/dev/null || echo 0.0.0-dev)}"

# VIProductVersion (NSIS) and VERSIONINFO's FILEVERSION/PRODUCTVERSION (the
# DLL's .rc resource) both need a strict X.X.X.X numeric quad -- VERSION
# above is a free-form display string and won't parse as one whenever
# we're not built exactly at a tag (e.g. "v0.1.2-3-gabcdef-dirty").
if [[ "$VERSION" =~ ^v?([0-9]+)\.([0-9]+)\.([0-9]+) ]]; then
    VERSION_NUMERIC="${BASH_REMATCH[1]}.${BASH_REMATCH[2]}.${BASH_REMATCH[3]}.0"
else
    VERSION_NUMERIC="0.0.0.0"
fi

IMAGE=rpa7z-build
docker build -t "$IMAGE" -f docker/Dockerfile docker

docker run --rm \
    -u "$(id -u):$(id -g)" \
    -e HOME=/tmp \
    -e VERSION="$VERSION" \
    -e VERSION_NUMERIC="$VERSION_NUMERIC" \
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
        cmake -S . -B build-win -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-w64-x86_64.toolchain.cmake -DCMAKE_BUILD_TYPE=Release -DRPA7Z_VERSION="$VERSION"
        cmake --build build-win -j"$(nproc)"

        echo "== installer (NSIS) =="
        (cd installer && makensis -DVERSION="$VERSION" -DVERSION_NUMERIC="$VERSION_NUMERIC" Rpa7z.nsi)

        echo "== done =="
        ls -la build-win/Rpa7z.dll installer/Rpa7zSetup-"$VERSION".exe
    '
