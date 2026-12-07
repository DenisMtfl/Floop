# Hardware validation plan

**Current status: physical tests pending.** A software pass is not a hardware pass.

## Record before starting

| Item | Actual value |
|---|---|
| FM-1 hardware / original firmware | |
| ESP32-S3 board model and revision | |
| Flash / PSRAM | |
| Firmware commit and image SHA-256 | |
| Power supplies and OTG adapter / cable | |
| Headphone model and firmware | |
| USB-MIDI controller model, firmware and hub | |
| Date / tester | |

## Gate 0 — prepare safely

- [ ] Read the [installation guide](INSTALLATION.md), including wiring and recovery warnings.
- [ ] Verify all artifacts with `python3 scripts/check_firmware.py`.
- [ ] Save the original FM-1 firmware dump and export projects; keep copies outside the device.
- [ ] Verify the actual ESP32 board is N16R8 and identify COM versus native OTG.
- [ ] Back up existing ESP32 data before any whole-flash operation.
- [ ] Check power and VBUS for the actual board; do not bridge unknown pads or backfeed power.
- [ ] Start with low audio volume, disposable test samples and a spare user slot.

Stop if any prerequisite cannot be confirmed.

## Gate 1 — companion boot

- [ ] ESP32 starts after installation; COM logs are readable at 115200 baud.
- [ ] Unique Wi-Fi AP appears and accepts its generated password.
- [ ] Mobile web UI loads without Internet access.
- [ ] UI reports approximately 16 MB flash and 8 MB PSRAM; library can store and download a short WAV-derived sample.
- [ ] Stored samples survive a normal reboot.

## Gate 2 — FM-1 baseline (wired)

- [ ] Modified FM-1 boots and can play the original engines and presets through wired audio.
- [ ] Basic sequencer controls, project loading and saving still work.
- [ ] Display and knobs remain responsive with no audible unexpected noise, crashes or resets.

## Gate 3 — USB and sample transfer

- [ ] With compatible firmware and playback stopped, the web UI reports **FM-1 connected**.
- [ ] A short test sample loads into a deliberately selected disposable slot and plays on the FM-1.
- [ ] A drumkit with distinct test sounds maps to the expected pads.
- [ ] Transfers are rejected safely during playback or with an incompatible device.
- [ ] Oversize or malformed samples are rejected without unintended writes.
- [ ] Test disconnect/reconnect on a disposable target. Verify the other slots and projects; the interrupted target may be empty.
- [ ] Repeat a transfer and record wall-clock duration, size, observed errors and any retries.

## Gate 4 — Bluetooth audio (experimental)

Use the repeatable headset tests in [Bluetooth audio R2.1](BLUETOOTH.md) before claiming stable headphone support.

- [ ] At low volume, scan and pair a test headset using the FM-1 BT AUDIO page.
- [ ] Verify stereo output, audible dropouts, reconnect/disconnect and session behavior.
- [ ] Measure latency against wired audio where practical; record device and method.
- [ ] Verify wired output remains usable after disconnecting Bluetooth.

Do not infer AirPods compatibility from a different headset.

## Gate 5 — native USB-MIDI host (R3)

Use wired headphones, a disposable project, a known class-compliant MIDI 1.0 controller and an externally powered USB hub/host adapter. Keep Bluetooth audio off during host tests; do not connect the ESP32 or another USB host at the same time.

- [ ] Verify the default USB device role before switching (editor, USB audio and MIDI).
- [ ] Disconnect the computer/ESP32, enable **GLO → USB HOST**, and verify the waiting and connected status messages.
- [ ] Verify Note On/Off, velocity, channel selection, sustain/CC, and supported clock/start/continue/stop messages.
- [ ] If the controller has an output endpoint, verify MIDI output and routing.
- [ ] Unplug during a held note; verify note release and repeat reconnect ten times.
- [ ] Test unsupported USB storage or non-MIDI devices using the same powered adapter; verify a visible rejection and no crash.
- [ ] Verify changes are refused during playback, saves, sample transfers or active Bluetooth audio.
- [ ] Disable host mode and verify the USB editor, USB audio and ESP32 sample import again.
- [ ] Power cycle while host mode is enabled and verify that USB device mode is restored.

Record controller model, firmware, hub, power arrangement, connect/reconnect time and any stuck notes or transport errors. The SIE model test is not proof of AC79 hardware behavior.

## Gate 6 — regression and sign-off

- [ ] Run a 30-minute normal-use session and record any crashes, glitches or resets.
- [ ] Export important projects again and compare the expected contents.
- [ ] Confirm the recovery route is understood before any subsequent firmware update.
- [ ] Record pass/fail/skipped for each gate, with reproducible evidence.

A failure is evidence to investigate, not a reason to repeatedly reflash. Stop if power, temperature, audio output or recovery behavior is abnormal.
