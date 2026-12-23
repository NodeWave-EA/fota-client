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

### Option 1: Using `prek` (recommended)

Install `prek` (tested with 0.6.2), `clang-format`, and Node.js/npm. Register
the repository hooks and run the complete suite with:

```sh
prek install
prek install --hook-type commit-msg
prek run --all-files
```

The hooks check whitespace, YAML/JSON syntax, large files and generated
artifacts, C/C++ and `.ino` formatting, package manifests, Markdown, Conventional
Commit subjects. Use either `prek` or the fallback below, not both.

### Option 2: Using Python `pre-commit` (fallback)

Install [pre-commit](https://pre-commit.com/) with
`python3 -m pip install --user pre-commit`, then register the same hooks and run
the complete suite:

```sh
pre-commit install
pre-commit install --hook-type commit-msg
pre-commit run --all-files
```

### Option 3: Direct Git hooks

If you do not want to install `prek` or `pre-commit`, you can hook the repository
scripts directly into `.git/hooks/`:

```sh
printf '#!/bin/sh\nexec ./scripts/check-format.sh\n' > .git/hooks/pre-commit
printf '#!/bin/sh\nexec python3 ./scripts/check-commit-message.py "$1"\n' > .git/hooks/commit-msg
chmod +x .git/hooks/pre-commit .git/hooks/commit-msg
```

*(Note: the direct hooks only check formatting and commit messages; use `prek`
or `pre-commit` for the full suite.)*

Run all repository formatting checks with `scripts/check-format.sh`; use
`scripts/format.sh` only when you intend to apply formatting to the full source
tree. Markdown linting is run in CI and through the pre-commit hook.
