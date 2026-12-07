# R4 / R4.1 — experimental native USB-MIDI + Bluetooth audio

**Not hardware-qualified.** R3 on `main` remains the fallback. R4 builds are separate GitHub Actions artifacts; the checked-in firmware files still contain R3.

## What changed

- A class-compliant USB-MIDI controller and one A2DP headset can now be enabled together on the FM-1, without the ESP32.
- The USB bus is polled by TIMER5 at 2 kHz; Bluetooth interrupts retain their existing priority. USB enumeration and recovery run in the main loop.
- During blocking USB control transfers and USB role changes, the firmware yields to the audio renderer and polls the existing Bluetooth session at most once per millisecond. New Bluetooth scans and retry connections are not initiated inside USB waits.
- USB bus reset/enumeration is deferred during Bluetooth inquiry, paging, negotiation and detach; established streams are allowed. The existing audio load guard, volume cap and wired fallback are retained.
- No changes to USB power, sample storage layout, bootloader or ESP32 firmware.

## R4.1 follow-up

USB fault cleanup is independent of the Bluetooth setup state. Held USB notes and sustain are released immediately, stale RX/TX queues are discarded during recovery, and other input ports keep their notes. Voice ownership uses 32 independent channel slots (16 per input). The USB parser, bank selection and pending USB transport are reset on disconnect. Audio/BT servicing is rate-limited while waiting for the USB control endpoint; watchdog writes occur no more than once per 100 ms during those waits.

Use **GLO → USB HOST → LATE** to observe the number of audio halves that missed their deadline since boot (saturated at 99,999). The **GLO → SYSTEM → CPU** value remains visible in host mode. Compare both values before and after a stress test; the counters are diagnostic, not end-to-end A2DP latency measurements.

R4.1 candidates require the full SLOOP unit regression suite, bridge and USB SIE model tests, and the firmware PC twin's sanitized USB-loss scenario. The twin verifies independent USB/TRS sustain, USB disconnect, reconnection, note-off after a track change and shared arpeggiator notes. It cannot simulate physical radio/USB timing.

## First-use procedure

1. Back up the FM-1 firmware and projects. Read [installation](INSTALLATION.md). Use only the current R4.1 candidate whose source commit and SHA-256 are recorded in the Actions artifact.
2. Start at low headphone volume. Boot with USB device mode and verify wired audio.
3. Disconnect the computer. Enable GLO → USB HOST, attach a class-compliant controller through a suitable externally powered hub/host adapter, and verify that MIDI works.
4. Stop playback and open GLO → BT AUDIO. Scan, select and connect a headset. Wait for STREAMING, then play from the controller.
5. In a separate run, connect a headset first, then enable USB host after the stream is established. During Bluetooth setup, USB role changes may report WAIT FOR BT SETUP.
6. To restore normal USB device mode, stop playback, disconnect the controller, then turn USB HOST off; if pairing is in progress wait until it finishes or cancel it.

Never connect two USB hosts to the same port or backfeed power. The ESP32 companion and a directly attached USB-MIDI controller remain mutually exclusive because they require different USB roles.

## Physical acceptance criteria

| Scenario | Target |
| --- | --- |
| Both activation orders | MIDI and stereo audio functional; no crash |
| Key press and clock stress | No stuck notes or missed/duplicated transport messages |
| USB hot unplug/replug while streaming | Note release and re-enumeration; record any audio interruption |
| Bluetooth loss while USB remains active | Wired fallback and reconnect; MIDI remains usable |
| 30-minute complex sequence | Record load, peak load, late audio halves, dropouts and resets |
| Disable USB host while BT streams | USB device mode and editor restored; headset session remains valid |
| AirPods Pro and second SBC headset | Record pairing, latency and reliability separately |
| Power cycle | USB device mode restored; no altered project or sample data |

A2DP receiver latency is independent of whether USB host mode is enabled. Do not claim real-time performance or compatibility until measured on the actual FM-1; do not increase buffers blindly. Record headset and controller models, power/hub arrangement, firmware SHA and the measured outcomes. Any crash, loud audio, or instability calls for stopping the test and returning to the known recovery procedure.

## Build

The branch's **Build experimental FM-1 R4** workflow downloads the pinned Linux x64 target compiler and checks its SHA-256 before use. The build includes link/flash size, RAM/XIP, stack and installer simulation checks. If the build fails, no candidate is uploaded. Use the latest successful run for this branch. Host tests still verify R3's checked-in binary hashes independently.
