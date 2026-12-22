#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""One offline HTML file with the browser player and the given modules, newest first.

  python3 scripts/build-local.py OUT.html NEWEST.rfm1 [OLDER.rfm1 ...]
"""
import base64
import gzip
import hashlib
import json
from pathlib import Path
import re
import sys

PLAY = Path(__file__).resolve().parents[1] / "play"


def once(text, old, new):
    if text.count(old) != 1:
        raise SystemExit(f"build-local: expected one {old!r}")
    return text.replace(old, new)


def main():
    out, modules = Path(sys.argv[1]), [Path(p) for p in sys.argv[2:]]
    if not modules:
        raise SystemExit(__doc__)
    releases = []
    for path in modules:
        data = path.read_bytes()
        name = re.fullmatch(r"sloop_studio_link-(\d+\.\d+\.\d+[-\w.]*)\.rfm1", path.name)
        if not data.startswith(b"\0asm") or not name:
            raise SystemExit(f"{path}: not a Floop RemoteFM1 module")
        releases.append(dict(tag="v" + name[1], file=path.name, sha256=hashlib.sha256(data).hexdigest(),
                             data=base64.b64encode(gzip.compress(data, 9, mtime=0)).decode()))
    bundle = json.dumps(dict(engine=(PLAY / "engine.js").read_text(), releases=releases)).replace("<", "\\u003c")
    player = (PLAY / "player.js").read_text()
    if "</script" in player:
        raise SystemExit("player.js cannot be inlined")
    page = (PLAY / "index.html").read_text()
    page = once(page, re.search(r'<link rel="stylesheet"[^>]*>', page)[0], "<style>" + (PLAY / "style.css").read_text() + "</style>")
    page = once(page, re.search(r'<script src="./player.js[^>]*></script>\n', page)[0], "")
    page = once(page, "</body>", f"<script>window.FLOOP_LOCAL={bundle};</script>\n<script>\n{player}</script>\n</body>")
    page = once(page, "BROWSER EDITION", "LOCAL EDITION")
    out.write_text(page, encoding="utf-8")
    print(f"{out}: {len(page) // 1024} KB, " + ", ".join(r["tag"] for r in releases))


if __name__ == "__main__":
    main()
