# Changelog

## v3.17.15-USB-R4.1-exp

- HOME on the TRACKS screen opens BUBBLES, HOME again JUMP, HOME again TRACKS.
- JUMP, a small run and jump game of Floop's own: OCT- and OCT+ walk, any key jumps (held: higher). Eight rooms, notes to collect, enemies to jump on.
- The visualiser is taken out; the logo at the start stays.

## v3.17.14-USB-R4.1-exp

- REC, REPLACE: nothing is deleted before the first note of the take. REC and PLAY pressed by mistake, or a take with nothing played, leave the pattern as it was; from the first note the old ones go, once round.
- BUBBLES, a small bubble shooter: HOME + 15. OCT- and OCT+ or a knob aim, any key shoots; three of a colour burst, in notes of the song's key. The music plays on, nothing is recorded.

## v3.17.13-USB-R4.1-exp

- STEPS zooms out as far as the whole pattern: SELECT to the left shows 32, 64 or 128 steps, 16 a row. The white keys write the underlined row, OCT- and OCT+ choose it.
- REC counts in when you want it: COUNT ON (KNOB 3 on the REC screen, or GLO > REC), then REC alone gives a bar of clicks and records from the 1. It needed PLAY after REC before, and an empty project had none. Its clicks keep the tempo now (at 120 BPM they were 11 % slow).
- REC adds to the notes there or replaces them: NOTES ADD / REPLACE (KNOB 1 on the REC screen, KNOB 3 on GLO > REC). Replacing, the old notes go as the take passes them, once round; after that a key played over a note takes its place, drums layer. One undo brings all back.
- REC's settings can be changed as soon as REC is pressed: NOTES, LENGTH, COUNT-IN and QUANT stay on the four knobs during the count-in, and while the sequencer plays the REC screen shows for 4 s (each turn keeps it open). Messages no longer cover them.
- NOTES: EDIT deletes the note and chooses the next one, or the one before when none comes after.
- Bluetooth headphones are left out: on the FM-1 the firmware stopped while playing over Bluetooth, and the cause was not found. Its page and HOME + 15 are gone. Wi-Fi, USB and MIDI stay.

## v3.17.12-BT-USB-R4.1-exp

- Bluetooth: the FM-1 stopped or restarted as soon as sound was played to headphones. The headphone encoder's 64-bit multiplies stood beside loads, which on this chip now and then leaves a register one bit off (fm1-base/bsp/docs/CPU.md). They are now in functions of their own; the encoded sound is the same, byte for byte. The slicer's multiplies likewise.
- The build checks for such multiplies (tools/mul64check.py).
- SAVE + a pattern's key tapped no longer throws away what was not saved: it asks (AGAIN: CHANGES LOST), and only the key again within 3 seconds does it. Asked when notes are not saved, and for the pattern playing also when its sound is not.
- The project is saved by itself while it plays too, about once a minute when something was changed, without a gap in the sound. After many saves without a stop it waits for the stop.
- The OSCILLOSCOPE picture (HOME tapped on HOME) is gone; the other five stay.
- Bluetooth: 50 ms of rest after the radio's calibration before both cores play on.

## v3.17.11-BT-USB-R4.1-exp

- Bluetooth: the panel's and USB's timer interrupt is held while the radio calibrates itself (about half a second at the first SCAN after power-on). The FM-1 stopped there and restarted.

## v3.17.10-BT-USB-R4.1-exp

- HOME: a track's number is bright while the track is heard, faint while it is not, grey when it is off; the chosen track has a white frame.
- HOME held + black key 1 to 6: that track on or off, several in a row; the black keys light for the tracks that are on.

## v3.17.9-BT-USB-R4.1-exp

- FX > FILTER: LOW PASS and HIGH PASS on a knob each, in Hz. Turning one ends the other.
- FX: the pages INSERT and INSERT 2 are gone. A project saved with an insert still plays it; the editor can turn it off.

## v3.17.8-BT-USB-R4.1-exp

- Bluetooth: the radio's start-up reads its tables from RAM. From 3.17 it read them from the flash, which that start-up makes unreadable for a moment: the FM-1 could hang and restart at SCAN.
- GLO: the pages TEXTURE and TEXTURE 2 are gone. A project saved with a texture still plays it.
- A computer can read why the last run ended (as HOME > SYSTEM shows it) and the radio's last access.

## v3.17.7-BT-USB-R4.1-exp

- MIDI OUT is easy to find: HOME held + white key 13 opens the MIDI page, the menu's foot says so, and the line reads MIDI OUT (was OUT). MIDI and MIDI 2 now follow SYSTEM on GLO.
- GLO no longer comes back to HEADPHONES, WI-FI, USB STICK or USB HOST: it opens the last of its other pages.
- Bluetooth: a computer can read the radio's counters and start a search with other receive settings (to find out why headphones are not found).

## v3.17.6-BT-USB-R4.1-exp

- MIDI OUT: TRACK 1 to TRACK 6 send one track alone, its keys, sequencer and arpeggiator. SEQ is now called ALL (it always sent the keys too). Changing OUT sends all notes off, so no note hangs on the other synth.

## v3.17.5-BT-USB-R4.1-exp

- NOTES: KNOB 4 moves the selected note a step earlier or later (one undo a turn). It was FORCE, which is now a row of the note's sheet (OCT+ held), where MOVE was. After COPY the sheet closes and KNOB 4 moves the copy.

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
