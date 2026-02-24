# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project Overview

Synapse is a distributed audio and lighting system of up to 32 battery-powered ESP32-S3 nodes. Nodes synchronize their clocks via NTP and execute audio playback triggers sent by a central Node.js server over UDP, with a target synchronization variance of <50ms across all nodes.

The system has two components:
1. **ESP32 Firmware** (`src/main.cpp`) — runs on each node (PlatformIO/Arduino framework)
2. **Node.js Server** (not yet scaffolded) — bridges UDP telemetry to a web dashboard

## Build & Upload (PlatformIO)

The project uses PlatformIO with the `seeed_xiao_esp32s3` environment.

```bash
pio run                          # compile
pio run --target upload          # compile + upload
pio run --target uploadfs        # upload LittleFS filesystem (audio files)
pio device monitor               # open serial monitor (115200 baud)
pio run --target erase           # erase flash
```

The board target is defined in `platformio.ini`:
```ini
[env:seeed_xiao_esp32s3]
platform = espressif32
board = seeed_xiao_esp32s3
framework = arduino
```

## System Architecture

### Firmware: FreeRTOS Dual-Core Task Pinning

Audio must never stutter. The firmware pins tasks to separate cores to isolate the audio pipeline from WiFi interrupts:

| Core | Task | Responsibilities |
|------|------|-----------------|
| **Core 0** | Network & Logic | WiFi, UDP listen/send, NTP sync, JSON parsing, battery monitoring |
| **Core 1** | Real-Time | MP3 decode, I2S DMA transfer, LED timing |

Core 0 signals Core 1 via `xTaskNotify` or a FreeRTOS Queue when a scheduled play event is due.

### Network Protocol: Split-Port UDP

| Channel | Protocol | Port | Direction | Payload |
|---------|----------|------|-----------|---------|
| Command | UDP Multicast | `4444` | Server → Nodes | JSON |
| Telemetry | UDP Unicast | `5555` | Nodes → Server | JSON |
| Dashboard | WebSocket | — | Server ↔ Browser | JSON |

**Command payload (server → node):**
```json
{ "cmd": "PLAY", "file": "/track01.mp3", "timestamp": 1715005000, "vol": 0.8 }
```
`cmd` values: `PLAY`, `STOP`, `LIGHTS`, `REBOOT`

**Telemetry payload (node → server):**
```json
{ "id": "node_01", "state": "IDLE", "bat": 3.85, "rssi": -62, "drift": 4 }
```
`state` values: `BOOT`, `SYNCING`, `IDLE`, `ARMED`, `PLAYING`

**Heartbeat jitter:** Every telemetry send must add `random(0, 200)` ms delay to prevent thundering-herd packet collisions when all 32 nodes report simultaneously.

### Synchronized Playback Logic

```
receive UDP PLAY command
  → parse target_timestamp (UNIX epoch, future)
  → wait_ms = target_timestamp - current_ntp_time
  → vTaskDelay(wait_ms) on Core 0
  → notify Core 1 → begin I2S decode + output
```

### Audio Pipeline (Core 1)

Audio files stored in **LittleFS** (ESP32 internal flash). Pipeline:
`LittleFS file` → `MP3 decoder (ESP8266Audio or MiniMP3)` → `I2S DMA buffer` → `MAX98357A amp`

> Note: The hardware also has an SD card (SPI). `Testplan.md` tests SD separately. `plan.md` specifies LittleFS for the production audio pipeline.

### Node.js Server

- **UDP `dgram`** listener on port 5555 → maintains in-memory `DeviceMap`
- **Staleness checker** (`setInterval` 2000ms): marks device `OFFLINE` if no heartbeat in >5000ms
- **Express + Socket.io**: serves dashboard, pushes `DeviceMap` to browsers at 2Hz
- **Command broadcaster**: on "Play" click, sets `timestamp = now + 2000ms`, broadcasts to `255.255.255.255:4444`

## Hardware Platform

**MCU:** Seeed Studio XIAO ESP32-S3 — dual-core Xtensa 240MHz, WiFi + BLE, USB-C charging

### "Split-Brain" Pinout

SPI storage bus (right side) and I2S/action bus (left side) are deliberately segregated:

| Bus | Component | XIAO Pin | GPIO |
|-----|-----------|----------|------|
| I2S | Audio BCLK | D0 | 1 |
| I2S | Audio LRC | D1 | 2 |
| I2S | Audio DIN | D2 | 3 |
| Data | NeoPixel (WS2812B) | D3 | 4 |
| ADC | Battery sense | D4 | 5 |
| Input | Rescue button | D5 | 6 |
| Output | Status LED (red) | D6 | 43 |
| SPI | SD CS | D7 | 44 |
| SPI | SD SCK | D8 | 7 |
| SPI | SD MISO | D9 | 8 |
| SPI | SD MOSI | D10 | 9 |

Key wiring notes:
- **Rescue button (D5):** `INPUT_PULLUP`, active LOW. 3s hold → AP config mode.
- **Battery voltage:** `(analogRead(5) / 4095.0) * 3.3 * 2.0` (100kΩ/100kΩ divider)
- **NeoPixel VCC:** BAT+ or 5V pin only — never 3V3. 470Ω resistor on data line.
- **MAX98357A SD_MODE:** Pull to VCC via 100kΩ to keep amp enabled.

### Firmware Pin Defines

```cpp
#define I2S_BCLK_PIN        1   // D0
#define I2S_LRC_PIN         2   // D1
#define I2S_DIN_PIN         3   // D2
#define LED_PIN             4   // D3
#define BAT_SENSE_PIN       5   // D4
#define RESCUE_BTN_PIN      6   // D5
#define STATUS_LED_PIN      43  // D6
#define SD_CS_PIN           44  // D7
#define SD_SCK_PIN          7   // D8
#define SD_MISO_PIN         8   // D9
#define SD_MOSI_PIN         9   // D10
#define NUM_LEDS            16
#define RESCUE_HOLD_TIME_MS 3000
#define BATTERY_CALIBRATION 2.0
```

## Key Libraries

| Library | Purpose |
|---------|---------|
| `ArduinoJson` | JSON serialization for UDP payloads |
| `NTPClient` or native `sntp` | NTP clock sync (update every 15s) |
| `ESP8266Audio` or `MiniMP3` | MP3 decode → I2S output on Core 1 |
| `FastLED` or `Adafruit_NeoPixel` | WS2812B LED control |
| `driver/i2s.h` | Built-in ESP32 I2S driver (no install needed) |

## Test & Validation Sequence

Hardware must be validated before implementing system logic. See `Testplan.md` for full procedures. Order:
1. Status LED blink (GPIO 43)
2. NeoPixel rainbow (GPIO 4)
3. Battery voltage via Serial
4. SD card mount + file list
5. **I2S amp tone test** → `AudioTest/AudioTest.ino` (440Hz sine wave, uses `driver/i2s.h`)
6. Rescue button input (GPIO 6)

## Implementation Phases (from `plan.md`)

1. **Network + Heartbeat** — WiFi connect, ArduinoJson, UDP telemetry to server
2. **NTP Sync** — <20ms drift between nodes verified on serial
3. **Audio Pipeline** — LittleFS MP3 playback on Core 1, no stutter under WiFi load
4. **Scheduled Trigger** — UDP PLAY command → calculated delay → synchronized start
5. **Dashboard** — Node.js server + Socket.io grid UI with device state colors

## Current State

`src/main.cpp` is the PlatformIO firmware entry point (currently a blank scaffold). The old Arduino sketch in `sketch_feb21a_copy_20260221203544/` is superseded. Implementation follows the 5-phase plan above.
