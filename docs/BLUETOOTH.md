# Bluetooth audio — R2.1

> Bluetooth headphones are left out from Floop 3.17.13 on: playback stopped the FM-1 and the cause was not found. This page describes earlier releases.

**Experimental hardware status: not yet validated on the physical FM-1.** This update targets reliability, not a claim of perfect headphone compatibility. The ESP32 is not required: pairing and audio streaming run on the FM-1.

## Connect

1. Save and back up your projects. Install the current FM-1 installer only after reading [the installation guide](INSTALLATION.md).
2. Turn the master volume down and stop playback. Put the headphones into Bluetooth pairing mode, disconnected from competing audio sources.
3. In Floop 3.6, hold **HOME** and press **white key 15** for HEADPHONES. On older R3 firmware, turn USB HOST off and find BT AUDIO under GLO. Turn knob 1 right to scan (approximately ten seconds).
4. Select a device with knob 2. Turn knob 3 right to connect. Wait for **STREAMING** before starting playback.
5. Turn knob 3 left to disconnect. Turn knob 3 right with a remembered session device selected to reconnect without a new scan.

The adapter remembers up to two devices during the current powered session (the two most recently selected devices; selecting a third replaces the oldest). The connection and its link key are not saved to flash, so power cycling the FM-1 can require pairing again. There is no transparent ESP32 audio offload.

## What R2 and R2.1 change

- Correct shutdown: the main loop finishes the Classic Bluetooth detach handshake even when the user switches BT off; an inquiry waits for an outstanding disconnect.
- Clean media sessions: the SBC encoder, partial PCM/packet buffers and RTP counters reset between connections. A different headset cannot inherit a previous negotiated encoder configuration.
- Strict source negotiation: only 44.1 kHz, stereo or joint stereo, 16 blocks, eight subbands and loudness allocation are accepted. Bitpool is constrained to the packet budget (46 maximum); unsupported sinks fail explicitly instead of receiving mismatched frames.
- Reconnection: after an established stream is lost, the firmware attempts up to five retries, at least four seconds apart, once playback and storage work are idle. A deliberate OFF cancels retry. A newly bonded device is re-paged with its key.
- Wired output is the fallback when the Bluetooth stream is not active. The source requests a conservative initial absolute volume of 32/127 instead of 90/127; actual sound pressure still depends on the headset.
- Scheduler accounting includes encoder work. Adaptive frequency hopping remains enabled. Queue sizes and RF calibration have not been tuned blindly.

| State | Meaning |
|---|---|
| SCANNING / WAIT SCAN | Inquiry active / waiting for previous detach and idle transport |
| FOUND | Devices listed |
| CONNECTING / LINKED / PAIRING | Classic link and audio setup in progress |
| STREAMING | A2DP setup complete; audio should be routed to the sink |
| RETRY WAIT | Lost stream or post-pairing page retry pending; stop playback |
| TIMEOUT / REFUSED / FAILED | Connection unsuccessful; check the device and retry manually |
| OFF | Bluetooth disabled |

## Important latency limitation

A2DP SBC is suited to listening and monitoring a finished sequence. The receiver buffers audio internally and can add substantial latency that the FM-1 cannot remove. Lowering the source queue does not eliminate the receiver buffer and may increase dropouts. Use a wired connection for timing-critical live playing until measured headset latency meets your requirements.

## Acceptance tests (physical hardware required)

Record the firmware version, headset model and firmware, elapsed time and observations. Run each test with AirPods Pro and another SBC headset where available.

| Test | Target before claiming reliability |
|---|---|
| Cold start / scan / pair | 10 consecutive attempts, record setup time and failures |
| Stereo playback | Verify left/right at low volume with a known stereo test |
| Sustained playback | 30 minutes with a complex project, no audible dropouts or reboot |
| Manual disconnect / reconnect | 10 cycles; no unintended reconnect after OFF |
| Loss and return | Move out of range and return; stop playback; recovery within the retry policy |
| Switch headsets | Two different sinks, correct audio format after each connection |
| USB and saved project | Basic UI, USB editor, project save/load, wired fallback intact |
| Latency | Measure key-to-ear delay against wired output; record median and worst observed |
| Power cycle | Document manual pairing and do not claim persistent keys |

Stop the test if audio becomes unexpectedly loud or the device behaves abnormally; use a known-good backup and recovery method. See [hardware test plan](HARDWARE_TEST_PLAN.md). Software tests do not establish these physical results.
