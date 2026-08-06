# Build environment for Rpa7z: mingw-w64 (to cross-compile the Windows
# plugin DLL) + cmake + a host compiler (for the portable pickle/RPA parser
# unit tests) + Python 3 (to generate test fixtures).
#
# Intentionally contains no baked-in non-root user: docker/build.sh runs
# containers from this image with `-u $(id -u):$(id -g)`, so files written
# into the bind-mounted repo are owned by the invoking host user, not root.
# None of the tools here need a resolvable /etc/passwd entry or a writable
# $HOME, so this needs no extra setup for that to work.

FROM debian:12-slim

RUN apt-get update && apt-get install -y --no-install-recommends \
        build-essential \
        cmake \
        mingw-w64 \
        python3 \
        nsis \
        git \
        ca-certificates \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /work
