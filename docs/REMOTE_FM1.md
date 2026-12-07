# RemoteFM1 (iPhone and iPad)

The experimental R4.1 branch builds both the FM-1 hardware firmware and a separate RemoteFM1 module. The RemoteFM1 module has its own ID, `sloop_studio_link`, version `3.4.10-BT-USB-R4.1-exp` and display name **SLOOP Studio Link**.

1. Download the ZIP from the [RemoteFM1 workflow](https://github.com/DenisMtfl/SLOOP-Studio-Link/actions/workflows/rfm1.yml).
2. Extract `sloop_studio_link-3.4.10-BT-USB-R4.1-exp.rfm1` in the iOS Files app.
3. In RemoteFM1, open the firmware picker, select **Add firmware file...** and choose the extracted file.

The module runs the same synthesis engines, reduced factory sample bank, sequencer and firmware UI in WebAssembly. MIDI and audio are handled by the host app. Physical USB host enumeration, the FM-1 Bluetooth radio and the ESP32 bridge require hardware testing. The host build uses 16 MiB of WebAssembly memory and a 1 MiB simulated flash image.

The current UI uses compact Inter Medium glyphs (15, 20 and 28 px source sizes) and a new animated Studio Link wordmark with two cyan and violet signal paths. The startup animation can be skipped with a panel input.

Version 3.4.7 also fits long control values to the available screen regions, wraps longer Bluetooth and USB status values, and includes all supported glyphs in every font size. The screen renderer is audited on the PC for glyph clipping and text overlap.

Version 3.4.10 uses a single column of control cards instead of duplicate parameter readouts, with page titles at the top, knob identifiers, read-only connection status and full-width values. Bluetooth and USB show connection status first. Long names wrap onto two lines, and the USB host switch shows which way to turn K4. The graph pages keep their graphs and compact controls.

## Build and validation

The workflow checks the sample bank Git hash, uses FM1VST commit `11292d59de0137cfadcbe129638bfd57bf216de5` with Emscripten 6.0.13 and applies `scripts/prepare-rfm1.py`. The standard RFM1 checker and wasm3 interpreter must pass, followed by playback of the built-in demo. The artifact also contains a generated screen capture, audio recording, SHA-256 checksum and source commit.

The [first verified R4.1 host build](https://github.com/DenisMtfl/SLOOP-Studio-Link/actions/runs/47792427180) produced an 888,440-byte module. Format checks, keyboard audio and demo playback passed. iOS device validation remains pending.

Graph pages also use two columns of wide controls with explicit knob IDs, a full-width graph title and a wider sound-name footer. Hardware candidate archives include PNG previews rendered by the UI tests.
