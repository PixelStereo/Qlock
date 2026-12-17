#!/bin/sh
set -eu
cd "$(dirname "$0")"
cmake -S . -B build/qlock -DCMAKE_BUILD_TYPE=Release "$@"
cmake --build build/qlock --parallel
