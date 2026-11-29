#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD_DIR="$ROOT_DIR/build-smoke"

cmake -S "$ROOT_DIR" -B "$BUILD_DIR" \
  -DCMAKE_BUILD_TYPE=Debug \
  -DCPPTUI_BUILD_EXAMPLES=ON \
  -DCPPTUI_BUILD_TESTS=OFF

cmake --build "$BUILD_DIR" -j

BINARIES=()
for src in "$ROOT_DIR"/examples/*.cpp; do
  name="$(basename "$src" .cpp)"
  BINARIES+=("$BUILD_DIR/$name")
done

python3 "$ROOT_DIR/scripts/smoke.py" "${BINARIES[@]}"
