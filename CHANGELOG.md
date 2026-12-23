# Changelog

All notable changes to this project are documented in this file.

This changelog follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

## [0.1.2] - 2026-12-23

### Added

- Add self-contained Arduino IDE sketches for ESP32 and ESP8266, including a top-level Basic example.
- Add standalone PlatformIO projects with `src/main.cpp` and local library dependencies.
- Add ESP-IDF examples under `examples/espidf/espressif32/`.

### Changed

- Reorganize examples into Arduino, PlatformIO, and ESP-IDF trees, with matching build and documentation paths.
- Include PlatformIO examples in package discovery and export Arduino adapter/core wrappers from `src/`.
- Expand formatting, manifest, Markdown, and Git hook checks, including `.ino` files; document `prek` with Python `pre-commit` as a fallback.
- Label release assets by ecosystem, include SHA-256 checksums, and optionally publish stable packages to the PlatformIO Registry.
- Add release installation notes and the matching changelog section to the generated GitHub Release body.

### Fixed

- Make Arduino Library Manager builds discover the portable core and ESP32/ESP8266 adapters through `src/`.
- Remove JSONC comments from the VS Code extension manifest so strict JSON validation passes.

### Documentation

- Update the README and platform/wiki guides for the reorganized examples and IDE workflows.

## [0.1.1] - 2026-12-19

### Added

- Add a top-level Arduino Basic sketch and include public headers and core sources in the library package.
- Add ESP32 W5500 Ethernet and cellular custom-transport examples for Arduino and ESP-IDF.
- Add API, architecture, configuration, platform, security, provisioning, and testing wiki guides.
- Add rolling prerelease packaging, wiki synchronization, and commit-message guidance.

### Changed

- Expand PlatformIO environments and CI builds across supported ESP32 variants and ESP8266.
- Improve release packaging and update README and contributor guidance for platform builds and local checks.

### Fixed

- Prepare Arduino package metadata and headers for Library Manager discovery.

## [0.1.0] - 2026-12-19

### Added

- Establish the portable C++14 FOTA core, hardware abstraction interfaces, and ESP32 Arduino, ESP32 ESP-IDF, and ESP8266 Arduino adapters.
- Add ESP32 Arduino, ESP-IDF, and ESP8266 example applications for basic, full-featured, manual-trigger, pinned-CA/NVS, and fail-closed security workflows.
- Add host unit and integration tests for authentication, transport, update lifecycle, signature/hash verification, rollback, and expiry handling.
- Add CMake, PlatformIO, ESP-IDF, and Arduino package metadata, plus build, formatting, lint, and release workflows.

### Changed

- Configure native platform crypto and TLS verification, including ESP32 PSA support, and document platform integration and security requirements.

[0.1.2]: https://github.com/NodeWave-EA/fota-client/compare/v0.1.1...v0.1.2
[0.1.1]: https://github.com/NodeWave-EA/fota-client/compare/v0.1.0...v0.1.1
[0.1.0]: https://github.com/NodeWave-EA/fota-client/commits/v0.1.0
