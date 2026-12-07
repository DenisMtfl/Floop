# Changelog

## 3.4.4-BT-USB-R4.1 — experimental (2026-12-07)

- Report USB endpoint faults immediately, even while Bluetooth pairing defers bus recovery. Discard stale RX and TX packets before returning to a new session.
- Track notes, sustain, bank select and remote buttons separately for USB and TRS. USB unplug does not release other inputs. Note-off uses the original incoming note even after selecting a different track or drum map; duplicate arpeggiator pitches are reference-counted.
- Throttle expensive P33 watchdog writes during USB waits to 100 ms; audio service checks are limited to each 250 µs tick, with existing Bluetooth polling limited to 1 ms. A stalled tick no longer keeps feeding the watchdog.
- Reinitialize USB device EP0 state on role restoration; publish MIDI ring entries with memory barriers.
- Show the late-audio-half counter on GLO → USB HOST and CPU load in host mode.
- Add a SLOOP-specific USB session model, sanitized firmware twin disconnect scenario, and full SLOOP regression build gate. Node installer/editor test failures now propagate to the build.
- No ESP32 firmware, sample bank, bootloader or flash layout changes. Hardware qualification remains pending.

## 3.4.4-BT-USB-R4 — experimental (2026-12-07)

- Permit simultaneous USB-MIDI host and Bluetooth A2DP audio with cooperative service during USB enumeration.
- Defer USB enumeration during radio setup; use stable streaming or idle radio for role changes.
- Build separate experimental candidates in GitHub Actions; keep R3 as fallback on main.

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
