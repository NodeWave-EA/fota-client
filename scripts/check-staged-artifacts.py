#!/usr/bin/env python3
"""Reject generated build/cache files and environment files from the Git index."""

import subprocess
import sys
from pathlib import PurePosixPath


BLOCKED_PARTS = {".pio", ".idea", "build", "managed_components"}


def main() -> int:
    result = subprocess.run(
        ["git", "diff", "--cached", "--name-only", "--diff-filter=ACMRT"],
        check=True,
        capture_output=True,
        text=True,
    )
    violations = []
    for raw_path in result.stdout.splitlines():
        path = PurePosixPath(raw_path)
        name = path.name.lower()
        if (
            BLOCKED_PARTS.intersection(path.parts)
            or name == ".env"
            or name.startswith(".env.")
            or name.endswith(".log")
        ):
            violations.append(raw_path)

    if violations:
        print(
            "error: generated artifacts, logs, and environment files must not be staged:",
            file=sys.stderr,
        )
        for path in violations:
            print(f"  {path}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
