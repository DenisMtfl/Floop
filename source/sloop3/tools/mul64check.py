#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# (3.17.12) The CPU fault of fm1-base/bsp/docs/CPU.md: a 32x32->64-bit multiply (rN_rM = rA * rB) with a load in
# flight beside it now and then leaves a register a bit off, and the FM-1 stops somewhere else. As fm1-base's
# tools/build.py mul64_near_loads: a load up to two instructions before it, or up to four after it before the product is
# used. A multiply in a noinline helper of its own is clear of it. Exit 1 when a function not in ALLOW has one.
#   tools/mul64check.py build/fw/ram.elf LLVM_BIN
import re, subprocess, sys
ALLOW = set(sys.argv[3].split(",")) if len(sys.argv) > 3 else set()
dis = subprocess.run([f"{sys.argv[2]}/llvm-objdump", "-d", "--no-show-raw-insn", sys.argv[1]], capture_output=True, text=True).stdout
F, cur = {}, None
for l in dis.splitlines():
    m = re.match(r"^([0-9a-f]+) <([^>]+)>:", l)
    if m: cur = m[2]; F[cur] = []; continue
    if cur and ":" in l: F[cur].append(l.split(":", 1)[1].strip())
LOAD = re.compile(r"= (?:[hbd]\w*)?\[|= \[sp\+\+\]")
total, bad = 0, {}
for f, b in F.items():
    for i, ins in enumerate(b):
        m = re.match(r"(r\d+)_(r\d+) [+-]?= r\d+ \* r\d+", ins)
        if not m: continue
        total += 1
        hit = any(LOAD.search(x) and "call" not in x for x in b[max(0, i - 2):i])
        for x in b[i + 1:i + 5]:
            if hit or re.search(r"\b(%s|%s)\b" % m.groups(), x): break
            hit = bool(LOAD.search(x))
        if hit: bad[f] = bad.get(f, 0) + 1
print(f"mul64check: {total} 64-bit multiplies, {sum(bad.values())} beside a load:", ", ".join(f"{k} {v}" for k, v in bad.items()) or "none")
sys.exit(any(f not in ALLOW for f in bad))
