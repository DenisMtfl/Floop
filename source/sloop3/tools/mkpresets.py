#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Writes app/preset_data.c: the factory sounds. SLOOP 2.8.5's 153 sounds as they are (docs/sloop/facts.json, read from
# SLOOP's sources by tools/sloopfacts.py: their values, not SLOOP's code), for each engine SLOOP 3 has; then the drum
# kits. The gains (all as loud) come from tools/levels.txt, made by build/level_tool (make levels). Also the map from
# SLOOP's sounds (its engine, its place in that engine's list) to ours, for the import of SLOOP's projects.
#   tools/mkpresets.py app/preset_data.c
import json, os, re, sys

HERE = os.path.dirname(os.path.abspath(__file__))
facts = json.load(open(os.path.join(HERE, '..', 'docs', 'sloop', 'facts.json'), encoding='utf-8'))
# SLOOP's engines (its order) as SLOOP 3's: None = not written yet (its sounds wait)
ENG = ['ENG_VA', 'ENG_FM', 'ENG_PD', 'ENG_LOFI', 'ENG_SAMPLE', 'ENG_VOICE', 'ENG_TRIO', 'ENG_WHEEL', 'ENG_GRAIN', 'ENG_FM6', 'ENG_PHYS', 'ENG_NOISE']
KIND = {'BASS': 'K_BASSE', 'KEYS': 'K_KEYS', 'ORGAN': 'K_ORGUE', 'PAD': 'K_PAD', 'LEAD': 'K_LEAD', 'PLUCK': 'K_PLUCK',
        'STAB': 'K_BRASS', 'FX': 'K_FX'}
KINDS = ['BASS', 'KEYS', 'ORGAN', 'PAD', 'LEAD', 'PLUCK', 'STAB', 'VOICE', 'FX', 'KIT']
# SLOOP's track parameters (P_*) as ours (engine.h SP_*, presets.h PX_*)
SP = {'P_ATK': 'SP_ATK', 'P_DEC': 'SP_DEC', 'P_SUS': 'SP_SUS', 'P_REL': 'SP_REL', 'P_ED_FLT': 'SP_EFLT', 'P_ED_PIT': 'SP_EPIT',
      'P_ED_SHP': 'SP_ESHP', 'P_ED_FX': 'SP_TRIM', 'P_LRATE': 'SP_LRATE', 'P_LWAVE': 'SP_LWAVE', 'P_LPHASE': 'SP_LPHASE',
      'P_LFADE': 'SP_LFADE', 'P_LD_PIT': 'SP_LPIT', 'P_LD_FLT': 'SP_LFLT', 'P_LD_SHP': 'SP_LSHP', 'P_LD_AMP': 'SP_LAMP',
      'P_LSYNC': 'SP_LSYNC', 'P_LTRIG': 'SP_LTRIG', 'P_LPOL': 'SP_LPOL', 'P_ESYNC': 'SP_ESYNC', 'P_VOICE': 'SP_VOICE',
      'P_GLIDE': 'SP_GLIDE', 'P_GLMODE': 'SP_GLMODE', 'P_PRIO': 'SP_PRIO', 'P_ALLOC': 'SP_ALLOC', 'P_DETUNE': 'SP_DETUNE',
      'P_FTYPE': 'SP_FTYPE', 'P_DIST': 'SP_DIST', 'P_ITYPE': 'SP_ITYPE', 'P_IA': 'SP_IA', 'P_IB': 'SP_IB', 'P_IC': 'SP_IC',
      'P_IMIX': 'SP_IMIX', 'P_SLCR': 'SP_SLCR', 'P_SLPAT': 'SP_SLPAT', 'P_SLRATE': 'SP_SLRATE', 'P_SLDEPTH': 'SP_SLDEPTH',
      'P_TRANS': 'PX_TRANS'}
kind_of = {(k[1], k[2]): k[0] for k in facts['kinds']}

gains = {}
lv = os.path.join(HERE, 'levels.txt')
if os.path.exists(lv):
    for line in open(lv, encoding='utf-8'):
        if '\t' in line: n, g = line.rstrip('\n').split('\t'); gains[n] = float(g)

rows, smap = [], [[] for _ in range(12)]
for e in facts['engines']:
    for k, p in enumerate(e['presets']):
        if ENG[e['index']] is None: smap[e['index']].append(0xFF); continue
        smap[e['index']].append(len(rows))
        rows.append((p['name'], ENG[e['index']], KIND[kind_of.get((e['index'], p['name']), 'FX')], p))
