#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Pack only executable RAM for cold start. Keep the samples directly addressable."""
import lzma
import struct
import sys
from pathlib import Path

# Must match fw/unpack.c. One raw stream terminated by an end marker.
FILTERS = [dict(id=lzma.FILTER_LZMA1, dict_size=1 << 18, lc=2, lp=1, pb=1, preset=9)]


def checks(data):
    a = b = 0
    for (word,) in struct.iter_unpack("<I", data):
        a = (a * 0x01000193 + word) & 0xFFFFFFFF
        a ^= a >> 15
        b = ((b ^ a) * 0x9E3779B1) & 0xFFFFFFFF
    return a, b


def pack(data):
    if not data or len(data) % 4 or len(data) > 1 << 18:
        raise ValueError("unpack requires a word-aligned image within the dictionary")
    # Search only encoder settings. The on-device decoder and its RAM stay unchanged.
    # Include the previous configuration so packing cannot regress for a given input.
    def encode(**settings):
        return lzma.compress(data, format=lzma.FORMAT_RAW, filters=[dict(FILTERS[0], **settings)])
    original = encode()
    stream = min(original, *(encode(nice_len=n, depth=depth)
                             for n in (32, 64, 128, 273) for depth in (32, 512)), key=len)
    print(f"RAM stream: {len(original)} -> {len(stream)} bytes")
    if lzma.decompress(stream, format=lzma.FORMAT_RAW, filters=FILTERS) != data:
        raise ValueError("RAM image did not round-trip")
    padded = stream + bytes(-len(stream) % 4)
    return struct.pack("<5I", len(data), len(stream), *checks(data), checks(padded)[0]) + padded


if __name__ == "__main__":
    image = Path(sys.argv[1]).read_bytes()
    result = pack(image)
    Path(sys.argv[2]).write_bytes(result)
    print(f"RAM image: {len(image)} bytes packed into {len(result)} ({100 * len(result) / len(image):.1f}%)")
