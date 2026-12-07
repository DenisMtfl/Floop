# FM-1 USB-MIDI host

R3 adds a USB host mode for a class-compliant, full-speed USB MIDI 1.0 keyboard or controller. The FM-1 accepts notes, MIDI channel messages and clock, start, continue and stop through its existing MIDI settings. MIDI output follows the configured routing when a compatible output endpoint is available.

## Connect a controller

1. Stop playback, finish any save or transfer, and turn **BT AUDIO** off. Unplug the Mac, phone, or ESP32 companion from the FM-1.
2. Open **GLO → USB HOST** and turn **Knob 4 right**. The FM-1 shows **PLUG IN MIDI**.
3. Attach one controller using an externally powered USB hub with an appropriate host adapter. The FM-1 does not provide power to the controller. Wait for **MIDI CONNECTED**.
4. Set the input channel on **GLO → MIDI** to match the controller. Select external sync there if the controller provides clock.
5. Turn **Knob 4 left** to restore USB device mode, then reconnect your computer or ESP32. Power cycling also restores device mode.

## Port roles

| Mode | USB connection |
|---|---|
| Device (default) | Editor, installer, USB audio and MIDI to a computer, or Studio Link via the ESP32 host |
| Host | Direct USB MIDI 1.0, one device directly or behind a powered hub |

Host mode filters SysEx and the FM-1's update protocol stays exclusive to device mode. USB storage, USB audio peripherals and Bluetooth audio in host mode require separate support or hardware validation. R3 has passed the USB host driver's SIE model tests. A keyboard connected to a physical FM-1 still needs validation.

## Validate on an FM-1

- Boot with a computer attached and verify USB-MIDI, the editor and USB audio.
- Disconnect the computer, enter host mode and verify notes, MIDI clock and transport with a powered controller.
- Unplug while holding a note and check that the note releases. Reconnect and verify that MIDI resumes.
- Turn host mode off and confirm the computer detects the original device interfaces. Repeat across a reboot.

The host implementation comes from [fm1-base and felucca-bsp](../source/fm1-base/bsp/NOTICE), including the contributions from Melodee and Recursive Field Instruments. The firmware remains an independent experimental build.
