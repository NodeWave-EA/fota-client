#!/usr/bin/env python3
"""Verify a PlatformIO package archive and produce an Arduino-installable ZIP."""

import argparse
from pathlib import Path, PurePosixPath
import tarfile
import zipfile


ROOT = Path(__file__).resolve().parents[1]
PACKAGE_FILES = {
    "CMakeLists.txt",
    "CHANGELOG.md",
    "idf_component.yml",
    "library.json",
    "library.properties",
    "src/fota-client.h",
    "src/esp32_updater.h",
    "src/esp8266_updater.h",
    "examples/arduino/espressif32/FullFeatured/FullFeatured.ino",
    "examples/platformio/espressif32/Basic/platformio.ini",
    "examples/espidf/espressif32/Basic/CMakeLists.txt",
    "platforms/espressif32/espidf/CMakeLists.txt",
}
SOURCE_DIRS = (
    ROOT / "src",
    ROOT / "platforms/espressif32/arduino",
    ROOT / "platforms/espressif8266/arduino",
)
EXAMPLE_DIRS = (
    ROOT / "examples/arduino",
    ROOT / "examples/platformio",
    ROOT / "examples/espidf",
)
EXCLUDED_PARTS = {".pio", ".idea", "build", "managed_components"}


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("platformio_archive", type=Path)
    parser.add_argument("arduino_archive", type=Path)
    args = parser.parse_args()

    with tarfile.open(args.platformio_archive, "r:gz") as package:
        members = [member for member in package.getmembers() if member.isfile()]
        archived_paths = {member.name for member in members}
        required_paths = set(PACKAGE_FILES)

        for directory in SOURCE_DIRS:
            required_paths.update(
                path.relative_to(ROOT).as_posix()
                for path in directory.rglob("*")
                if path.is_file()
                and not EXCLUDED_PARTS.intersection(path.relative_to(ROOT).parts)
                and path.suffix in {".h", ".cpp"}
            )
        for directory in EXAMPLE_DIRS:
            required_paths.update(
                path.relative_to(ROOT).as_posix()
                for path in directory.rglob("*")
                if path.is_file()
                and not EXCLUDED_PARTS.intersection(path.relative_to(ROOT).parts)
            )

        missing = sorted(required_paths - archived_paths)
        if missing:
            raise SystemExit("PlatformIO archive is missing required files: " + ", ".join(missing))

        forbidden = sorted(
            path
            for path in archived_paths
            if EXCLUDED_PARTS.intersection(PurePosixPath(path).parts)
            or PurePosixPath(path).name == ".env"
            or PurePosixPath(path).name.startswith(".env.")
            or PurePosixPath(path).suffix == ".log"
        )
        if forbidden:
            raise SystemExit("Build artifacts or environment files found: " + ", ".join(forbidden))

        invalid_sketches = []
        for path in archived_paths:
            sketch = PurePosixPath(path)
            if (
                path.startswith("examples/arduino/")
                and sketch.suffix == ".ino"
                and sketch.stem != sketch.parent.name
            ):
                invalid_sketches.append(path)
        if invalid_sketches:
            raise SystemExit(
                "Arduino sketch names do not match their folders: "
                + ", ".join(sorted(invalid_sketches))
            )

        for project_file in (ROOT / "examples/platformio").rglob("platformio.ini"):
            main_cpp = project_file.parent / "src" / "main.cpp"
            if not main_cpp.is_file() or main_cpp.relative_to(ROOT).as_posix() not in archived_paths:
                raise SystemExit(f"PlatformIO example is incomplete: {project_file.parent}")

        with zipfile.ZipFile(
            args.arduino_archive, "w", compression=zipfile.ZIP_DEFLATED
        ) as arduino:
            for member in members:
                relative_path = PurePosixPath(member.name)
                if relative_path.is_absolute() or ".." in relative_path.parts:
                    raise SystemExit(f"Unsafe package path: {member.name}")
                content = package.extractfile(member)
                if content is None:
                    raise SystemExit(f"Unable to read packaged file: {member.name}")
                arduino.writestr(f"fota-client/{member.name}", content.read())

    with zipfile.ZipFile(args.arduino_archive) as arduino:
        zip_paths = set(arduino.namelist())
        required_zip_paths = {
            "fota-client/library.properties",
            "fota-client/src/fota-client.h",
            "fota-client/src/esp32_updater.h",
            "fota-client/src/esp8266_updater.h",
        }
        missing = sorted(required_zip_paths - zip_paths)
        if missing:
            raise SystemExit("Arduino ZIP is missing required files: " + ", ".join(missing))

    print(
        f"Verified {len(archived_paths)} package files and created "
        f"Arduino ZIP with {len(zip_paths)} entries."
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
