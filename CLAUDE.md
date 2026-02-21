# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project Overview

Synapse is a distributed IoT audio and lighting system consisting of 16 wireless nodes. Each node is a **Seeed Studio XIAO ESP32-S3** running Arduino firmware that synchronizes audio playback (MAX98357A I2S amplifier) and RGB LED effects (WS2812B NeoPixels) across the network.

## Hardware Platform

- **MCU:** Seeed Studio XIAO ESP32-S3 (dual-core Xtensa, WiFi + BLE)
- **Audio:** MAX98357A I2S mono amplifier
- **LEDs:** WS2812B addressable RGB (NeoPixels), up to 16 per node
- **Storage:** SD card via SPI
- **Power:** 3.7V LiPo + USB-C charging

## Build & Upload

This is an Arduino project. Use Arduino IDE or PlatformIO:

```bash
# Arduino IDE: open .ino file, select board "XIAO_ESP32S3", then Verify (Ctrl+R) / Upload (Ctrl+U)

# PlatformIO
platformio run                          # compile
platformio run --target upload          # compile + upload
platformio device monitor               # open serial monitor
```

No automated tests exist — validation is done by flashing to hardware and observing behavior.

## Hardware Architecture: "Split-Brain" Pinout

The pin layout deliberately separates the SPI storage bus (right side) from the I2S/action bus (left side) to minimize interference:

| Bus | Component | XIAO Pin | GPIO |
|-----|-----------|----------|------|
| I2S | Audio BCLK | D0 | 1 |
| I2S | Audio LRC | D1 | 2 |
| I2S | Audio DIN | D2 | 3 |
| Data | NeoPixel | D3 | 4 |
| ADC | Battery sense | D4 | 5 |
| Input | Rescue button | D5 | 6 |
| Output | Status LED | D6 | 43 |
| SPI | SD CS | D7 | 44 |
| SPI | SD SCK | D8 | 7 |
| SPI | SD MISO | D9 | 8 |
| SPI | SD MOSI | D10 | 9 |

Key wiring notes from `readme.md`:
- **Rescue button (D5):** Must use `INPUT_PULLUP`; active LOW. 3-second hold enters AP mode.
- **Battery voltage:** `Voltage = (analogRead(BAT_SENSE_PIN) * 3.3 / 4095) * 2` (100kΩ/100kΩ divider)
- **NeoPixel VCC:** Power from BAT+ or 5V pin, never 3V3. Add 470Ω resistor on data line.
- **MAX98357A SD_MODE:** Pull to VCC via 100kΩ to force amplifier on.

## Firmware Structure

The canonical pin `#define` block (from `readme.md`) should be placed in `config.h` or at the top of the main sketch:

```cpp
#define SD_CS_PIN       44
#define SD_SCK_PIN      7
#define SD_MISO_PIN     8
#define SD_MOSI_PIN     9
#define I2S_BCLK_PIN    1
#define I2S_LRC_PIN     2
#define I2S_DIN_PIN     3
#define LED_PIN         4
#define NUM_LEDS        16   // update per node
#define BAT_SENSE_PIN   5
#define RESCUE_BTN_PIN  6
#define STATUS_LED_PIN  43
#define RESCUE_HOLD_TIME_MS 3000
#define BATTERY_CALIBRATION 2.0
```

## Current State

The sketch in `sketch_feb21a_copy_20260221203544/` is a minimal LED proof-of-concept (cycles 8 NeoPixels green). The following subsystems are planned but not yet implemented:
- I2S audio playback from SD card
- WiFi/BLE node synchronization protocol
- Rescue button / AP configuration mode
- Battery monitoring
