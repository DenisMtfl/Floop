#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# The recorded brass: two user slots (FSMP, engine/sample.h) for USR1..USR4, which the BRASS engine plays instead of its
# own synthesis when they are there. From the CC0 recordings of VSCO-2 Community Edition
# (https://github.com/sgossner/VSCO-2-CE, folder Brass), their loudest layer, straight tone.
#   tools/mkbrasspack.py <a folder with the WAV files named below> <1|2> assets/brass-1.fsmp
# A pack's name says what it holds: "BRASS 1" the trumpet, "BRASS 2" the muted trumpet, trombone, horn and tuba, in this
# order; an instrument begins at each zone whose lowest key is 0.
import math, os, struct, sys, wave, zlib
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from bt_bank import STEP, IDX
SRC, WHICH, OUT = sys.argv[1], int(sys.argv[2]), sys.argv[3]
ROOM = 0x14000 - 512
T, M, B, H, U = ('Sum_SHTrumpet_sus_%s_v3_rr1.wav', 'Sum_SHTrumpet_harmonM-sus_%s_v3_rr1.wav', 'tenortbn_sus_%s_v3_1.wav',
                 'MOHorn_sus_%s_v3_1.wav', 'Tuba3_sus_%s_v3_rr1_Mid.wav')
# instrument: file, rate, seconds, notes (the name in the file, MIDI, channel)
PACKS = {1: [(T, 20000, 1.0, [('A2', 57, 1), ('D#3', 63, 0), ('G3', 67, 1), ('A#3', 70, 1), ('D4', 74, 1), ('F4', 77, 0), ('A4', 81, 1), ('C5', 84, 0)])],
         2: [(M, 20000, .80, [('D#3', 63, 1), ('A#3', 70, 1), ('F4', 77, 0)]),
             (B, 15000, .95, [('A#1', 46, 1), ('F2', 53, 0), ('C3', 60, 0), ('F3', 65, 0)]),
             (H, 11000, .95, [('A#1', 46, 1), ('F2', 53, 0), ('A2', 57, 0), ('C3', 60, 1)]),
             (U, 9000, .87, [('F1', 41, 1), ('F2', 53, 0)])]}
def read(p, ch):
    w = wave.open(p); s, c = w.getsampwidth(), w.getnchannels()
    b = np.frombuffer(w.readframes(w.getnframes()), np.uint8).reshape(-1, s).astype(np.int64)
    x = sum(b[:, i] << (8 * i) for i in range(s)); x = np.where(x >= 1 << (8 * s - 1), x - (1 << (8 * s)), x)
    return x.reshape(-1, c)[:, min(ch, c - 1)] / (1 << (8 * s - 1)), w.getframerate()
def pitch(x, sr, f0):                                           # the frequency really played, over the first harmonics
    s = x * np.hanning(len(x)); t = np.arange(len(s)) / sr; g = f0 * 2 ** (np.arange(-60, 61, 2) / 1200)
    q = range(1, min(9, int(.4 * sr / f0)))
    e = [sum(math.log(abs((s * np.exp(-2j * np.pi * h * k * t)).sum()) + 1e-9) for k in q) for h in g]
    return g[int(np.argmax(e))]
def resample(x, ratio, n):                                      # ratio: samples of x for one of ours; a windowed sinc
    fc = min(1.0, 1 / ratio) * .94; o = np.zeros(n); h = 48
    for i in range(n):
        c = i * ratio; a = int(c) - h + 1; k = np.arange(a, a + 2 * h); d = k - c; ok = (k >= 0) & (k < len(x))
        o[i] = (x[k[ok]] * np.sinc(fc * d[ok]) * fc * np.cos(np.pi * d[ok] / (2 * h + 2)) ** 2).sum()
    return o