# the drum kits, SLOOP's: its General MIDI sampled kit and four treatments, then its 32 synthesised kits (E0: the kit)
KITS = facts['drum_kits'][:5] + [k['name'] for k in facts['synth_kits']]

def c(v): return str(int(v))
out = ['/* SPDX-License-Identifier: GPL-3.0-only',
       ' * The factory sounds (presets.h), written by tools/mkpresets.py (edit the script, not this file): SLOOP 2.8.5\'s',
       ' * sounds, their values as SLOOP has them (docs/sloop/facts.json), then the drum kits. The gain makes them all as',
       ' * loud (tools/levels.txt, from build/level_tool). */',
       '#include "presets.h"', '',
       'const char *const gb_kind_name[K_N] = { ' + ', '.join('"%s"' % k for k in KINDS) + ' };',
       'const gb_preset gb_presets[] = {']
for name, eng, kind, p in rows:
    fx = p['fx'] or [0, 0, 0, 0]
    arp = [a + 1 for a in p['arp']] if p['arp'] else [0, 0, 0, 0]
    xs = []
    lead = kind == 'K_LEAD'   # (4.0.10, Sam: the leads POLY, to play chords; the basses stay MONO)
    for k, v in p['x']:
        if k in SP and not (lead and k == 'P_VOICE'): xs += [SP[k], c(v)]
    xs = (xs + ['-1'] * 8)[:8]
    g = gains.get(name, 1.0)
    out.append('    { %-14s %s, %s, { %s }, { %s }, %d, %d, { %s }, { %s }, { %s }, %d },' % (
        '"%s",' % name, eng, kind, ', '.join(map(c, p['e'])), ', '.join(map(c, p['env'])), p['fenv'], 0 if lead else p['mono'],
        ', '.join(map(c, fx)), ', '.join(map(c, arp)), ', '.join(xs), round(g * 1000)))
for k, name in enumerate(KITS):
    out.append('    { %-14s ENG_DRUM, K_KIT, { %d, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0 }, 0, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, '
               '{ -1, -1, -1, -1, -1, -1, -1, -1 }, 1000 },' % ('"%s",' % name, k))
# SLICE's sounds (not in SLOOP 2.8.5's release: ours, after everything else, so no sound's number moves)
SLICES = [('BREAK 16', [0, 2, 0, 0, 0, 0, 127, 127], [0, 127, 127, 30], [0, 0, 0, 12]),
          ('CHOP 8', [0, 1, 0, 0, 1, 0, 90, 110], [0, 127, 127, 12], [10, 0, 20, 10]),
          ('REVERSE', [0, 2, 0, -2, 0, 1, 127, 100], [0, 127, 127, 30], [0, 0, 30, 30]),
          ('USR SLICE', [1, 4, 0, 0, 0, 0, 127, 127], [0, 127, 127, 30], [0, 0, 0, 12])]
for name, e, env, fx in SLICES:
    out.append('    { %-14s ENG_SLICE, K_FX, { %s }, { %s }, 0, 0, { %s }, { 0, 0, 0, 0 }, { -1, -1, -1, -1, -1, -1, -1, -1 }, %d },' % (
        '"%s",' % name, ', '.join(map(c, e)), ', '.join(map(c, env)), ', '.join(map(c, fx)), round(gains.get(name, 1.0) * 1000)))
# PRISM is append-only.
PRISM = [
    ('INK BASS', 'BASS', [42,98,0,85,12,9,92,32], [1,65,84,24], [0,0,0,3]),
    ('HALO EP', 'KEYS', [32,28,21,0,52,34,89,52], [2,89,42,59], [0,22,12,34]),
    ('VELVET', 'PAD', [40,51,7,9,84,52,13,91], [59,90,100,77], [0,35,19,45]),
    ('SUN GLASS', 'PLUCK', [52,9,104,0,18,18,86,66], [0,79,9,73], [0,4,29,44]),
    ('REED LEAD', 'LEAD', [79,118,0,16,43,23,52,29], [5,64,100,35], [0,13,22,18]),
    ('DUSK PAD', 'PAD', [21,8,36,23,91,36,80,113], [43,92,82,84], [0,31,9,46]),
    ('ICE PLUCK', 'PLUCK', [12,78,59,0,39,51,124,27], [0,55,16,38], [0,8,36,27]),
    ('DEEP SUB', 'BASS', [21,25,0,119,0,0,49,19], [1,83,98,28], [0,0,0,0])]
