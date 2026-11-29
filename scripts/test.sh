#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD_DIR="$ROOT_DIR/build-tests"
SANITIZE="ON"
BUILD_EXAMPLES="OFF"
USE_CTEST="OFF"
DOCTEST_ARGS=()

while [[ $# -gt 0 ]]; do
  case "$1" in
    --no-sanitize)
      SANITIZE="OFF"
      BUILD_DIR="$ROOT_DIR/build-tests-nosan"
      shift
      ;;
    --with-examples)
      BUILD_EXAMPLES="ON"
      shift
      ;;
    --ctest)
      USE_CTEST="ON"
      shift
      ;;
    --update-snapshots)
      export UPDATE_SNAPSHOTS=1
      shift
      ;;
    -h|--help)
      cat <<EOF
Usage: scripts/test.sh [options] [-- doctest-args...]

Options:
  --no-sanitize       Disable ASan/UBSan (uses build-tests-nosan/)
  --with-examples     Also build example binaries
  --ctest             Run via ctest --output-on-failure
  --update-snapshots  Regenerate golden snapshot files (UPDATE_SNAPSHOTS=1)
  -h, --help          Show this help

Any remaining arguments are passed directly to cpptui_tests (e.g. -tc="*VTParser*").
EOF
      exit 0
      ;;
    --)
      shift
      DOCTEST_ARGS+=("$@")
      break
      ;;
    *)
      DOCTEST_ARGS+=("$1")
      shift
      ;;
  esac
done

cmake -S "$ROOT_DIR" -B "$BUILD_DIR" \
  -DCMAKE_BUILD_TYPE=Debug \
  -DCPPTUI_BUILD_TESTS=ON \
  -DCPPTUI_BUILD_EXAMPLES="$BUILD_EXAMPLES" \
  -DCPPTUI_SANITIZE="$SANITIZE"

cmake --build "$BUILD_DIR" -j

if [[ "$USE_CTEST" == "ON" ]]; then
  ctest --test-dir "$BUILD_DIR" --output-on-failure
else
  "$BUILD_DIR/cpptui_tests" ${DOCTEST_ARGS[@]+"${DOCTEST_ARGS[@]}"}
fi
