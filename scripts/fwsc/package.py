#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Build a test-only package. No device I/O, release or flashing."""
import hashlib
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
BASE = ROOT / 'source/fm1-base'
APP = ROOT / 'source/sloop3'
sys.path.insert(0, str(BASE / 'tools'))
import build as bsp
import fm1pkg_make as pkg

END = 0x78000
BOOT = BASE / 'web/m-bootloader'
IDENTITY = 'FM-1_93101'
WORK = ROOT / 'fwsc-test'


def check(ok, message):
    if not ok:
        raise ValueError(message)


def edit(path, before, after):
    source = path.read_text()
    check(source.count(before) == 1, f'{path}: unexpected upstream layout: {before}')
    path.write_text(source.replace(before, after))


def prepare():
    # Keep upstream files unchanged. Compile the exact same core for the host test.
    shutil.copytree(BASE / 'bsp', WORK / 'bsp')
    src = WORK / 'bsp/loader'
    edit(src / 'loader.c', '#define FELUCCA_ID "ota-FM-1_900"', f'#define FELUCCA_ID "ota-{IDENTITY}"')
    edit(src / 'loader.c', 'LDR_RANGE_OK(off, n, ldr_res_lo, ldr_res_hi)',
         '(FL_IN(off, n, 0x4000u, FL_APP_END) || FL_IN(off, n, 0xE4000u, 0xE5000u))')
    core = src / 'ldr_core.c'
    edit(core, 'if (!*fl_off || *fl_size < LDR_APP_HI || *fl_size > LDR_FL_MAX)',
         'if (*fl_off != 0x400u || *fl_size != LDR_APP_HI || ota_rd16(hdr + 8) != 2u || !ota_off || !ota_len)')
    edit(core, 'for (s = LDR_REC_HI; s > LDR_REC_LO; s -= 0x1000u)',
         'for (s = 0xE5000u; s > 0xE4000u; s -= 0x1000u)')
    return src


def run(*cmd):
    subprocess.run(cmd, check=True, cwd=WORK)


def compile_loader(src, tc):
    cc = [tc / 'clang', '-mcpu=ac791n', '-ffreestanding', '-c']
    run(*cc, src / 'crt0_ldr.S', '-o', 'entry.o')
    run(*cc, *bsp.CFLAGS, '-Ibsp/chip', '-Ibsp/boards/fm1', f'-DFL_APP_END={END:#x}u',
        src / 'loader.c', '-o', 'loader.o')
    run(tc / 'ld.lld', '--gc-sections', '-e', '_start', '-T', src / 'loader.ld',
        'entry.o', 'loader.o', '-o', 'loader.elf')
    run(tc / 'llvm-objcopy', '-O', 'binary', 'loader.elf', 'loader.bin')
    image = (WORK / 'loader.bin').read_bytes()
    check(0 < len(image) <= 0x14000, 'outside loader RAM')
    ota = bsp.ldr_wrap(image)
    check(len(ota) <= 0x4e00, 'exceeds staging area')
    check(b'FELUCCA-LOADER-1' in ota[72:152], 'bad loader entry')
    print(f'Loader RAM image {len(image)}, staged {len(ota)} bytes')
    return ota


