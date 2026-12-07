#!/usr/bin/env python3
"""Package matching, verified FM-1 and RemoteFM1 artifacts for a release."""
import argparse
import hashlib
import re
import shutil
from pathlib import Path
from zipfile import ZIP_DEFLATED, ZipFile


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def verify_artifact(folder, commit, expected_names):
    if (folder / "SOURCE-COMMIT.txt").read_text().strip() != commit:
        raise ValueError(f"{folder}: source commit mismatch")
    checksums = {}
    for line in (folder / "SHA256SUMS.txt").read_text().splitlines():
        checksum, name = line.split(maxsplit=1)
        checksums[name.strip()] = checksum
    if set(checksums) != set(expected_names):
        raise ValueError(f"{folder}: unexpected firmware files in checksum manifest")
    for name in expected_names:
        path = folder / name
        if not path.is_file() or path.stat().st_size == 0 or digest(path) != checksums[name]:
            raise ValueError(f"{path}: missing, empty or checksum mismatch")


def pack(folder, destination):
    with ZipFile(destination, "w", compression=ZIP_DEFLATED) as archive:
        for path in sorted(folder.rglob("*")):
            if path.is_file():
                archive.write(path, path.relative_to(folder))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("version")
    parser.add_argument("commit")
    parser.add_argument("--hardware", type=Path, default=Path("release-input/fm1"))
    parser.add_argument("--remote", type=Path, default=Path("release-input/rfm1"))
    parser.add_argument("--output", type=Path, default=Path("release-dist"))
    args = parser.parse_args()
    version = args.version
    if not re.fullmatch(r"[0-9]+\.[0-9]+\.[0-9]+[-A-Za-z0-9.]*", version):
        raise ValueError(f"Invalid firmware version: {version!r}")
    fm1_names = [f"Floop-{version}-installer.html", f"Floop-{version}.area"]
    remote_names = [f"sloop_studio_link-{version}.rfm1"]
    verify_artifact(args.hardware, args.commit, fm1_names)
    verify_artifact(args.remote, args.commit, remote_names)

    args.output.mkdir()
    for folder, names, target in (
        (args.hardware, fm1_names, "FM1"),
        (args.remote, remote_names, "RemoteFM1"),
    ):
        for name in names:
            shutil.copy2(folder / name, args.output / name)
        pack(folder, args.output / f"Floop-{version}-{target}.zip")
    (args.output / "SOURCE-COMMIT.txt").write_text(args.commit + "\n")
    manifest = "".join(
        f"{digest(path)}  {path.name}\n"
        for path in sorted(args.output.iterdir())
    )
    (args.output / "SHA256SUMS.txt").write_text(manifest)


if __name__ == "__main__":
    main()

