# Installation and operation

[Back to the project overview](../README.md) · [Hardware test plan](HARDWARE_TEST_PLAN.md)

**Experimental, independently modified firmware. Not endorsed by M-VAVE or SLOOP.**
Both target firmwares have been compiled and tested in software. Physical FM-1, ESP32-S3 and Bluetooth headphone tests are still pending. Always make complete backups before installing.

For a standalone FM-1, go straight to [section 3](#3-install-the-fm-1-firmware). The ESP32-S3 is optional for the larger sample library.

Run all shell commands from the repository root unless a different working directory is explicitly stated. Use `python3 scripts/check_firmware.py` for the archived files below. For current releases, check the downloaded installer against the `SHA256SUMS.txt` attached to the same release.

## Archived repository files

| Path | Purpose |
|---|---|
| `firmware/fm1/SLOOP-3.4.4-BT-USB-installer.html` | FM-1 browser installer using m-bootloader |
| `firmware/fm1/SLOOP-3.4.4-BT-USB.area` | Application area for developers; do not write it with an arbitrary flasher |
| `firmware/fm1/SLOOP-editor.html` | Standard SLOOP web editor over USB |
| `firmware/esp32/ESP32-S3-N16R8-first-install.bin` | Complete 16 MB image for a **new N16R8 board**, offset 0x0 |
| `firmware/esp32/app.bin` | Application update for the same partition layout, offset 0x10000 |
| `firmware/esp32/bootloader.bin` and `partitions.bin` | Separate bootloader and partition images |
| `source/` | Source code, build scripts and original license files |
| `tests/` | Build logs, simulator results, protocol and WAV conversion tests |
| `SHA256SUMS.txt` | Firmware checksums |

**Warning:** The complete ESP32 image overwrites the entire 16 MB flash, including existing settings and sample libraries. Use it only for an intentional first installation. The image targets N16R8 (16 MB quad flash, 8 MB octal PSRAM), not N8R2, C3 or N32R16V.

## 1. Wiring the optional Hailege board

- Connect the **COM port** (USB-UART) to a suitable 5 V supply, or to a computer for initial programming.
- The native **USB port** (OTG) acts as the host and connects to the FM-1 through a data-capable OTG cable or host adapter.
- Host VBUS requires a suitable 5 V power source. Some clone board revisions have a solder jumper marked USB-OTG. **Check the actual board schematic before bridging it.** Never backfeed another host or power supply. If in doubt, use a suitable powered USB hub or host adapter.
- The FM-1 does not power the ESP32 in this design. Both devices need adequate power; charge the FM-1 battery first.

## 2. Optional ESP32 sample library

For Floop 3.6 on the FM-1 alone, skip the ESP32 installation and use the [direct sample and radio guide](DIRECT.md) after installing the hardware release.

1. Connect the ESP32 to a computer using COM USB; leave the FM-1 disconnected from OTG.
2. Install Arduino IDE with Espressif Arduino-ESP32 3.1.3, or install esptool in a Python environment. Flash via **COM**, not the OTG port.
3. For a new N16R8 board, write the merged first-install image at offset 0x0, for example using esptool v5:

   ```sh
   python3 -m pip install esptool
   python3 -m esptool --chip esp32s3 --port /dev/cu.YOUR_USB_PORT write-flash --flash-size 16MB 0x0 firmware/esp32/ESP32-S3-N16R8-first-install.bin
   ```

   Substitute the actual COM port. Do not change eFuses. If the bootloader does not respond, hold BOOT, briefly press RST, release BOOT and try again.
4. Open the COM serial monitor at 115200 baud and restart the ESP32. Record the unique network name `SLOOP-FM1-XXXX` and randomly generated password stored in NVS.
5. For subsequent updates with the same partition layout, flash only `app.bin` at 0x10000 to retain the library. Do not erase flash during an update.

## 3. Install the FM-1 firmware

- First back up the original firmware and all data with [M-Flasher](https://github.com/jvitkauskas/m-flasher). Save the full 1 MB dump and export projects separately using the normal editor.
- SLOOP 3 uses [m-bootloader](https://github.com/jvitkauskas/m-bootloader). Understand recovery before modifying the device. Do not blindly flash further firmware if it fails to start.
- Download `Floop-3.6.1-BT-USB-R4.1-exp-installer.html` from the [3.6.1 release](https://github.com/DenisMtfl/Floop/releases/tag/v3.6.1-BT-USB-R4.1-exp). The checked-in installer above is for older firmware.
- Connect the FM-1 directly to the computer over USB. Open the HTML installer in Chrome or Edge. Follow the MIDI MODE, backup and installation steps. Keep power and the USB connection stable.
- This is experimental firmware. If you need a reliably hardware-tested device, do not flash it yet.

## 4. Use without a computer

For the FM-1 alone, use the [direct upload, stick, Ghost and headphones instructions](DIRECT.md).

### With the optional ESP32-S3

1. Power both devices and connect the ESP32 native USB/OTG port to the FM-1.
2. Join the `SLOOP-FM1-XXXX` Wi-Fi network on an iPhone, iPad or Android device. No Internet connection is required.
3. Open **http://192.168.4.1** in the browser. **FM-1 connected** indicates a successful protocol handshake.
4. Import PCM 16-bit mono/stereo WAV or FSMP files. Instrument mode accepts one WAV; drumkit mode accepts up to 16 WAVs in pad order. The browser converts WAV to IMA-ADPCM. Choose 22.05, 16 or 11.025 kHz as needed. Oversize samples are rejected, not silently truncated. Names may contain letters, digits, hyphens and underscores.
5. Select target slot USR1–4 and choose **Load to FM-1**. Explicitly confirm the overwrite; the old slot will be replaced. Stop playback on the FM-1. The source sample remains on the ESP32. Once the transfer is confirmed, select the corresponding user slot under SAMPLE/SLICE or YOUR KITS on the FM-1.
6. For Bluetooth on 3.6, use **HOME + white key 15**. On R3, press GLO and use SELECT to reach BT AUDIO. Put headphones into pairing mode and stop playback. Turn KNOB 1 right to scan, KNOB 2 to select a device, KNOB 3 right to connect or left to disconnect. R2.1 remembers the two most recently selected headphones during the current powered session; link keys are not persisted to flash. After a lost stream reconnect attempts wait until playback and storage work are idle; OFF cancels retries. See [Bluetooth audio R2.1](BLUETOOTH.md). Bluetooth audio introduces audible latency; use wired headphones for live performance. The ESP32-S3 does not provide A2DP audio.

## Native USB-MIDI host

A class-compliant USB MIDI 1.0 keyboard or controller can connect directly to the FM-1 in R3, without the ESP32. This is an alternate USB role: the FM-1 cannot connect to the ESP32 or a computer as a USB device at the same time. On R3, turn Bluetooth audio off before entering host mode. Floop 3.6 includes experimental [USB and Bluetooth coexistence](USB_BT_COEXISTENCE.md). See [USB host setup](USB_HOST.md) for port roles, power and the hardware validation steps.

## Features and limitations

- Retains SLOOP's five tracks, thirteen engines, presets, sequencer, 27 punch-ins and USB audio/MIDI on the FM-1.
- Reduced effects memory: stereo delay up to about 0.37 seconds; shorter reverb times. The factory sample bank was reduced from 191,190 to 142,348 bytes (nine sets, fifty zones; BREAK unchanged, some other samples limited to 12 kHz). Four presets were rebalanced.
- External sample library: approximately 13.875 MiB reserved for LittleFS, with somewhat less usable capacity. The 8 MB PSRAM supports upload and validation buffers, not transparent FM-1 RAM expansion.
- Four user slots, each up to 80 KiB. V1 transfers samples into internal FM-1 flash; no direct audio streaming, offloaded effects, precise real-time synchronization protocol or ESP32 project backup yet.
- Bridge status reports firmware compatibility, playback, busy state and Bluetooth state. Transfers use acknowledged chunks. An interrupted transfer releases the shared FM-1 buffer after 15 seconds. The already erased target slot may be empty; other slots and projects remain untouched.
- Local WPA2-protected web interface with no Internet or cloud dependency.

## Reproducible builds

### FM-1

Based on SLOOP v3.4.4-beta at commit `c49c4b94cb1934c33ade4a68c4936be85817d72d`, fm1-base `0a31f39f6cf4d263e34debda6ebf03375c799ffb` and felucca-bsp `7a9d4da25e966b7635b6282f6da87025a4568e7e`.

Toolchain: [pi32v2-llvm 23.1.5-2](https://github.com/jvitkauskas/pi32v2-llvm/releases/tag/pi32v2-23.1.5-2).
Python with NumPy, a C compiler and Node.js are required. From `source/sloop3`:

```sh
FM1_BASE=../fm1-base EDITOR_E2E=0 INSTALLER_E2E=0 sh fw/build.sh /path/to/toolchain/bin
```

The HTML in `firmware/fm1` is the packaged modified installer. Original HTML files in the source tree are upstream source artifacts, not installers for this modification.

### ESP32-S3

Arduino-ESP32 3.1.3, 16 MB flash, DIO, OPI PSRAM, USB OTG, CDC on boot disabled. The included partitions.csv is automatically used by the sketch build.

```sh
arduino-cli compile --fqbn 'esp32:esp32:esp32s3:FlashSize=16M,PSRAM=opi,USBMode=default,CDCOnBoot=default,PartitionScheme=no_ota,FlashMode=dio' source/ESP32_FM1
```

## Software tests (not hardware validation)

- FM-1: compilation, link/memory limits, RAM/XIP analysis, stack checks, 20,000 malformed pack image tests, installer protocol simulation and editor bank test passed.
- FM-1 twin: 16 checks passed, including sample transfer, CRC/data validation, sample and slice output, project round trip, handshake, cancellation, inactivity timeout and preservation of the other sample.
- SLOOP: sound 228/228, sequencer 122/122, store 88/88, harmony 27/27, arp 15/15, MIDI 194/194, UI 63/63. Four adjusted preset levels were verified separately.
- ESP32: compiled using Arduino-ESP32 3.1.3 (around 1 MB application); bootloader and application image checksums validated.
- Connection: 483 SysEx payload lengths compared with the original SLOOP encoder and decoder; USB MIDI packets matched byte-for-byte; FSMP validation and WAV/drumkit conversion passed.
- Physical USB host behavior, Bluetooth timing and AirPods compatibility are **not yet verified**. Start hardware testing with backups, stable power and low audio volume.

## Licensing and credits

The new companion bridge source is GPL-3.0-only. The vendored sources retain their original licenses and notices. See each source directory for licensing information. Arduino-ESP32 and third-party licenses are available in [Arduino-ESP32 3.1.3](https://github.com/espressif/arduino-esp32/tree/3.1.3).
