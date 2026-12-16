#!/usr/bin/env python3
"""Stage published RemoteFM1 modules beside the static browser host."""
import hashlib
import json
from pathlib import Path
import re
import shutil
import subprocess

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "_site"
REPO = "DenisMtfl/Floop"


def gh(*args):
    return subprocess.check_output(["gh", "api", *args])


def asset(entry):
    data = gh("-H", "Accept: application/octet-stream",
              f"repos/{REPO}/releases/assets/{int(entry['id'])}")
    if len(data) != entry["size"]:
        raise ValueError("Incomplete download")
    return data


def main():
    (OUT / "modules").mkdir(parents=True, exist_ok=True)
    for name in ("index.html", "style.css", "engine.js", "player.js"):
        shutil.copyfile(ROOT / "play" / name, OUT / name)
    pages = json.loads(gh("--paginate", "--slurp", f"repos/{REPO}/releases?per_page=100"))
    catalog = []
    for page in pages:
        for release in page:
            tag = release["tag_name"]
            if release["draft"] or not re.fullmatch(r"v[0-9][A-Za-z0-9.-]{0,100}", tag):
                continue
            assets = {x["name"]: x for x in release["assets"]}
            name = f"sloop_studio_link-{tag[1:]}.rfm1"
            if name not in assets:
                continue
            checksums = asset(assets["SHA256SUMS.txt"]).decode().splitlines()
            data = asset(assets[name])
            digest = hashlib.sha256(data).hexdigest()
            if not data.startswith(b"\x00asm") or [digest, name] not in [s.split() for s in checksums]:
                raise ValueError(f"{tag}: invalid WebAssembly module or checksum")
            (OUT / "modules" / name).write_bytes(data)
            catalog.append(dict(tag=tag, file=name, sha256=digest, published=release["published_at"]))
            print(tag, digest)
    if not catalog:
        raise ValueError("No verified release modules")
    catalog.sort(key=lambda i: i["published"], reverse=True)
    (OUT / "releases.json").write_text(json.dumps(catalog, indent=2), encoding="utf-8")


if __name__ == "__main__":
    main()
