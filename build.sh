#!/usr/bin/env bash
# Builds HPDL-Planner. Requires: cmake (>=3.20), g++ >= 13 (C++23).
set -euo pipefail
cd "$(dirname "$0")"
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j"$(nproc)"
echo
echo "Listo ->  ./build/planner --help"