def flash_image(area):
    # The package header carries the MIT-licensed FM-1 SPL. The loader
    # never writes this prefix. The device keeps its own bootloader.
    spl = (BOOT / 'fm1-uboot-2.4.boot').read_bytes()
    check(hashlib.sha256(spl).hexdigest() == '677ae52a11721b1811b2688b45f6f0cfae51882810e0a4f4b409da08ce5b49e4', 'SPL hash')
    check(pkg.crc16(spl[:14]) == int.from_bytes(spl[14:16], 'little') and
          pkg.crc16(spl[16:]) == int.from_bytes(spl[12:14], 'little'), 'SPL checksum')
    config = pkg.key_blob(pkg.KEY) + b'[FLOOP]\r\n'
    entry = pkg.entry
    head = bytearray(struct.pack('<H', pkg.crc16(pkg.FLASH_HDR)) + pkg.FLASH_HDR +
        entry(pkg.crc16(spl), 0xa0, len(spl), 0, 0, 0, 'uboot.boot') +
        entry(pkg.crc16(config), 0xa0 + len(spl), len(config), 2, 128, 0, 'isd_config.ini') +
        entry(65535, 0x4000, 0xffffffff, 129, 255, 0, 'app_dir_head') +
        entry(65535, 0xff000, 4096, 18, 1, 65535, 'key_mac'))
    for i in range(0, len(head), 32):
        pkg.enc(head, i, 32)
    head.extend(spl)
    pkg.enc(head, 0xa0, 16)
    pkg.enc(head, 0xb0, len(spl)-16)
    head.extend(config)
    check(len(head) <= 0x4000, 'boot area overflow')
    check(0x120 < len(area) <= END-0x4000, 'app overlaps stored sounds')
    for off in (0, 32):
        crc, data_crc, addr, size = struct.unpack_from('<HHII', area, off)
        check(pkg.crc16(area[off+2:off+32]) == crc and pkg.crc16(area[0x120:]) == data_crc, 'area CRC')
        check((addr, size) == ((0x120, len(area)-0x120) if off else (0x02000120, len(area))), 'area layout')
    encoded = bytearray(area)
    pkg.sfc(encoded, 0, len(encoded), 0, pkg.KEY)
    return bytes((head.ljust(0x4000, b'\xff') + encoded).ljust(END, b'\xff'))


def simulate(raw):
    test = WORK / 'tests/ldr_test.c'
    test.parent.mkdir()
    shutil.copy(BASE / 'tests/ldr_test.c', test)
    src = test.read_text().replace('0x93000', hex(END))
    test.write_text(src)
    edit(test, 'memcpy(head, nor, sizeof head);', '''
    memcpy(head, nor, sizeof head);
    memset(nor + 0x4000, 0x5a, FL_APP_END - 0x4000);
    memset(nor + FL_APP_END, 0xa5, sizeof nor - FL_APP_END);
    ''')
    edit(test, 'printf("%s\\n", bad ?', '''
    for (size_t j = FL_APP_END; j < sizeof nor; ++j)
        if ((j < 0xE4000 || j >= 0xE5000) && nor[j] != 0xa5) {
            fprintf(stderr, "protected data changed at %zx\\n", j);
            return 1;
        }
    printf("protected sectors unchanged\\n");
    printf("%s\\n", bad ?''')
    (WORK / 'candidate.fwsc').write_bytes(raw)
    run('cc', '-std=c11', '-O1', '-fsanitize=undefined', '-fno-sanitize-recover=all',
        f'-DFL_APP_END={END:#x}u', '-Ibsp/chip', test, '-o', 'simulate')
    run('./simulate', 'candidate.fwsc', 'candidate.fwsc')


def main():
    WORK.mkdir()
    src = prepare()
    ota = compile_loader(src, Path(sys.argv[1]).resolve())
    area = (APP / 'build/fw/fw.area').read_bytes()
    flash = flash_image(area)
    raw = pkg.ufw(flash, ota, IDENTITY)
    simulate(raw)
    run('node', ROOT / 'scripts/fwsc/check.cjs', 'candidate.fwsc', APP / 'build/fw/fw.area', IDENTITY)
    version = re.search(r'^#define VERSION "([^"]+)"', (APP / 'fw/main.c').read_text(), re.M)[1]
    out = WORK / 'output'
    out.mkdir()
    name = f'Floop-{version}-LAB.fwsc'
    (out / name).write_bytes(raw)
    (out / 'SHA256SUMS.txt').write_text(hashlib.sha256(raw).hexdigest() + '  ' + name + '\n')
    for source, dest in [(BOOT / 'LICENSE', 'LICENSE-m-bootloader'), (BASE / 'bsp/LICENSE', 'LICENSE-BSP'),
                         (APP / 'LICENSE', 'LICENSE'), (ROOT / 'scripts/fwsc/README.md', 'README.md')]:
        shutil.copy(source, out / dest)


if __name__ == '__main__':
    main()
