#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Check the bank used in Floop 3.5.0, including sample, loop and seek data."""
import hashlib
from pathlib import Path
import struct
import sys

DIGEST = "eb36a733c29430dfa707d16e5c776c52f1e8d0209fcf10365f2962d7ffe45410"
BANK_AT = 0x51000
AREA_END = 0x74000


def verify(bank, area=None):
    if hashlib.sha256(bank).hexdigest() != DIGEST:
        raise ValueError("unexpected factory bank, expected the exact 3.5.0 asset")
    _, _, sets, zones = struct.unpack_from("<IHHH", bank)
    if area is not None:
        if len(area) > AREA_END or area[BANK_AT:] != bank:
            raise ValueError("factory bank misplaced or changed in application area")
        print(f"Application area: {len(area)} / {AREA_END} bytes")
    print(f"3.5.0 bank verified: {len(bank)} bytes, {sets} sets, {zones} zones, SHA256 {DIGEST}")


if __name__ == "__main__":
    verify(*(Path(arg).read_bytes() for arg in sys.argv[1:]))
