# Roadmap

This is a research project. The milestones below are proposals, not release promises.

| Priority | Milestone | Acceptance criteria |
|---|---|---|
| P0 | Physical N16R8 and FM-1 bring-up | Complete hardware gates 0–3; preserve unrelated projects and samples |
| P0 | Native USB-MIDI host qualification | Complete hardware gate 5 on R3, including controller hot-plug, stuck-note recovery, and restoration of the device role |
| P0 | Bluetooth output qualification | Record pairing, stutter, reconnect and latency for each tested headset |
| Research | USB host and Bluetooth coexistence | Measure resource, scheduling and power constraints before lifting the R3 mutual exclusion |
| P1 | More reliable transfer recovery | Visible error states, repeatable timeout/cancellation tests, no unintended slot writes |
| P1 | Library improvements | Search/filter, useful metadata, deliberate backups and validated imports |
| P2 | Project backup and restore | Versioned and verified export/import with failure-safe behavior |
| P2 | Synchronization experiments | Measured clock jitter and compatibility; no change to existing USB editor behavior |
| Research | Direct streaming and offloaded DSP | Measure USB bandwidth, timing, buffers and FM-1 memory limits before committing to a design |

## Non-goals for v1

- Instant expansion of internal FM-1 RAM using ESP32 PSRAM.
- Guaranteed wireless headphone compatibility or latency.
- A live multitrack streaming engine.
- Automatic destructive slot replacement or flash updates.
