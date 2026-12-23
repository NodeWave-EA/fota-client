# Contributing

## Commit messages

Use Conventional Commits. The accepted types are `feat:`, `fix:`, `docs:`,
`refactor:`, `test:`, `chore:`, `ci:`, `style:`, and `perf:`. Add a concise
imperative subject and an optional lowercase scope, for example:

```text
fix(transport): handle interrupted reads
```

Breaking changes use `!` before the colon and must be described in the commit
body, for example `feat(api)!: change the manifest contract`.

## Versions and releases

Use Semantic Versioning and publish tags as `vX.Y.Z`, such as `v0.1.0`.
Update the package manifests and `CHANGELOG.md` in the release commit. The
release workflow checks that the tag matches `library.json`,
`library.properties`, and `idf_component.yml`.

## Pull requests and releases

Open a pull request against `main` or `master` with a Conventional Commit
title. CI validates changed C/C++ formatting, package metadata, host tests,
PlatformIO example builds, and the ESP-IDF Basic example. Address failures
before merging.

After merging a release change, push its `vX.Y.Z` tag. The release workflow
runs host tests, packages the library, creates a GitHub Release with generated
notes, and publishes to the PlatformIO Registry when `PLATFORMIO_TOKEN` is
configured. ESP Component Registry publishing remains optional.

## Local checks and hooks

### Option 1: Using `pre-commit` (recommended)

Install [pre-commit](https://pre-commit.com/) with
`python3 -m pip install --user pre-commit` and install `clang-format` and
Node.js/npm. Enable the repository hooks:

```sh
pre-commit install
pre-commit install --hook-type commit-msg
pre-commit install --hook-type pre-push
```

The hooks check whitespace, YAML/JSON syntax, large files and generated
artifacts, C/C++ and `.ino` formatting, package manifests, Markdown, Conventional
Commit subjects, and remind you to run CTest before pushing.

### Option 2: Direct Git hooks (without installing `pre-commit`)

If you do not want to install `pre-commit`, you can hook the repository scripts
directly into `.git/hooks/`:

```sh
printf '#!/bin/sh\nexec ./scripts/check-format.sh\n' > .git/hooks/pre-commit
printf '#!/bin/sh\nexec python3 ./scripts/check-commit-message.py "$1"\n' > .git/hooks/commit-msg
chmod +x .git/hooks/pre-commit .git/hooks/commit-msg
```

*(Note: `pre-commit` is still recommended for the extra YAML/JSON syntax and
whitespace checks.)*

Run all repository formatting checks with `scripts/check-format.sh`; use
`scripts/format.sh` only when you intend to apply formatting to the full source
tree. Markdown linting is run in CI and through the pre-commit hook.
