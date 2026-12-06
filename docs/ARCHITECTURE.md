# Architecture and protocol

[Project overview](../README.md) · [Development guide](DEVELOPMENT.md)

## Boundaries

The FM-1 owns the sequencer, voices, mixer, effects and its internal user samples. The ESP32-S3 owns the Wi-Fi access point, HTTP interface, external library and USB host. The FM-1 USB port is a device endpoint. The ESP32 COM/UART port is for programming and serial logs; the native OTG port is for the FM-1.

The normal flow is one-way sample loading, not continuous audio streaming or shared memory. Bluetooth audio is generated on the FM-1; the ESP32-S3 does not send A2DP audio.

## Sample transfer lifecycle

```mermaid
sequenceDiagram
    participant UI as Mobile browser
    participant ESP as ESP32 companion
    participant FM as FM-1
    UI->>ESP: Import FSMP or converted WAV
    ESP-->>UI: Saved to local library
    UI->>ESP: Select slot; confirm replacement
    ESP->>FM: Check companion protocol and playback
    FM-->>ESP: Compatibility and status
    ESP->>FM: Begin slot write
    loop Acknowledged chunks
        ESP->>FM: Sample bytes with offset
        FM-->>ESP: Acknowledgement
    end
    ESP->>FM: End finalization
    FM-->>ESP: Result
    ESP-->>UI: Transfer state
```

The bridge checks compatibility, playback and busy state before an intentional replacement. A failed transfer can leave the target slot empty; the source file stays on the ESP32. Never assume the previous target slot can be recovered without a backup.

## Interfaces

| HTTP endpoint | Method | Role |
|---|---|---|
| `/` | GET | Local mobile web UI |
| `/status` | GET | Connection and transfer status |
| `/library` | GET | List saved samples |
| `/upload` | POST | Store an imported sample |
| `/load` | POST | Request a user slot load |
| `/download` | GET | Retrieve an existing sample |

These endpoints are intended for a trusted local network. They are not an Internet-facing service.

Wire details live in [protocol.h](../source/ESP32_FM1/protocol.h) and [edproto.h](../source/sloop3/app/edproto.h). Frames use the SLOOP editor's 8-to-7-bit packing over USB MIDI; sample chunks are up to 384 bytes. Companion status is command 21, sample transfer is command 13. FSMP validation includes bounds, version, zone count and CRC32.

## ESP32-S3 flash map

From the shipped [partitions.csv](../source/ESP32_FM1/partitions.csv):

| Region | Offset | Size |
|---|---:|---:|
| NVS | 0x9000 | 0x6000 |
| Factory application | 0x10000 | 0x200000 |
| Sample filesystem | 0x210000 | 0xDE0000 |
| Core dump | 0xFF0000 | 0x10000 |

The complete image is 16 MiB. The N16R8 has 8 MB PSRAM, but the FM-1 still has its own memory and storage limits. NVS contains the locally generated AP credentials.
