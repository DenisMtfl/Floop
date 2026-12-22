#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# The levels of BRASS's harmonics (engine/brass_data.inc), measured on the CC0 recordings of VSCO-2 Community Edition
# (https://github.com/sgossner/VSCO-2-CE, folder Brass; no recording goes into the firmware).
#   tools/mkbrass.py <a folder with the WAV files named below> engine/brass_data.inc
import os, sys, wave
import numpy as np
SRC, OUT = sys.argv[1], sys.argv[2]
NH = 40
# name, the air's centre (Hz), the file's name, its layers soft to loud, (the note in the file's name, MIDI note)
INST = [
    ('TRUMPET', 2200, 'Sum_SHTrumpet_sus_%s_v%d_rr1.wav', (1, 3), [('F2', 53), ('C3', 60), ('G3', 67), ('D4', 74), ('A4', 81)]),
    ('MUTED', 2600, 'Sum_SHTrumpet_harmonM-sus_%s_v%d_rr1.wav', (1, 3), [('C3', 60), ('G#3', 68), ('D4', 74)]),
    ('TROMBONE', 1300, 'tenortbn_sus_%s_v%d_1.wav', (1, 3), [('F1', 41), ('F2', 53), ('C3', 60), ('F3', 65)]),
    ('HORN', 900, 'MOHorn_sus_%s_v%d_1.wav', (1, 3), [('G1', 43), ('D2', 50), ('A2', 57), ('C3', 60)]),
    ('TUBA', 500, 'Tuba3_sus_%s_v%d_rr1_Mid.wav', (1, 3), [('A#0', 34), ('F1', 41), ('D2', 50), ('A#2', 58)])]
def read(p):
    w = wave.open(p); s, c = w.getsampwidth(), w.getnchannels()
    b = np.frombuffer(w.readframes(w.getnframes()), np.uint8).reshape(-1, s).astype(np.int64)
    x = sum(b[:, i] << (8 * i) for i in range(s)); x = np.where(x >= 1 << (8 * s - 1), x - (1 << (8 * s)), x)
    return x.reshape(-1, c)[:, 0] / (1 << (8 * s - 1)), w.getframerate()
def levels(p, note):
    x, sr = read(p); x = x[int(np.argmax(np.abs(x) > 0.02 * np.abs(x).max())):]
    f0 = 440 * 2 ** ((note - 69) / 12); s = x[int(.35 * sr):int(1.0 * sr)]
    S = np.abs(np.fft.rfft(s * np.hanning(len(s)), 1 << 18)); df = sr / (1 << 18)
    g = f0 * 2 ** (np.arange(-60, 61) / 1200)                       # the pitch it was really played at
    f = g[np.argmax([np.log(S[np.rint(q * np.arange(1, 9) / df).astype(int)] + 1e-7).sum() for q in g])]
    w = int(max(.045, 4 / f) * sr); t = np.arange(w); win = np.hanning(w); P = np.zeros(NH); n = 0
    for a in range(int(.35 * sr), int(1.0 * sr), int(.01 * sr)):
        q = x[a:a + w] * win; n += 1
        for k in range(1, NH + 1):
            if k * f < min(16000, .45 * sr): P[k - 1] += abs((q * np.exp(-2j * np.pi * f * k * t / sr)).sum()) ** 2
    d = 10 * np.log10(P / P.max() + 1e-12)
    d[0] = max(d[0], -24)                                           # (one microphone's low cut is not the instrument)
    q = np.rint(-d).astype(int) * 4                                 # (3.17.4: whole dB, they pack smaller; past 63 dB: silent)
    return np.where(q > 252, 255, np.clip(q, 0, 252))
rows, insts = [], []
for name, air, pat, layers, notes in INST:
    insts.append((name, air, len(rows), len(notes), len(layers), [n for _, n in notes]))
    for f, note in notes:
        for v in layers: rows.append((name, note, v, levels(os.path.join(SRC, pat % (f, v)), note)))
o = ['/* SPDX-License-Identifier: GPL-3.0-only', ' * Written by tools/mkbrass.py: how far each harmonic lies under the strongest, in 1/4 dB (rounded to whole dB), soft to loud.',
     ' * Measured on CC0 recordings (VSCO-2 Community Edition, Versilian Studios). */', '#define BR_NH %d' % NH, '#define BR_NINST %d' % len(insts),
     'typedef struct { float air; uint8_t first, nz, nd, root[5]; } br_inst;', 'static const br_inst br_insts[BR_NINST] = {']
o += ['    { %d.0f, %d, %d, %d, { %s } },   /* %s */' % (a, f, z, d, ', '.join(map(str, r)), n) for n, a, f, z, d, r in insts]
o += ['};', 'static const uint8_t br_level[%d][BR_NH] = {' % len(rows)]
o += ['    { %s },   /* %s %d, %d */' % (','.join(map(str, r)), n, m, v) for n, m, v, r in rows]
open(OUT, 'w').write('\n'.join(o + ['};']) + '\n')
print(len(rows), 'spectra,', len(rows) * NH, 'bytes')
