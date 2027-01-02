#!/usr/bin/env bash
# Builds the PS5 package in Docker. Extra arguments go to CMake, e.g. -DDEBUGLOG=ON
set -e
cd "$(dirname "$0")"

docker build -t apollo-ps5-sdk - < Dockerfile
docker run --rm -v "$PWD:/src" apollo-ps5-sdk bash -c '
  set -e
  "$LIBRE_SCE_SDK/bin/prospero-cmake" -S . -B build -DCMAKE_VERBOSE_MAKEFILE=OFF "$@"
  make -C build -j"$(nproc)"
' build "$@"

ls -l build/*.pkg
