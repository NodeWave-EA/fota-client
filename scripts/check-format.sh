#!/usr/bin/env bash
set -euo pipefail

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$repo_root"

if ! command -v clang-format >/dev/null 2>&1; then
    echo "error: clang-format is required" >&2
    exit 127
fi

if (($# > 1)) || { (($# == 1)) && [[ "$1" != "--changed" ]]; }; then
    echo "Usage: $0 [--changed]" >&2
    exit 2
fi

if (($# == 1)); then
    if [[ -n "${GITHUB_BASE_REF:-}" ]]; then
        base_ref="origin/${GITHUB_BASE_REF}"
        git rev-parse --verify "$base_ref" >/dev/null 2>&1 || {
            echo "error: base ref $base_ref is not available" >&2
            exit 2
        }
        mapfile -t source_files < <(git diff --name-only --diff-filter=ACMR "${base_ref}...HEAD")
    elif [[ -n "${GITHUB_EVENT_BEFORE:-}" && "$GITHUB_EVENT_BEFORE" != "0000000000000000000000000000000000000000" ]]; then
        mapfile -t source_files < <(git diff --name-only --diff-filter=ACMR "$GITHUB_EVENT_BEFORE" HEAD)
    else
        mapfile -t source_files < <(git diff --name-only --diff-filter=ACMR HEAD)
    fi
    mapfile -t source_files < <(
        printf '%s\n' "${source_files[@]}" |
            grep -E '^(src|core|interfaces|platforms|tests|examples)/.*\.(h|hpp|c|cc|cpp|cxx|ino)$' || true
    )
else
    mapfile -d '' source_files < <(
        find src core interfaces platforms tests examples \
            \( -path '*/.pio' -o -path '*/.pio/*' -o -path '*/build' -o -path '*/build/*' \
               -o -path '*/managed_components' -o -path '*/managed_components/*' \) -prune -o \
            -type f \( -name '*.h' -o -name '*.hpp' -o -name '*.c' -o -name '*.cc' \
                       -o -name '*.cpp' -o -name '*.cxx' -o -name '*.ino' \) -print0
    )
fi

if ((${#source_files[@]} == 0)); then
    echo "No C/C++ files to check."
    exit 0
fi

clang-format --dry-run --Werror "${source_files[@]}"
