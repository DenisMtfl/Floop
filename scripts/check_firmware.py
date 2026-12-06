#!/usr/bin/env python3
"""Validate all shipped firmware artifacts without accessing any hardware."""
import hashlib
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
EXPECTED = {
    "firmware/fm1/SLOOP-3.4.4-BT-USB-installer.html",
    "firmware/fm1/SLOOP-3.4.4-BT-USB.area",
    "firmware/fm1/SLOOP-editor.html",
    "firmware/esp32/ESP32-S3-N16R8-first-install.bin",
    "firmware/esp32/app.bin",
    "firmware/esp32/bootloader.bin",
    "firmware/esp32/partitions.bin",
}


def main():
    manifest = {}
    for number, line in enumerate(
        (ROOT / "SHA256SUMS.txt").read_text(encoding="utf-8").splitlines(), 1
    ):
        match = re.fullmatch(r"([0-9a-fA-F]{64})  (.+)", line)
        if not match:
            raise ValueError(f"Malformed manifest line {number}")
        digest, name = match.groups()
        if name not in EXPECTED or name in manifest:
            raise ValueError(f"Unexpected or duplicate manifest path: {name}")
        manifest[name] = digest.lower()
    if set(manifest) != EXPECTED:
        raise ValueError(f"Missing manifest paths: {sorted(EXPECTED - set(manifest))}")

    actual_files = {
        p.relative_to(ROOT).as_posix()
        for p in (ROOT / "firmware").rglob("*")
        if p.is_file()
    }
    if actual_files != EXPECTED:
        raise ValueError(
            f"Unexpected firmware files: {sorted(actual_files - EXPECTED)}; "
            f"missing: {sorted(EXPECTED - actual_files)}"
        )

    for name, expected in sorted(manifest.items()):
        path = ROOT / name
        if path.is_symlink() or ROOT not in path.resolve().parents:
            raise ValueError(f"Invalid artifact path: {name}")
        with path.open("rb") as stream:
            sha = hashlib.sha256()
            for block in iter(lambda: stream.read(1024 * 1024), b""):
                sha.update(block)
        if sha.hexdigest() != expected:
            raise ValueError(f"SHA-256 mismatch: {name}")
        print(f"OK  {name}")

    esp = ROOT / "firmware/esp32"
    image = (esp / "ESP32-S3-N16R8-first-install.bin").read_bytes()
    if len(image) != 16 * 1024 * 1024:
        raise ValueError("Merged image is not exactly 16 MiB")
    for name, offset, maximum in (
        ("bootloader.bin", 0x0, 0x8000),
        ("partitions.bin", 0x8000, 0x1000),
        ("app.bin", 0x10000, 0x200000),
    ):
        component = (esp / name).read_bytes()
        if not 0 < len(component) <= maximum:
            raise ValueError(f"Component has invalid length: {name}")
        if image[offset : offset + len(component)] != component:
            raise ValueError(f"Merged image does not contain {name} at 0x{offset:X}")
    print("PASS: firmware hashes and ESP32-S3 merged image layout")


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError) as error:
        print(f"FAIL: {error}", file=sys.stderr)
        sys.exit(1)
