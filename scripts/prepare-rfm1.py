#!/usr/bin/env python3
"""Adapt the pinned FM1VST SLOOP 3 host adapter to Studio Link."""
import pathlib
import re
import sys

root = pathlib.Path(sys.argv[1])
source = pathlib.Path(sys.argv[2]).resolve()
glue = root / "core-glue" / "sloop3"
core = glue / "core_sloop3.c"
desc = glue / "core_sloop3_desc.c"
cmake = glue / "core_sloop3.cmake"

def replace_once(path, old, new):
    content = path.read_text()
    if content.count(old) != 1:
        raise RuntimeError(f"{path}: expected exactly one match for {old!r}")
    path.write_text(content.replace(old, new))

# Keep the exact reduced bank and placement used in the physical R4.1 build.
main = (source / "fw/main.c").read_text()
version = re.search(r'^#define VERSION "([^"]+)"', main, re.MULTILINE).group(1)
bank_offset = int(re.search(r'FLASH_WIN \+ (0x[0-9a-fA-F]+)u\)\)', main).group(1), 16)
assert bank_offset == 0x51000
replace_once(core, '#embed "../../cores/sloop3-fm1/assets/samples.bin"',
             '#embed "../../cores/sloop3-fm1/assets/samples-bt.bin"')
replace_once(core, '#define FM1CORE_S3_BANK_AT 0x48800u',
             f'#define FM1CORE_S3_BANK_AT 0x{bank_offset + 0x4000:x}u')
# The host provides MIDI packets. USB host role changes and the radio are
# disabled in the firmware's HOST HAL; no physical detach event is generated.
replace_once(core, 'int usb_host_live(void) { return 1; }',
             'int usb_host_live(void) { return 1; }\nint s3_usb_host_lost(void) { return 0; }')
# irq_ticks() is a 4 kHz timer on this firmware.
replace_once(core, 'fm1core_s3_ns / 500000u', 'fm1core_s3_ns / 250000u')

# Keep a distinct ID so importing Studio Link cannot replace stock SLOOP 3.
replace_once(cmake, 'set(_s3_ver 3.4.0)', f'set(_s3_ver {version})')
replace_once(cmake, 'fm1_add_core(sloop3 ', 'fm1_add_core(sloop_studio_link ')
replace_once(cmake, 'fm1_add_rfm1(sloop3 ', 'fm1_add_rfm1(sloop_studio_link ')
replace_once(cmake, 'if(TARGET core_sloop3_obj)', 'if(TARGET core_sloop_studio_link_obj)')
replace_once(cmake, 'DEFINES HOST)', 'DEFINES HOST S3_RFM1)')
replace_once(cmake, 'OBJECT_DEPENDS ${_s3}/assets/samples.bin',
             'OBJECT_DEPENDS ${_s3}/assets/samples-bt.bin')
replace_once(cmake, '3.4.0 a public beta.', 'Studio Link R4.1 modifications by DenisMtfl.')
replace_once(cmake, 'The screen fonts: Inter Bold', 'The screen fonts: Inter Medium')
replace_once(cmake, 'AUTHORS "isod89"', 'AUTHORS "isod89" "DenisMtfl"')
replace_once(desc, '.name = "SLOOP 3"', '.name = "SLOOP Studio Link"')
replace_once(desc, 'FM1CORE_SOURCE_URL("https://github.com/isod89/sloop3-fm1")',
             'FM1CORE_SOURCE_URL("https://github.com/DenisMtfl/SLOOP-Studio-Link")')