for name, kind, e, env, fx in PRISM:
    out.append('    { "%s", ENG_PRISM, %s, { %s }, { %s }, 0, %d, { %s }, { 0, 0, 0, 0 }, { -1, -1, -1, -1, -1, -1, -1, -1 }, %d },' %
               (name, KIND[kind], ', '.join(map(c,e)), ', '.join(map(c,env)), kind == 'BASS', ', '.join(map(c,fx)), round(gains.get(name, 1.0)*1000)))
# BRASS, append-only too (the solo ones play LEGATO: one note at a time, a held one slurred into the next): INST BRIT BRTH BITE SCOP VIB PLAY SPRD; ATK DEC SUS REL; chorus delay reverb; mono; TRANS
BRASS = [
    ('TRUMPET',    [0,100,30,50,30,64,0,0], [12,80,118,50], [0,10,40], 0, 0),
    ('MUTE TPT',   [1,102,40,44,22,56,0,0], [12,80,118,48], [0,24,44], 0, 0),
    ('TROMBONE',   [2,96,32,50,40,44,0,0], [14,80,118,52], [0,6,40], 0, 0),
    ('FR HORN',    [3,92,28,36,30,10,0,0], [30,84,118,58], [0,0,56], 0, 0),
    ('TUBA',       [4,96,34,50,40,0,0,0], [14,76,114,46], [0,0,26], 0, -12),
    ('TPT SECT',   [0,104,28,62,30,30,2,60], [12,76,114,50], [0,6,42], 0, 0),
    ('BONE SECT',  [2,104,28,60,34,20,2,60], [12,76,114,50], [0,6,40], 0, 0),
    ('HORN SECT',  [3,96,26,38,30,8,2,70], [28,86,118,60], [0,0,60], 0, 0),
    ('BRASS HIT',  [0,112,30,100,40,0,2,50], [8,70,70,40], [0,10,34], 0, 0),
    ('BONE BASS',  [2,108,34,84,30,0,0,0], [10,74,100,38], [0,0,16], 1, -12)]
for name, e, env, fx, mono, trans in BRASS:
    out.append('    { "%s", ENG_BRASS, K_BRASS, { %s }, { %s }, 0, %d, { 0, %s }, { 0, 0, 0, 0 }, { %s, -1, -1, -1, -1, -1, -1 }, %d },' %
               (name, ', '.join(map(c,e)), ', '.join(map(c,env)), mono, ', '.join(map(c,fx)), 'PX_TRANS, %d' % trans if trans else 'SP_VOICE, VM_LEGATO' if name in ('TRUMPET', 'MUTE TPT', 'TROMBONE') else '-1, -1', round(gains.get(name, 1.0)*1000)))
out.append('};')
out.append('const int gb_npresets = (int)(sizeof gb_presets / sizeof gb_presets[0]);')
out.append('/* SLOOP\'s sounds, engine by engine in its order: ours (0xFF: not here) */')
out.append('const uint8_t gb_sloop_n[12] = { %s };' % ', '.join(str(len(m)) for m in smap))
out.append('const uint8_t gb_sloop_eng[12] = { %s };' % ', '.join(e if e else '0xFF' for e in ENG))
out.append('const uint8_t gb_sloop_map[12][32] = {')
for m in smap:
    out.append('    { %s },' % ', '.join(str(v) for v in m) if m else '    { 0xFF },')
out.append('};')
# (3.17) the arpeggios and the extra values, each kind once: 12 bytes a sound fewer in the flash window
arps, xs = ['0, 0, 0, 0'], ['-1, -1, -1, -1, -1, -1, -1, -1']
def shared(m):
    a, x = m.group(1).strip(), m.group(2).strip()
    if a not in arps: arps.append(a)
    if x not in xs: xs.append(x)
    return '%d, %d, %s },' % (arps.index(a), xs.index(x), m.group(3))
out = [re.sub(r'\{([^{}]*)\}, \{([^{}]*)\}, (\d+) \},$', shared, l) if l.startswith('    { "') else l for l in out]
out.append('const uint8_t gb_preset_arp[][4] = { %s };' % ', '.join('{ %s }' % a for a in arps))
out.append('const int8_t gb_preset_x[][8] = {')
out += ['    { %s },' % x for x in xs] + ['};']
open(sys.argv[1], 'w', encoding='utf-8').write('\n'.join(out) + '\n')
print(len(rows), 'sounds +', len(KITS), 'kits', file=sys.stderr)
