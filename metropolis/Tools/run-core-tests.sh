#!/usr/bin/env bash
# Builds GenesisCore standalone (same restrictions as Unreal: no exceptions, no RTTI,
# -Wshadow -Werror) and runs the unit tests. Usage: Tools/run-core-tests.sh [--sanitize]
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
BUILD="${BUILD_DIR:-$ROOT/Tests/Core/build}"
EXTRA=()
if [[ "${1:-}" == "--sanitize" ]]; then EXTRA+=(-DGENESIS_SANITIZE=ON); fi
cmake -S "$ROOT/Tests/Core" -B "$BUILD" "${EXTRA[@]}"
cmake --build "$BUILD" --parallel
"$BUILD/genesis_tests"