def encode(x, ls, width=6):                                     # IMA ADPCM, the best of several ways at once (a plain encoder: 2 to 3 dB noisier)
    v = np.clip(np.rint(x * 32767), -32768, 32767).astype(int).tolist(); st = [(0.0, 0, 0, None)]; loop = None
    for n, s in enumerate(v):
        if n == ls:                                             # (one way only at the loop's start: its state is the zone's)
            st = [min(st)]; loop = (st[0][1], st[0][2])
        new = {}
        for e, p, i, path in st:
            q = STEP[i]; d = s - p; sg = 8 if d < 0 else 0; m = min(7, max(0, int(abs(d) * 4 / q)))
            for c in {m, max(0, m - 1), min(7, m + 1)}:
                dl = (q >> 3) + (q if c & 4 else 0) + (q >> 1 if c & 2 else 0) + (q >> 2 if c & 1 else 0)
                r = max(-32768, min(32767, p - dl if sg else p + dl)); j = max(0, min(88, i + IDX[c])); t = e + (s - r) ** 2
                if (r, j) not in new or t < new[r, j][0]: new[r, j] = (t, r, j, (path, c | sg))
        st = sorted(new.values(), key=lambda a: a[0])[:width]
    e, _, _, path = min(st, key=lambda a: a[0]); nib = []
    while path: path, c = path; nib.append(c)
    nib = nib[::-1] + [0] * (len(nib) & 1)
    return bytes(nib[k] | nib[k + 1] << 4 for k in range(0, len(nib), 2)), loop, 10 * math.log10(sum(a * a for a in v) / e)
def zone(name, rate, sec, midi, ch):
    x, sr = read(os.path.join(SRC, name), ch); f0 = 440 * 2 ** ((midi - 69) / 12)
    a = int(np.argmax(np.abs(x) > .025 * np.abs(x[:sr]).max())); x = x[max(0, a - int(.002 * sr)):]
    f = pitch(x[int(.35 * sr):int(1.0 * sr)], sr, f0)
    n = int(sec * rate) & ~1; y = resample(x, sr * f0 / f / rate, n + 64)     # (in tune: at its rate it is its note)
    # one cycle's mean removed, the level even from a quarter of a second on: a loop that does not breathe
    w = int(.06 * rate); e = np.sqrt(np.convolve(np.pad(y * y, (w, w), mode='edge'), np.hanning(2 * w + 1) / w, 'valid')); s0 = int(.25 * rate)
    ref = np.median(e[s0:n]); g = np.where(np.arange(len(y)) < s0, ref / e[s0], ref / e); y = y * g
    # the loop: its end meets its start in phase, over a crossfade
    le, xf = n - 1, int(.09 * rate); best = (-2, 0); tail = y[le - xf:le]
    for ls in range(int(.36 * rate), int(.55 * rate)):
        q = y[ls - xf:ls]; c = (q * tail).sum() / math.sqrt((q * q).sum() * (tail * tail).sum())
        if c > best[0]: best = (c, ls)
    c, ls = best; t = np.arange(xf) / xf; fo, fi = np.cos(t * np.pi / 2), np.sin(t * np.pi / 2); k = 1 / np.sqrt(1 + 2 * c * fo * fi)
    y[le - xf:le] = (tail * fo + y[ls - xf:ls] * fi) * k; y[le] = y[ls]; y = y[:n]
    y *= .16 / ref                                              # every zone as loud
    pk = np.abs(y).max(); y = np.where(np.abs(y) > .8, np.sign(y) * (.8 + .19 * np.tanh((np.abs(y) - .8) / .19)), y)
    data, st, snr = encode(y, ls)
    print('%-44s %d  %+5.1f cents  loop %.2f..%.2f s (%.3f)  peak %.2f  coded %.1f dB' % (name, midi, 1200 * math.log2(f / f0), ls / rate, n / rate, c, pk, snr))
    return data, n, ls, le, st
blob, zones = b'', []
for pat, rate, sec, notes in PACKS[WHICH]:
    for i, (nm, midi, ch) in enumerate(notes):
        d, n, ls, le, st = zone(pat % nm, rate, sec, midi, ch)
        lo = 0 if i == 0 else (notes[i - 1][1] + midi) // 2 + 1; hi = 127 if i + 1 == len(notes) else (midi + notes[i + 1][1]) // 2
        zones.append(struct.pack('<IIIIIhhBBBB', len(blob), n, ls, le, round(rate * 65536 / 44100), midi * 16, st[0], st[1], lo, hi, 1)); blob += d
assert len(zones) <= 16 and len(blob) <= ROOM, (len(zones), len(blob), ROOM)
head = struct.pack('<IHBB8sIIII', 0x504D5346, 1, len(zones), 0, b'BRASS %d\0' % WHICH, len(blob), zlib.crc32(blob), 0, 0) + b''.join(zones)
open(OUT, 'wb').write(head + b'\xff' * (512 - len(head)) + blob)
print(OUT, len(zones), 'zones', 512 + len(blob), 'of', ROOM + 512, 'bytes')
