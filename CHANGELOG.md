# Changelog

## 3.4.4-BT-USB-R3 — experimental (2026-12-07)

- Add native FM-1 USB-MIDI host mode for class-compliant USB MIDI 1.0 devices via the fm1-base host driver.
- Switch the USB port on the GLO page and restore device mode at power-on.
- Accept MIDI channel messages and clock/transport. Release held MIDI notes when the USB session ends.
- USB host and Bluetooth audio are mutually exclusive in this release pending a physical coexistence test.

## 3.4.4-BT-USB-R2.1 — experimental (2026-12-06)

- Limit the FM-1's session-only remembered headphone list to the two most recently selected devices.
- Preserve pairing keys for those two devices; selecting a third evicts the oldest entry.
- Scan results and the ESP32 firmware are unchanged.

## 3.4.4-BT-USB-R2 — experimental (2026-12-06)

- Correctly service Bluetooth detach after OFF, defer scans until the link is released.
- Reset codec and media packet state on every new connection; only negotiate supported SBC source formats.
- Remembered-session selection and bounded, idle-only reconnection to a lost headset; manual OFF cancels retries.
- Conservative initial headset volume and encoder-inclusive audio deadline accounting.
- Added codec selection and reconnect host tests. See [Bluetooth audio R2](docs/BLUETOOTH.md) for physical acceptance criteria.
- No ESP32 firmware changes. Physical headphone compatibility and latency remain unverified.

## Repository improvements

- Restructured English documentation, architecture and hardware acceptance checklist.
- Repeatable host tests and SHA-256 / image layout verification.
- GitHub validation workflow and structured issue templates.
- No firmware behavior or image changes.

## v1 — experimental baseline (2026-12-05)

- Modified SLOOP 3.4.4-beta FM-1 firmware and experimental Bluetooth audio output.
- ESP32-S3 N16R8 companion with local Wi-Fi sample library, web UI and USB-MIDI sample loading.
- English companion UI and installation instructions.
- Seven compiled artifacts plus matching source and checksum manifest.
- Software build and simulation evidence; physical hardware validation remains pending.
