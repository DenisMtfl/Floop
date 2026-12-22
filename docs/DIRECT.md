# Floop 3.6 on the FM-1

These controls use the real FM-1. The iPhone app uses iOS for audio routing. Back up your project and user samples before installing the experimental firmware.

Hold HOME and press the indicated white key, counting from the left. The shortcut also works after the HOME menu stays open. Use the four numbered knobs K1–K4.

## Send one sample from your phone

1. Stop playback. Press **HOME + 16**, then turn **K1 right**. Wait for **FLOOP PASSWORD**.
2. On the phone, join **FLOOP** with the password on the FM-1. Stay connected when the phone reports no internet. Open **http://192.168.4.1/** in the browser.
3. On the FM-1, select a **free** USR slot with **K2**. Turn **K3 right** to arm one upload. An occupied slot is refused.
4. Choose a WAV on the phone and tap **Send sample**. Wait for **SAMPLE LOADED** on the FM-1. Select the matching USR number in SAMPLE or SLICE.
5. Turn **K1 left** to close the hotspot. A fresh password is generated on each start. The hotspot also closes when you leave the page, start playback or leave it idle for five minutes.

Only one phone can join at a time. This is a local HTTP upload over a WPA2 link. Keep the display password private. If an upload stalls, close the hotspot and start again. While the hotspot is open, the transfer uses the project workspace. Save edits before starting. The optional ESP32 library has a separate network and workflow.

## Load a stick

1. Use a FAT32 stick with 512-byte sectors. Put the WAV files in the root. Short filenames such as `KICK.WAV` are easiest to identify. Floop uses the FAT short names and searches the first 64 directory sectors.
2. Stop playback and unplug the computer or ESP32. Press **HOME + 14**, turn **K1 right** and connect the stick through a suitable USB host adapter. The reader targets a directly attached mass-storage device with 64-byte bulk endpoints. Multi-device hubs and exFAT are outside this mode.
3. Turn **K2** to browse, **K3** to choose USR 1–4 and **K4 right** to request a load. Check the target. Pause briefly, then turn **K4 right again** within four seconds to confirm.
4. Keep power and the stick connected until **SAMPLE LOADED**. Disconnect the stick and turn **K1 left** to return to device mode.

The firmware only reads the stick. Confirming a replacement erases the previous sample on the FM-1. An interrupted replacement can leave that slot empty. Other slots and projects are separate. Use a free slot for the first test.

## WAV requirements

Both inputs accept uncompressed 16-bit PCM WAV, mono or stereo, 8–96 kHz. Keep the format and data headers within the first 512 bytes. Stereo is mixed to mono and converted to IMA ADPCM. Each 80 KiB slot holds up to 162,816 frames, about 3.69 seconds at 44.1 kHz. The root note is MIDI 60. The browser accepts files up to 1 MiB. Use the optional ESP32 library for longer sounds that need downsampling or a multi-pad kit.

## Factory samples

Floop 3.6.1 and 3.6.2 use the same 142,348-byte factory bank as 3.5.0 on both targets. This restores all nine sets and 50 zones, including the original loop points and tuning from 3.5.0. These rates are for stored samples. They do not set the overall audio output rate.

| Set | Floop 3.6.0 | Floop 3.5.0, 3.6.1 and 3.6.2 |
|---|---:|---:|
| PIANO, VIBES, HORNS, STRGS, FLUTE, SCRCH, PERC | 9,600 Hz | 12,000 Hz |
| BASS | 8,820 Hz | 11,025 Hz |
| BREAK | 12,800 Hz | 16,000 Hz |

The FM-1 compresses its RAM image at build time. The startup code expands the image once, verifies it and then transfers control. Sample playback still reads the stored sound data directly. The decoder temporarily borrows less than 16 KiB of the memory that the program clears at startup. It does not reserve audio buffers or consume voices. Cold boot time and behavior after a power cycle still require physical testing.

The two build jobs check the factory asset against SHA-256 `eb36a733c29430dfa707d16e5c776c52f1e8d0209fcf10365f2962d7ffe45410`. The hardware build also verifies the embedded bank at application offset `0x51000`. The project and user sample partitions stay in place.

### Startup and audio tests

[The 3.6.2 build](https://github.com/DenisMtfl/Floop/actions/runs/49751198711) keeps the 3.6.1 LZMA format. It spends 184 extra bytes of flash to streamline decoding. The mixer saves the dry FREEZE signal in a local track buffer once the mix is complete. Reverb reuses the two line input buffers for intermediate sums.

| FM-1 build metric | 3.6.1 | 3.6.2 |
|---|---:|---:|
| Program bytes before factory bank | 312,500 | 312,684 |
| Space remaining before bank | 18,988 | 18,804 |
| Estimated peak main stack usage (7,168 bytes available) | 6,508 | 5,476 |
| Main stack headroom | 660 | 1,692 |

The bank ends 1,012 bytes before the next partition. That gap is separate from the space for program code.

On an x86-64 host with GCC `-Os`, the median decoder CPU time fell from 15.06 ms to 10.68 ms. Each decoder ran 500 times on the same 186,976-byte 3.6.1 RAM image. Every result was checked against the unpacked program. This benchmark excludes bootloader, display and peripheral startup. The physical FM-1 still needs a timed cold boot.

The release test checked 40,940 probability updates and rejected 20,000 damaged images. The 3.6.1 and 3.6.2 RemoteFM1 modules produced identical PCM in the demo and in a 30-second test with 1,696 MIDI messages. A separate comparison of the delay and reverb processed 30,000 blocks with identical output, including freeze and feedback changes.

## Ghost

Inspired by [DanZai's Ghost in the Machine](https://danzaimusic.com/firmware/ghost/). This Floop implementation uses received signal strength to control pitch or filtering.

1. Choose a synth track with ALGORITHM. Stop playback and open **HOME + 16** with the hotspot off.
2. Select a channel with **K2**. Try 1, 6 or 11. Turn **K3 left** for pitch or **K3 right** for the master filter.
3. Turn **K4 right** with your hands away. The first valid signal provides the reference. Move a hand near the unit. Pitch follows changes in semitone steps. Filter mode works with the whole mix and can be used during playback.
4. Turn **K4 left** or leave the page to stop. After signal loss the generated note is released and the filter returns to its starting value.

The room, traffic and antenna position all affect the result. The mode uses signal levels and keeps no network names. Hotspot and Ghost share one radio and run separately.

## Headphones

Up to 3.17.12 only; later releases leave Bluetooth headphones out. Stop playback and put the headphones in pairing mode. Use **HOME + 15**. Turn **K1 right** to scan, **K2** to choose, **K3 right** to connect. Wait for **STREAMING**. Turn **K3 left** to disconnect. Pair before enabling the hotspot or Ghost. The Bluetooth service continues to run, but real simultaneous operation and latency still require testing.

## Physical checks still needed

Try all three shortcuts first with a disposable project. Check phone association, address assignment, upload, readback after restart, a known FAT32 stick, signal response and headphone stability during transfers. The automated tests use simulated devices and packets.
