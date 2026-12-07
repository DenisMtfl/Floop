# SLOOP Studio Link

> **Experimental R4.1 (master, 3.4.10):** USB-MIDI host + Bluetooth audio coexistence with hardened MIDI disconnect handling and enhanced regression checks. The checked-in firmware downloads below are still R3. R4.1 candidates are built separately by [GitHub Actions](https://github.com/DenisMtfl/SLOOP-Studio-Link/actions/workflows/r4-fm1-build.yml); read [the R4 test and recovery guide](docs/USB_BT_COEXISTENCE.md) before flashing. Physical validation is pending.

**An experimental two-device music workflow for the M-VAVE FM-1 and ESP32-S3 N16R8.**

Bring your own samples to the FM-1 from a phone or tablet, keep a larger library on a compact companion board, and explore Bluetooth headphone output on the FM-1 — without a computer during everyday use.

![Status: experimental](https://img.shields.io/badge/status-experimental-orange)
![Hardware validation: pending](https://img.shields.io/badge/hardware_validation-pending-yellow)
![Target: ESP32-S3 N16R8](https://img.shields.io/badge/target-ESP32--S3_N16R8-blue)

> [!WARNING]
> This independent project is **not endorsed by M-VAVE or SLOOP**. The firmware builds and host-side tests have passed, but physical USB, Bluetooth and headphone compatibility are not yet validated. Back up your devices and projects before flashing. Do not treat this as production-ready firmware.

## What it does

| Feature | Implementation | Status |
|---|---|---|
| SLOOP 3 groovebox | FM-1 firmware based on SLOOP 3.4.4-beta, updated to Studio Link 3.4.10 | Compiled |
| Sample library | ESP32-S3 LittleFS; approximately 13.875 MiB reserved | Compiled |
| Mobile control | English web UI over the ESP32's local Wi-Fi access point | Software tested |
| Sample import | WAV to FSMP/IMA-ADPCM, including drumkits | Software tested |
| Sample transfer | Acknowledged USB-MIDI SysEx chunks to four FM-1 user slots | Protocol tested |
| Bluetooth headphones | FM-1 A2DP source; two session-remembered headsets | Compiled; hardware pending |
| Direct USB-MIDI controller | FM-1 USB host for a class-compliant keyboard or controller | Software model tested; hardware pending |
| Direct sample streaming / real-time synchronization | Not implemented | Future research |

## Architecture

```mermaid
flowchart TD
    P["Phone or tablet · web UI"] -->|"Local Wi-Fi"| E["ESP32-S3 N16R8 · USB host"]
    E --- L["LittleFS sample library"]
    E -->|"USB-MIDI SysEx"| F["M-VAVE FM-1 · modified SLOOP"]
    F -->|"Experimental Bluetooth audio"| H["Headphones"]
    F --> W["Wired audio out"]
```

The ESP32-S3 is a sample-library companion, **not** a transparent RAM expansion or an audio coprocessor. Samples are loaded into FM-1 internal flash before playback. Each of the four user slots has an 80 KiB limit.

## Get started

1. Read the [installation guide](docs/INSTALLATION.md), especially the backup and wiring warnings.
2. Clone or download this private repository and verify the firmware files: `python3 scripts/check_firmware.py`.
3. Flash the ESP32-S3 **N16R8** using its COM/UART USB port, and install the modified FM-1 firmware using the supplied browser installer.
4. Connect the native USB/OTG port to the FM-1, join the ESP32's Wi-Fi network and open `http://192.168.4.1`.
5. Follow the [hardware validation plan](docs/HARDWARE_TEST_PLAN.md) before using important samples or projects.

### Firmware downloads

| Artifact | Purpose |
|---|---|
| [FM-1 browser installer](firmware/fm1/SLOOP-3.4.4-BT-USB-installer.html) | Modified SLOOP 3 R3 installation via m-bootloader |
| [FM-1 application area](firmware/fm1/SLOOP-3.4.4-BT-USB.area) | Developer artifact, not a universal flash image |
| [SLOOP web editor](firmware/fm1/SLOOP-editor.html) | Standard wired editor |
| [ESP32-S3 full first-install image](firmware/esp32/ESP32-S3-N16R8-first-install.bin) | 16 MiB image, offset `0x0`; overwrites existing flash |
| [ESP32-S3 application update](firmware/esp32/app.bin) | Offset `0x10000`, only with the matching partition layout |
| [Bootloader](firmware/esp32/bootloader.bin) / [Partitions](firmware/esp32/partitions.bin) | Individual components |
| [SHA-256 manifest](SHA256SUMS.txt) | Integrity check for all seven artifacts |

**Do not flash the complete ESP32 image onto a board containing a library you want to retain.** Use the instructions for the exact N16R8 hardware and partition layout.

## Developer quick start

```sh
git clone https://github.com/DenisMtfl/SLOOP-Studio-Link.git
cd SLOOP-Studio-Link
python3 scripts/check_firmware.py
bash scripts/test.sh
```

The host tests require Python 3, Node.js and C/C++ compilers; they do not require either device or write to flash. See the [development guide](docs/DEVELOPMENT.md) for the two firmware builds and the [architecture notes](docs/ARCHITECTURE.md) for the interfaces.

## Repository map

| Location | Contents |
|---|---|
| [source/sloop3](source/sloop3) | Modified SLOOP 3 firmware and original project material |
| [source/fm1-base](source/fm1-base) | Platform layer, Bluetooth stack and board support |
| [source/ESP32_FM1](source/ESP32_FM1) | Arduino companion sketch, USB protocol, web UI and partitions |
| [firmware](firmware) | Compiled firmware images and installers |
| [tests](tests) | Host test programs and original build/test logs |
| [scripts](scripts) | Firmware verification and repeatable host tests |
| [docs](docs) | Installation, architecture, development, validation and roadmap |

## Project status

- [Native USB-MIDI host](docs/USB_HOST.md) for a directly connected controller

- [Bluetooth audio R2.1](docs/BLUETOOTH.md) — connection, reliability changes and headset validation

- [Hardware test plan](docs/HARDWARE_TEST_PLAN.md) — first physical-device validation
- [Roadmap](docs/ROADMAP.md) — priorities, research and acceptance criteria
- [Changelog](CHANGELOG.md) — shipped changes versus planned features
- [Contributing](CONTRIBUTING.md) — safe development and issue reporting
- [Security](SECURITY.md) — private reporting and Wi-Fi considerations

## Licensing and attribution

The companion bridge is GPL-3.0-only. Vendored upstream source, assets and board support retain their existing licenses and notices; this repository does not replace them. See [SLOOP 3 license](source/sloop3/LICENSE), [fm1-base licensing](source/fm1-base/LICENSING.md), [fm1-base notices](source/fm1-base/NOTICE) and the [ESP32 companion license](source/ESP32_FM1/LICENSE). This is an independent experimental adaptation.
