# Changelog

## v3.17.4-BT-USB-R4.1-exp

- Spool through the song: on SONG 2/3 (SAVE, or SEQ until SONG) PRESETS moves bar by bar, a fast turn further. Playing, the song goes there at the next bar line, inside a line too, its patterns as far on as they would be; stopped, PLAY starts there. PRESETS no longer chooses a sound on that page.
- In a song the header shows the song's own bar and time instead of the time since PLAY. SONG 2/3 shows them top right.
- Fixed: a track with a slower DIV could change its pattern one bar late.
- The brass synthesis (without the recordings) keeps its levels in whole dB, and one trombone spectrum less: room for the above.

## v3.17.3-BT-USB-R4.1-exp

- The header shows the time since PLAY (minutes:seconds) under the bar and beat, on HOME and the other pages with that header. A loop starts its bars again; the time runs on.

## v3.17.2-BT-USB-R4.1-exp

- BRASS plays real recordings: trumpet, muted trumpet, trombone, French horn and tuba (CC0, VSCO-2 CE; 21 notes, loudest layer) in two user slots of 80 KB, `assets/brass-1.fsmp` and `brass-2.fsmp`. The same knobs and sounds as before. A slurred note crosses from one recording to the next, each player of a section reads a recording of his own, and vibrato moves pitch, level and brightness together.
- On the FM-1 the recordings are loaded once: editor, Samples, REAL BRASS (USR3 and USR4). Without them BRASS plays its own synthesis. The browser player has them built in.
- About half the load of the synthesis on a PC; a three-player section now costs as much as an ANALOG chord.
- BRASS starts each note from silence, as SAMPLE does. Attacks of the brass sounds are short now: the recording brings its own. The synthesis reads two loudness layers instead of three for trombone, horn and tuba.
- Still fits the FM-1: about 0.4 KB of RAM and 0.5 KB of flash free. Not tried on a physical FM-1.

## v3.17.1-BT-USB-R4.1-exp

- It fits the FM-1 again: 3.17.0 was about 12 KB of RAM too large and could not be built for it. Start-up functions, the radio's tables and the sound list moved to the flash window or shrank; no sound and no feature was cut. Built with pi32v2-llvm 23.1.5-2, the stack, flash-window and simulated installation checks pass. Free: about 1.5 KB each of RAM and flash.
- BRASS is livelier: in the recordings every harmonic of a held note moves by 1 to 4 dB on its own, in 3.17.0 almost none did. Each note now also has its own colour and scoop, players of a section start further apart, and slurred notes bend over and dip as valves and slides do. TRUMPET, MUTE TPT and TROMBONE play LEGATO.
- Starter loop: a trumpet solo of 16 bars (track 3, patterns 2 and 3) in the middle of a 40 bar song. The kick is tuned to A; it was on G sharp.
- Not tried on a physical FM-1: load with all tracks and three-player sections, and Bluetooth start-up with its tables in flash.

## v3.17.0-BT-USB-R4.1-exp

- New engine BRASS: trumpet, muted trumpet, trombone, French horn and tuba. Up to 40 harmonics per player follow levels measured on 55 real notes (CC0 recordings, VSCO-2 CE), from soft to loud: the harder it is blown, the brighter it gets. Late vibrato, breath, tongue, and one to three players. The sample bank is unchanged; the tables take about 2 KB.
- Ten new sounds, after all others so no stored sound moves: TRUMPET, MUTE TPT, TROMBONE, FR HORN, TUBA, TPT SECT, BONE SECT, HORN SECT, BRASS HIT, BONE BASS (PRESETS, category STAB).
- Starter loop: the vibes make way for a brass section that answers the chords, and a solo trumpet in the break (track 3, patterns 1 and 2). The conga is tuned to E; it rang outside the key.
- Not yet built or measured on an FM-1: BRASS with three players is the heaviest case.

## 3.16.2-BT-USB-R4.1 — experimental (2026-12-21)

- In tune together: ANALOG's and PHASE's detuned oscillators now lie around the note (they were half of DTN sharp). Single BASS, HORNS, VIBES and STRGS recordings corrected by up to 20 cents. The sample bank is unchanged.
- SAMPLE, the recorded kits and SLICE read their recordings with a six-point curve or a slightly lifted line instead of a plain one.
- New reverb: slowly swaying lines, more taps, a low cut, stereo side kept, quieter tail. Same line memory.
- Preset gains levelled again.
- Includes the unpublished 3.15 speaker bass and limiter changes.
- Starter loop: house at 122 BPM (saw bass and chords through moving filters, driven kits, vibes, ducking), played as a song of 32 bars with a break. Still A minor, F, C, G; empty new projects are unchanged.
- Player: plays and records at full level (about 11 dB louder than before).
- Player: Compare / A-B, WAV recording, projects kept in the browser, one-file offline page.
- Not yet built for or tried on an FM-1.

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
