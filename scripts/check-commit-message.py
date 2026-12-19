#!/usr/bin/env python3
"""Validate Conventional Commit subjects used by local hooks and CI."""

import argparse
import re
import sys
from pathlib import Path


SUBJECT_PATTERN = re.compile(
    r"^(feat|fix|docs|refactor|test|chore|ci|style|perf)"
    r"(\([a-z0-9._/-]+\))?!?: .+$"
)


def validate(subject: str) -> bool:
    subject = subject.strip()
    if SUBJECT_PATTERN.fullmatch(subject):
        return True
    print(f"invalid Conventional Commit subject: {subject}", file=sys.stderr)
    print(
        "Use type(scope): subject, for example 'fix(transport): handle timeout'.",
        file=sys.stderr,
    )
    return False


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("message_file", nargs="?")
    parser.add_argument("--stdin", action="store_true")
    args = parser.parse_args()

    if args.stdin:
        subjects = sys.stdin.read().splitlines()
    elif args.message_file:
        subjects = Path(args.message_file).read_text(encoding="utf-8").splitlines()
    else:
        parser.error("provide a commit-message file or --stdin")

    subject = next((line for line in subjects if line.strip()), "")
    return 0 if validate(subject) else 1


if __name__ == "__main__":
    raise SystemExit(main())
