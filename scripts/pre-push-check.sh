#!/usr/bin/env bash
set -euo pipefail

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
build_dir="${FOTA_BUILD_DIR:-$repo_root/build}"

if [[ ! -f "$build_dir/CTestTestfile.cmake" ]]; then
    echo "Reminder: run 'cmake -S . -B build && cmake --build build && ctest --test-dir build --output-on-failure' before pushing."
    exit 0
fi

ctest --test-dir "$build_dir" --output-on-failure
