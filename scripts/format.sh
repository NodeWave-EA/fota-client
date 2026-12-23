#!/usr/bin/env bash
set -euo pipefail

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$repo_root"

if ! command -v clang-format >/dev/null 2>&1; then
    echo "error: clang-format is required" >&2
    exit 127
fi

mapfile -d '' source_files < <(
    find src core interfaces platforms tests examples \
        \( -path '*/.pio' -o -path '*/.pio/*' -o -path '*/build' -o -path '*/build/*' \
           -o -path '*/managed_components' -o -path '*/managed_components/*' \) -prune -o \
        -type f \( -name '*.h' -o -name '*.hpp' -o -name '*.c' -o -name '*.cc' \
                   -o -name '*.cpp' -o -name '*.cxx' -o -name '*.ino' \) -print0
)

if ((${#source_files[@]} == 0)); then
    echo "No C/C++ source files found."
    exit 0
fi

clang-format -i "${source_files[@]}"
