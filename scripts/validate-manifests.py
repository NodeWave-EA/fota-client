#!/usr/bin/env python3
"""Validate package metadata, Arduino layout, and repository workflow YAML syntax."""

import argparse
import json
import re
import sys
from pathlib import Path

import yaml


ROOT = Path(__file__).resolve().parents[1]
SEMVER = re.compile(r"^(0|[1-9]\d*)\.(0|[1-9]\d*)\.(0|[1-9]\d*)$")
PARENT_INCLUDE = re.compile(r'^\s*#\s*include\s*[<"]\.\./', re.MULTILINE)


def read_properties(path: Path) -> dict[str, str]:
    properties: dict[str, str] = {}
    for line_number, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
        stripped = line.strip()
        if not stripped or stripped.startswith("#"):
            continue
        if "=" not in line:
            raise ValueError(f"{path.name}:{line_number}: expected key=value")
        key, value = line.split("=", 1)
        if key.strip() in properties:
            raise ValueError(f"{path.name}:{line_number}: duplicate property {key.strip()}")
        properties[key.strip()] = value.strip()
    return properties


def validate() -> list[str]:
    errors: list[str] = []
    try:
        library = json.loads((ROOT / "library.json").read_text(encoding="utf-8"))
        component = yaml.safe_load((ROOT / "idf_component.yml").read_text(encoding="utf-8"))
        properties = read_properties(ROOT / "library.properties")

        for field in ("name", "version", "frameworks", "platforms", "build", "export"):
            if field not in library:
                errors.append(f"library.json is missing {field!r}")
        required_export_excludes = (
            "tests/**",
            "wiki/**",
            "docs/**",
            ".github/**",
            ".vscode/**",
            "build/**",
            ".pio/**",
        )
        export = library.get("export")
        if isinstance(export, dict):
            configured_excludes = export.get("exclude", [])
            for path in required_export_excludes:
                if path not in configured_excludes:
                    errors.append(f"library.json export.exclude must include {path!r}")

        required_properties = (
            "name",
            "version",
            "author",
            "maintainer",
            "sentence",
            "paragraph",
            "category",
            "architectures",
            "url",
            "includes",
        )
        for field in required_properties:
            if not properties.get(field):
                errors.append(f"library.properties is missing {field!r}")
        if properties.get("includes") != "fota-client.h":
            errors.append("library.properties includes must expose 'fota-client.h'")

        build = library.get("build")
        if not isinstance(build, dict) or build.get("includeDir") != "src":
            errors.append("library.json build.includeDir must be 'src'")
        elif not {"-<*>", "+<src/*.cpp>"}.issubset(set(build.get("srcFilter", []))):
            errors.append("library.json build.srcFilter must compile only Arduino src wrappers")

        if isinstance(export, dict) and "src/**" not in export.get("include", []):
            errors.append("library.json export.include must include 'src/**'")
        if isinstance(export, dict):
            for path in ("CMakeLists.txt", "idf_component.yml", "platforms/espressif32/espidf/**"):
                if path not in export.get("include", []):
                    errors.append(f"library.json export.include must include {path!r}")

        for source_dir in (
            ROOT / "core" / "src",
            ROOT / "platforms" / "espressif32" / "arduino",
            ROOT / "platforms" / "espressif8266" / "arduino",
        ):
            for source in sorted(source_dir.glob("*.cpp")):
                if not (ROOT / "src" / source.name).is_file():
                    errors.append(
                        f"Arduino src wrapper is missing for {source.relative_to(ROOT)}"
                    )
            for header in sorted(source_dir.glob("*.h")):
                if not (ROOT / "src" / header.name).is_file():
                    errors.append(
                        f"Arduino src header wrapper is missing for {header.relative_to(ROOT)}"
                    )

        arduino_examples = ROOT / "examples" / "arduino"
        for sketch in sorted(arduino_examples.rglob("*.ino")):
            if sketch.stem != sketch.parent.name:
                errors.append(f"Arduino sketch filename must match its folder: {sketch.relative_to(ROOT)}")
        for path in sorted(arduino_examples.rglob("*")):
            if path.is_file() and path.suffix in {".ino", ".h", ".cpp"}:
                contents = path.read_text(encoding="utf-8")
                if PARENT_INCLUDE.search(contents):
                    errors.append(
                        "Arduino example must not use parent-relative includes: "
                        f"{path.relative_to(ROOT)}"
                    )

        if properties.get("name", "").startswith("Arduino"):
            errors.append("library.properties name must not start with 'Arduino'")
        if not re.fullmatch(r".+ <[^<>@\s]+@[^<>@\s]+>", properties.get("maintainer", "")):
            errors.append("library.properties maintainer must include a name and email address")
        if properties.get("category") != "Communication":
            errors.append("library.properties category must be Communication")

        for field in ("version", "description", "license", "url", "files"):
            if field not in component:
                errors.append(f"idf_component.yml is missing {field!r}")
        if not isinstance(component.get("files"), dict):
            errors.append("idf_component.yml files must be a mapping")
        else:
            if not component["files"].get("include"):
                errors.append("idf_component.yml files.include must be non-empty")
            required_component_excludes = (
                "tests/**",
                "wiki/**",
                "docs/**",
                ".github/**",
                ".vscode/**",
                "build/**",
                ".pio/**",
            )
            component_excludes = component["files"].get("exclude", [])
            for path in required_component_excludes:
                if path not in component_excludes:
                    errors.append(f"idf_component.yml files.exclude must include {path!r}")

        versions = {
            "library.json": library.get("version"),
            "library.properties": properties.get("version"),
            "idf_component.yml": str(component.get("version", "")),
        }
        for source, version in versions.items():
            if not isinstance(version, str) or not SEMVER.fullmatch(version):
                errors.append(f"{source} version must be a numeric SemVer version")
        if len(set(versions.values())) != 1:
            version_list = ", ".join(f"{key}={value}" for key, value in versions.items())
            errors.append(f"library versions do not match: {version_list}")

        yaml_paths = [ROOT / "idf_component.yml", ROOT / ".pre-commit-config.yaml"]
        yaml_paths.extend(sorted((ROOT / ".github" / "workflows").glob("*.yml")))
        for path in yaml_paths:
            if path.exists():
                try:
                    yaml.safe_load(path.read_text(encoding="utf-8"))
                except yaml.YAMLError as error:
                    errors.append(f"invalid YAML in {path.relative_to(ROOT)}: {error}")

        markdownlint = json.loads((ROOT / ".markdownlint.json").read_text(encoding="utf-8"))
        if not isinstance(markdownlint, dict):
            errors.append(".markdownlint.json must contain a JSON object")
    except (OSError, ValueError, json.JSONDecodeError, yaml.YAMLError) as error:
        errors.append(str(error))
    return errors


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--tag", help="also check that a v-prefixed release tag matches all manifests")
    args = parser.parse_args()

    errors = validate()
    if args.tag and not errors:
        tag_match = re.fullmatch(
            r"v?(0|[1-9]\d*)\.(0|[1-9]\d*)\.(0|[1-9]\d*)"
            r"(?:-(?:0|[1-9]\d*|[0-9A-Za-z-]*[A-Za-z-][0-9A-Za-z-]*)"
            r"(?:\.(?:0|[1-9]\d*|[0-9A-Za-z-]*[A-Za-z-][0-9A-Za-z-]*))*)?",
            args.tag,
        )
        if not tag_match:
            errors.append(f"release tag {args.tag!r} is not vX.Y.Z or a prerelease of it")
        else:
            tag_version = ".".join(tag_match.groups())
            library = json.loads((ROOT / "library.json").read_text(encoding="utf-8"))
            properties = read_properties(ROOT / "library.properties")
            component = yaml.safe_load((ROOT / "idf_component.yml").read_text(encoding="utf-8"))
            manifest_versions = (
                library.get("version"),
                properties.get("version"),
                str(component.get("version")),
            )
            if any(version != tag_version for version in manifest_versions):
                errors.append(f"release tag {args.tag} does not match package manifest versions")

    if errors:
        for error in errors:
            print(f"error: {error}", file=sys.stderr)
        return 1
    print("Package manifests and workflow YAML are valid.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
