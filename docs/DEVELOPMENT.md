# Development guide

[Project overview](../README.md) · [Architecture](ARCHITECTURE.md)

## Fast feedback without hardware

From the repository root:

```sh
python3 scripts/check_firmware.py
bash scripts/test.sh
```

Requirements: Python 3, Node.js, a C compiler and a C++ compiler. Use `CC` and `CXX` to select alternative compilers. The runner works in a temporary directory and does not flash either device. It checks the seven firmware hashes, the first-install image layout, 483 SysEx payload lengths, USB MIDI packet equivalence, the FSMP CRC and limits, browser WAV/drumkit conversion, supported SBC configurations, reconnect retry timing, cancellation and timer wraparound. Since R3, it also compiles and executes the vendored USB SIE model in five configurations (host, host with audio, host with device names, device-only and loader). The model verifies descriptor parsing, MIDI RX/TX, enumeration, hub and hot-plug behavior, faults and role restoration. These are tests of the shared driver, not of the SLOOP-specific adapter or physical USB controller.

The historical logs in `tests/` describe earlier, more extensive FM-1 builds/simulator tests; the fast runner does not claim to rerun the full FM-1 suite.

## Firmware builds

Install the toolchain and follow the exact instructions in [Installation and operation](INSTALLATION.md#reproducible-builds).

- FM-1: SLOOP 3.4.4-beta plus the checked-in fm1-base and board support, using pi32v2-llvm 23.1.5-2.
- ESP32: Arduino-ESP32 3.1.3, ESP32-S3, FlashSize=16M, OPI PSRAM, DIO, USB OTG; use the supplied partition layout.

When changing firmware, rebuild affected artifacts, review the compiler/size logs, and update the checksum manifest from the repository root:

```sh
python3 - <<'PY'
import hashlib
from pathlib import Path
paths = sorted(p for p in Path("firmware").rglob("*") if p.is_file())
Path("SHA256SUMS.txt").write_text("".join(
    f"{hashlib.sha256(p.read_bytes()).hexdigest()}  {p.as_posix()}\n"
    for p in paths
), encoding="utf-8")
PY
python3 scripts/check_firmware.py
```

If an artifact is intentionally added or renamed, update the verification script's allowlist and the README table as part of the same change. Never just regenerate hashes to hide unexpected binary differences.

## Review criteria

- Protocol revisions must be compatible on both sides, or explicitly rejected by the handshake.
- Preserve original project and sample data; failures need visible status and recovery instructions.
- Report RAM, flash and latency tradeoffs. Test firmware on real hardware before changing its validation status.
- Keep upstream licensing and source provenance intact.
