# Floop

[![Play Floop in your browser](https://img.shields.io/badge/▶%20Play%20Floop-Live%20in%20your%20browser-ff8040?style=for-the-badge&labelColor=252521)](https://denismtfl.github.io/Floop/)

**[Launch the live player](https://denismtfl.github.io/Floop/)** · [Download firmware](https://github.com/DenisMtfl/Floop/releases)

Choose a release and press **Play demo**, or play the keys with your mouse, touchscreen or computer keyboard. The 16 lower keys are the white keys, the 11 upper keys are the black keys. Drag a knob vertically to turn it. Press **Space** to start or stop playback.

Choose **Orange** or **Graphite** with the two color swatches. Use **Zoom LCD** to enlarge the live display for reading and tapping steps. Press it again or use **Escape** to return to the FM-1 layout. Both changes keep your session running.

The player runs the published RemoteFM1 WebAssembly modules locally in your browser. Changes last until you restart or change versions. Physical USB, Wi-Fi and Bluetooth require an FM-1. Hardware-only releases are listed under Downloads.

Floop is an independent fork of [SLOOP 3](https://github.com/isod89/sloop3-fm1) for the M-VAVE FM-1. The original firmware code, synthesis engines, sequencer, and upstream assets come from the SLOOP project and its contributors. Floop adds firmware modifications by DenisMtfl, including USB-MIDI host support, Bluetooth audio integration, the RemoteFM1 build, and a redesigned display. The original GPL-3.0 licensing and attribution are preserved.

> **Floop 3.17 is experimental.** [Releases](https://github.com/DenisMtfl/Floop/releases) contain the paired hardware and RemoteFM1 builds. The firmware in the repository's archive is older. Back up your device and read the [recovery guide](docs/USB_BT_COEXISTENCE.md) before installation.

### [Play Floop 3.17.15](https://denismtfl.github.io/Floop/#v3.17.15-USB-R4.1-exp)

New since 3.17.4 (the [changelog](CHANGELOG.md) has the details):

- **REC:** the settings are on the four knobs as soon as REC is pressed: add to the notes or **replace** them, length, a **count-in**, quantise. Replacing waits for your first note.
- **STEPS** zooms out to the whole pattern, 16 steps a row. **EDIT** in NOTES deletes a note and goes to the next.
- **MIDI OUT** sends the keys, the sequencer or one chosen track. **HOME** shows which tracks sound, HOME + black keys 1-6 switch them.
- **Saving:** SAVE and a pattern key asks before unsaved changes are lost, and the project is saved now and then while it plays.
- **Two small games:** tap **HOME** on the track page for BUBBLES, once more for JUMP, once more for the tracks. OCT- and OCT+ aim or walk, any key shoots or jumps. The music plays on.
- **Bluetooth headphones are left out.** The FM-1 stopped while playing over Bluetooth and the cause was not found. Bluetooth notes further down describe 3.14 and earlier. Wi-Fi, USB and MIDI stay. The visualiser is gone too.

### [Play Floop 3.14.0](https://denismtfl.github.io/Floop/#v3.14.0-BT-USB-R4.1-exp)

Hold **HOME**, turn **SELECT** to **AUDIO** and check **OUTPUT**. The first knob shows the active output and lets you override it temporarily. The downloadable editor offers the same three modes on Floop 3.13 and newer.

| AUTO display | What you hear |
| --- | --- |
| AUTO SPEAKER | The internal speaker uses bass enhancement. A new filter keeps midrange notes out of the bass effect. |
| AUTO JACK | Wired headphones or line out get the full mix. |
| AUTO BT | Bluetooth carries the mix. The local output stays silent through brief stream interruptions. |
| AUTO FLAT | The app and browser start with the full-range mix. |

When the Bluetooth stream stops, Floop waits two audio buffers (about 12 ms), then fades in the local output over about 35 ms. This also applies when playback over Bluetooth is paused. The local output follows the current jack state, including changes made during streaming.

[Previous release 3.13.0](https://denismtfl.github.io/Floop/#v3.13.0-BT-USB-R4.1-exp) introduced automatic jack sensing.

**HOME > AUDIO > OUTPUT** starts in **AUTO** on every boot, including when loading older projects.

- With the FM-1 headphone jack empty, the built-in speaker gets bass harmonics, low-cut filtering and a soft peak ceiling.
- With headphones or a line cable plugged in, the analog output switches to full range. The jack switch (PB5) must settle for about 100 ms before a short crossfade.
- USB recordings and Bluetooth audio always bypass speaker processing. RemoteFM1 and the browser default to full range.

If your hardware revision reports the wrong jack state, select **SPKR** or **FLAT** for this session. Return to **AUTO** to follow the jack again. Detection has been tested with simulated switch inputs and still needs verification on physical hardware.

### [Play Floop 3.12.1](https://denismtfl.github.io/Floop/#v3.12.1-BT-USB-R4.1-exp)

Compare the same pattern on ACOUSTIC, DEEP, TIGHT, BRIGHT and DUST. The five sample kits now have per-pad level corrections of up to 4 dB. User samples keep their own levels. When all voices are busy, quiet percussion tails can give way before the last held note on a synth track. The mix limiter recovers more slowly after sustained overload.

### [Play PRISM in 3.11.0](https://denismtfl.github.io/Floop/#v3.11.0-BT-USB-R4.1-exp)

On a PRISM patch, play the same note with two different MIDI velocities. Softer notes have fewer bright overtones. Hold a chord and turn **GLASS** or **DET** to hear the tuning ease into place. **FADE** still responds while notes are held.

The [3.11.0 build](https://github.com/DenisMtfl/Floop/actions/runs/50369459380) sizes the USB MIDI editor response buffer from its maximum 620-byte payload. The packed frame takes 715 bytes, freeing 685 bytes of buffer space. The program leaves 13,324 bytes of flash before the sample bank.

The browser checks for new releases when you return to its tab and every two minutes while visible. Your current session continues until you choose another release or restart.

Press **Play demo** to hear **INK BASS** and **HALO EP** in the starter loop. In 3.10.1 the bass follows Am, F, C and G across four bars. The keys hold a suspended fourth over G and resolve to B before the loop repeats. Existing projects keep their preset IDs. On a synth track, turn **PRESETS** to browse the new sounds by category.

| Category | PRISM presets |
| --- | --- |
| Bass | INK BASS, DEEP SUB |
| Keys | HALO EP |
| Pad | VELVET, DUSK PAD |
| Lead | REED LEAD |
| Pluck | SUN GLASS, ICE PLUCK |

PRISM generates seven sine partials per voice. Turn **GLASS** down for harmonic overtones or up for metallic bell tones. Try a high **HIT** with a short **FADE** for a bright attack that settles into a mellow sustain.

| EDIT page | K1 | K2 | K3 | K4 |
| --- | --- | --- | --- | --- |
| TONE | AIR brightness | ODD harmonic balance | GLASS partial stretch | SUB octave below |
| BLOOM | TWIN second oscillator | DET detuning | HIT attack brightness | FADE brightness decay |

The [3.10.0 build](https://github.com/DenisMtfl/Floop/actions/runs/50305085210) leaves 13,568 bytes before the factory sample bank. The host checks measured 164 synth sounds within ±1.3 dB of median loudness and found no text overflow across 1,041 simulated views. Hardware performance is still unverified.

**[Play 3.9.0](https://denismtfl.github.io/Floop/#v3.9.0-BT-USB-R4.1-exp)** · [Build and tests](https://github.com/DenisMtfl/Floop/actions/runs/50300626225)

USB FULL now converts the pre-master mix directly to interleaved 24-bit audio, removing a 512-byte temporary buffer. The speaker low-cut path applies DAC attenuation in the filter pass. The build compares lossless compression settings for the RAM image while keeping the existing decoder, sample bank and project layout. For 3.9.0 the original compression settings won. The program occupies 316,600 of 331,488 bytes before the factory bank, 60 bytes more than 3.8.4. The estimated main stack peak is 5,392 of 7,168 bytes. Physical latency and CPU usage remain unmeasured.

The FM-1 can run its own sample hotspot, read a FAT32 stick, use Wi-Fi signal changes as a musical control and pair Bluetooth headphones. The ESP32-S3 is optional for a larger library and multi-pad kit conversion. The new hardware paths still need a physical test.

![Status: experimental](https://img.shields.io/badge/status-experimental-orange)
![Hardware validation: pending](https://img.shields.io/badge/hardware_validation-pending-yellow)
![Target: ESP32-S3 N16R8](https://img.shields.io/badge/target-ESP32--S3_N16R8-blue)

> [!WARNING]
> This independent project is **not endorsed by M-VAVE or SLOOP**. The firmware builds and host-side tests have passed, but physical USB, Bluetooth and headphone compatibility are not yet validated. Back up your devices and projects before flashing. Do not treat this as production-ready firmware.

## Sound quality in 3.6.2

Both builds use the exact factory samples from Floop 3.5.0. All nine sets and 50 zones are included. The [sample rate comparison](docs/DIRECT.md#factory-samples) shows which sounds changed since 3.6.0. User samples and synth engines are unchanged.

Floop 3.6.2 speeds up the startup decoder and reduces the stack used by the mixer and reverb. The decoder runs once at power-up. A physical cold boot test is still needed. See [measurements and limitations](docs/DIRECT.md#startup-and-audio-tests).

## Step sequencer

From **HOME**, tap **SEQ** once. In the [browser player](https://denismtfl.github.io/Floop/), choose **Step sequencer**. Available from v3.7.0. In 3.8.4 a short SEQ tap advances once on release. Hold for 350 ms to preview the layer or use SEQ with a step immediately.

1. Choose a track with **SEL + ALGORITHM** (v3.8.4+) or the browser buttons **S1–S4** and **D1–D2**. Try track **6** (D2) for an empty drum kit pattern in the demo.
2. Pick a drum or pitch with **K1**. Tap white keys **1, 5, 9, 13** for a steady beat. In the browser, tap the numbered pads or the display.
3. Press **PLAY**. Tap any step again to remove it. Select a snare with **K1** and add it on **5** and **13**.

Each drum sound has its own row. Switching off a synth step removes its whole chord. To undo, press **Undo** in the browser or hold **EDIT** and tap **OCT-**. **K2** sets velocity for new hits, **K3** swing and **K4** tempo. **OCT- / OCT+** move through longer patterns in groups of 16.

**HOME** returns to the keyboard. Tap **SEQ** a second time for the piano roll or detailed drum grid. Hold **SEQ** with a step for fine edits. When recording is armed or running, the keys play notes.

### Piano roll zoom and playback

From **3.8.3**, press **PLAY** in NOTES to follow the white playhead at any zoom level. **PLAY 23/64** means step 23 of a 64-step pattern. The browser also shows this position beside the zoom controls. **EDIT** under the roll still identifies the step being edited. Press **STOP** to return to that selection.

On synth tracks **1–4**, press **SEQ twice** from HOME to see **NOTES**. Turn **SELECT** clockwise to zoom in to a single step and counterclockwise to see the whole pattern (up to 128 steps). **PRESETS** still zooms in the opposite direction. **K1** moves through each chord tone and then to the next step. **K2** and **K3** edit pitch and length, **K4** moves the note a step earlier or later (from 3.17.5; before, it set the force, now under **OCT+** held → FORCE). The white frame follows the selected note. Dimmer bars continuing from the left show notes held from earlier steps.

In the [browser player](https://denismtfl.github.io/Floop/#v3.9.0-BT-USB-R4.1-exp), choose **Step sequencer → S2 → Notes**. Pinch or scroll on the piano roll, or use **− / +** alongside the visible step count. The arrows beside the position move like K1. The keyboard writes notes while the piano roll is open.

### Step grid zoom (3.8.1)

Turn **SELECT** clockwise on the step grid to show **16, 8, 4, 2 or 1** steps. The view follows the last step you edited. Use **OCT− / OCT+** to browse without changing notes. Turn SELECT back to see the full bank. All 16 lower keys still map to the same bank. The single-step view shows the selected drum or first synth note and its velocity. Empty steps show the next input values.

In the browser use **− / +** next to the step count and the arrows beside them. Tap any enlarged cell to switch that step. **Zoom LCD** enlarges the entire display independently.

### Pattern tools (3.8)

Tap **EDIT** on the step grid or choose **Tools** in the browser. The four rows on the display correspond to lower keys 1–16. Tap EDIT again to return.

| Keys | Actions |
|---|---|
| 1–4 | Select synth S1–S4 |
| 5–8 | Select drum D1 or D2, mute, solo |
| 9–12 | Shift left, shift right, reverse (Flip), back |
| 13–16 | Half length, double length, undo, redo |

Pattern operations affect the whole current track pattern, including other drum lanes. Half hides the second part. Doubling restores existing material there or copies the first half into empty space. Undo and redo follow the project's pattern history across tracks. Mute and solo are separate switches.

The pattern tools take inspiration from [Felucca by Hügelton](https://github.com/hugelton/Felucca/wiki/Features). They use Floop's existing SLOOP-based sequencer, six-track layout and project format.

## Quick controls

Hold **HOME** and press a white key, counting from the left. You can also hold HOME until the menu appears, release it and then choose a key.

| White key | Page | First action |
|---|---|---|
| 7–12 | Tracks 1–6 | Play the selected instrument |
| 14 | USB stick | Stop playback, disconnect the computer, turn K1 right |
| 15 | BUBBLES | OCT- and OCT+ aim, any key shoots |
| 16 | Wi-Fi | Turn K1 right for the hotspot or K4 right for Ghost |

**[Phone upload, USB samples and Ghost controls](docs/DIRECT.md)** covers the exact formats and the remaining hardware checks. K1–K4 are the four numbered knobs. Use HOME to return to the tracks.

## Six tracks on FM-1 and RemoteFM1

From **3.8.4**, turn **ALGORITHM** for BPM, **SELECT** on HOME for the track and **PRESETS** for the sound. Hold **SEL** and turn **ALGORITHM** to change tracks while editing. Earlier releases use ALGORITHM alone for tracks. Tracks 1–4 are synths. Tracks 5 (orange) and 6 (cyan) are separate drum kits. Each has 16 pads, eight patterns, its own level, pan, sends, mute and solo. All tracks share the existing 32 voices. To fit the sixth track, REWIND stores its history in 8-bit companded form at the same sample rate and duration. This can add noise during the reverse effect.

Hold **GLO** and tap white keys 1–6 to mute or 7–12 to solo. Key 13 holds a fill, 14 queues a fill bar and 16 sets tap tempo. Select the kit before opening its drum settings.

In MIDI Tracks mode, inputs 1–6 follow the display order. Channels 10 and 11 also address kits A and B. MIDI output uses channels 1–4 for synths and 10–11 for drums. **OUT** (SYSTEM or MIDI page) chooses what is sent: **KEYS**, **ALL** (keys, sequencer, arpeggiator) or, from 3.17.6, one track: **TRACK 1–6**.

Back up projects before upgrading. Floop 3.5 and 3.6 read five-track projects and add an empty second kit. Saving writes project format 18, which older firmware cannot open. Use the matching editor in the FM-1 release ZIP for six-track songs.

## What it does

| Feature | Implementation | Status |
|---|---|---|
| Floop groovebox | FM-1 firmware based on SLOOP 3.4.4-beta, updated to Floop 3.7.0 | Compiled |
| FM-1 hotspot | One phone, WPA2, local browser upload to a free USR slot | Experimental |
| USB stick | Direct FAT32 root import, read-only on the stick | Experimental |
| Ghost | Wi-Fi signal strength controls synth notes or the master filter | Experimental |
| Sample library | ESP32-S3 LittleFS; approximately 13.875 MiB reserved | Compiled |
| Mobile control | English web UI over the ESP32's local Wi-Fi access point | Software tested |
| Sample import | WAV to FSMP/IMA-ADPCM, including drumkits | Software tested |
| Sample transfer | Acknowledged USB-MIDI SysEx chunks to four FM-1 user slots | Protocol tested |
| Bluetooth headphones | Up to 3.17.12 only | Left out from 3.17.13: playback stopped the FM-1 |
| Direct USB-MIDI controller | FM-1 USB host for a class-compliant keyboard or controller | Software model tested; hardware pending |
| Direct sample streaming / real-time synchronization | Not implemented | Future research |

## ESP32-S3 companion hardware

The reference companion board for Floop is the **Hailege ESP32-S3-DevKit C N16R8 Dual USB-C Core Board** (ESP32-S3-WROOM-1-N16R8, 16 MB flash, 8 MB PSRAM, Wi-Fi and Bluetooth LE). Manufacturer part number: `H-1-1769`; Amazon ASIN: `B0CJY4HNGL`.

- [Hailege board on Amazon Germany](https://www.amazon.de/dp/B0CJY4HNGL)
- Use the USB-to-UART/COM connector for programming and the native USB/OTG connector for the FM-1 connection.
- The companion is optional. Floop also runs directly on the FM-1.

### Floop printable enclosure

<img src="hardware/esp32-s3/Floop-ESP32-S3-Case-preview.png" width="560" alt="Floop ESP32-S3 enclosure assembled and arranged for printing">

The compact, two-piece enclosure was modelled in SolidCraft. It has rounded corners, a shared opening for both USB-C connectors, internal PCB support rails, a removable friction-fit lid, five ventilation slots and an engraved FLOOP wordmark.

| File | Purpose |
|---|---|
| [Floop ESP32-S3 case — 3MF](hardware/esp32-s3/Floop-ESP32-S3-Case.3mf) | Two separate bodies placed flat for printing in Bambu Studio |
| [SolidCraft design](hardware/esp32-s3/Floop-ESP32-S3-Case.sc) | Editable parametric CAD model |
| [STEP model](hardware/esp32-s3/Floop-ESP32-S3-Case.step) | CAD interchange |

- Assembled dimensions: **67.6 × 32.0 × 10.2 mm**; wall thickness: 1.6 mm.
- Designed for the bare board with no soldered pin headers; nominal PCB dimensions are 63.8 × 28.2 mm, based on a [comparable dual USB-C board drawing](https://manuals.plus/m/b624dd4746b78b452cb4a900d0f75cbf447b7a062dfd12fd4478d9d694248b94).
- The exact Hailege PCB dimensions and connector projection have not been physically measured. Measure your board before printing; adjust `pcbL` and `pcbW` in SolidCraft if needed.
- Suggested first print: PETG, 0.20 mm layers, 3 wall loops, both parts flat, supports off. Check both USB-C cables and the lid fit before installing the electronics.

## Architecture

```mermaid
flowchart TD
    P["Phone or tablet · web UI"] -->|"Local Wi-Fi"| E["ESP32-S3 N16R8 · USB host"]
    P -->|"Direct Wi-Fi upload"| F
    D["FAT32 stick"] -->|"USB host mode"| F
    E --- L["LittleFS sample library"]
    E -->|"USB-MIDI SysEx"| F["M-VAVE FM-1 · Floop"]
    F -->|"Experimental Bluetooth audio"| H["Headphones"]
    F --> W["Wired audio out"]
```

The ESP32-S3 is an optional sample-library companion. Samples are loaded into FM-1 internal flash before playback. Each of the four user slots has an 80 KiB limit.

## Get started

1. Read the [installation guide](docs/INSTALLATION.md), especially the backup and wiring warnings.
2. Download the [paired release](https://github.com/DenisMtfl/Floop/releases/tag/v3.7.0-BT-USB-R4.1-exp) and verify your download against its `SHA256SUMS.txt`.
3. Install the latest Floop FM-1 candidate using its browser installer. To use the optional sample-library bridge, flash the ESP32-S3 **N16R8** using its COM/UART USB port.
4. For the optional bridge, connect the ESP32's native USB/OTG port to the FM-1 in USB device mode, join the ESP32's Wi-Fi network and open `http://192.168.4.1`.
5. Follow the [hardware validation plan](docs/HARDWARE_TEST_PLAN.md) before using important samples or projects.

### Current firmware releases

Each version is published once, as a paired [GitHub Release](https://github.com/DenisMtfl/Floop/releases), after both firmware builds pass their tests from the same commit.

| Target | Download |
|---|---|
| FM-1 hardware | Browser installer HTML or the FM1 ZIP (installer, application area, test logs and display previews) |
| RemoteFM1 (iPhone/iPad) | Direct .rfm1 file or the RemoteFM1 ZIP |

Open [Releases](https://github.com/DenisMtfl/Floop/releases) and select the newest version. Use **Add firmware file...** for the RemoteFM1 module. The [RemoteFM1 guide](docs/REMOTE_FM1.md) explains installation and host limitations.

The [release workflow](https://github.com/DenisMtfl/Floop/actions/workflows/release.yml) validates both packages and their checksums. Build-only workflows can also be run manually. Increase the firmware VERSION in `source/sloop3/fw/main.c` for the next release. Published versions are retained, and build artifacts remain available in Actions.

The FM-1 can use its USB port in either device mode (editor or ESP32 bridge) or host mode (direct USB-MIDI controller or FAT32 stick). Bluetooth headphone output is designed to coexist with USB-MIDI host mode. Physical validation of the experimental firmware is pending.

### Archived firmware downloads

The checked-in files below are the previously verified R3/FM-1 and ESP32 release images.

| Artifact | Purpose |
|---|---|
| [FM-1 browser installer](firmware/fm1/SLOOP-3.4.4-BT-USB-installer.html) | Modified SLOOP 3 R3 installation via m-bootloader |
| [FM-1 application area](firmware/fm1/SLOOP-3.4.4-BT-USB.area) | Developer artifact, not a universal flash image |
| [SLOOP web editor](firmware/fm1/SLOOP-editor.html) | Archived five-track editor |
| [ESP32-S3 full first-install image](firmware/esp32/ESP32-S3-N16R8-first-install.bin) | 16 MiB image, offset `0x0`; overwrites existing flash |
| [ESP32-S3 application update](firmware/esp32/app.bin) | Offset `0x10000`, only with the matching partition layout |
| [Bootloader](firmware/esp32/bootloader.bin) / [Partitions](firmware/esp32/partitions.bin) | Individual components |
| [SHA-256 manifest](SHA256SUMS.txt) | Integrity check for all seven artifacts |

**Do not flash the complete ESP32 image onto a board containing a library you want to retain.** Use the instructions for the exact N16R8 hardware and partition layout.

## Developer quick start

```sh
git clone https://github.com/DenisMtfl/Floop.git
cd Floop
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

