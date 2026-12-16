# TERRA — Standalone Voice-Guided Handheld Navigator

<p align="center">
  <img src="docs/device-build.png" alt="Upgraded TERRA Handheld Build" width="420">
</p>

**TERRA** is a pocket-sized, open-source compass for mindful outdoor wandering—letting you leave your phone behind and explore your surroundings without getting lost. Originally conceived as an experimental open-source concept by [Modem Works](https://modemworks.com/projects/terra/), this fork modernizes the hardware, firmware, and physical enclosure into a **fully standalone, voice-driven handheld navigator**.

---

## What Changed in This Fork

In Modem Works' original design, generating a new walking route required tethering the device to a computer, running a local Node.js + Google Places web app, downloading a `config.h` file, and re-flashing the ESP32 before every walk. Several parts of the original build guide were also incomplete.

This project upgrades TERRA across firmware, electronics, and CAD so routes can be generated **directly on the device, anywhere on the go**:

### 1. On-Device Voice Route Generation (Whisper + GPT-4o-mini)
- **Push-to-Talk Hardware**: Added an **SPH0645 I2S MEMS Microphone** and a **tactile push button** directly to the handheld. Hold the button and speak your available time and intention (e.g., *"30-minute peaceful walk through parks"*).
- **Signal Processing & Noise Isolation**: Temporarily quiets the SPI display backlight/chip-select during audio capture to reduce electrical noise on the compact bus, streams 32-bit I2S audio at 16 kHz, bit-shifts samples (`>> 14`) into clean 16-bit PCM voice audio, and constructs an in-memory RIFF/WAV buffer on the ESP32 heap.
- **Direct Cloud Pipeline over HTTPS**:
  1. Sends `multipart/form-data` WAV audio directly from the ESP32 to OpenAI's **Whisper (`whisper-1`)** API for speech-to-text transcription.
  2. Combines the live GPS fix (`TinyGPS++`) with the spoken intention and queries **GPT-4o-mini** (`json_object` mode) to generate an array of latitude/longitude waypoints on the fly—no computer or re-flashing required.

### 2. Proximity-Modulated "Heartbeat" Haptic Feedback
- Upgraded the **DRV2605L Haptic Controller + LRA Disc Motor** from a single arrival buzz to a dynamic **heartbeat pulse** while navigating.
- Pulse intervals scale continuously from `2000 ms` (at ≥100 m) down to `300 ms` (at ≤15 m) as you approach each waypoint, giving eyes-free spatial feedback alongside a live distance readout (`meters`) and directional compass arrows on the round LCD.

### 3. Modular Firmware & Display Driver Migration
- Refactored the monolithic sketch into modular units under [`Arduino Code/Terra/`](Arduino%20Code/Terra/):
  - `Terra.ino` — Hardware initialization, Wi-Fi connection, I2S driver setup, and main state loop.
  - `Voice.ino` — Push-to-talk I2S audio capture, noise reduction, WAV header construction, and Whisper API client.
  - `Navigation.ino` — GPS lock validation and GPT-4o-mini JSON waypoint generation/parsing.
  - `UI.ino` — CMPS12 tilt-compensated compass heading (`I2C 0x60`), relative bearing math, 8-way directional arrow rendering, live distance overlay, and heartbeat haptic scheduling.
  - `config.h` & `assets.h` — Centralized pin definitions, audio buffer settings, and bitmap assets.
- Migrated display rendering from `TFT_eSPI` (which required manual edits inside global Arduino library headers) to **`Adafruit_GFX` + `Adafruit_GC9A01A`** with explicit pin configuration in `config.h`.

### 4. Custom 3D-Printed Enclosure Modifications
- Modified the translucent resin top and bottom shell STLs ([`STL Files/`](STL%20Files/)) to add precision cutouts and mounting clearance for the I2S microphone port and tactile push-to-talk switch.
- Designed a custom 3D-printed **Button Cap** (`STL Files/TERRA_BUTTON_CAP.stl`) from scratch for ergonomic actuation.

### 5. Streamlined Optional Companion Web App (`App/`)
- Updated the legacy local web trail generator in [`App/`](App/) to use the browser's built-in **Geolocation API** (eliminating the Google Places API key requirement) and added an optional **"Vibe"** prompt field.

---

## System Architecture

<p align="center">
  <img src="docs/block-diagram.jpg" alt="TERRA System Block Diagram" width="600">
</p>

### Hardware Components
- **Microcontroller**: Adafruit ESP32 Feather V2 (8 MB Flash, 2 MB PSRAM, Wi-Fi)
- **Display**: Waveshare 1.28" Round LCD Display Module (240×240, GC9A01 Driver, SPI)
- **Microphone**: SPH0645 I2S MEMS Microphone Breakout
- **GPS**: GT-U7 / Beitian BN-880 GPS Module (UART, NMEA)
- **Compass**: CMPS12 Tilt-Compensated Magnetic Compass (I2C `0x60`)
- **Haptics**: Adafruit DRV2605L Haptic Controller Breakout (I2C) + LRA Vibrating Mini Motor Disc
- **Controls & Power**: Tactile Push Button, 3.7V LiPo Battery / USB-C Power, USB-C Male/Female Breakouts
- **Enclosure**: Translucent resin/PLA top & bottom shells + custom button cap ([`STL Files/`](STL%20Files/))

### Wiring & Pinout (`Arduino Code/Terra/config.h`)

| Peripheral | Signal | ESP32 Feather V2 Pin | Protocol |
| :--- | :--- | :--- | :--- |
| **1.28" Round LCD** | `MOSI` (`DIN`) | `14` | SPI |
| | `SCLK` (`CLK`) | `32` | SPI |
| | `CS` | `15` | SPI |
| | `DC` | `33` | SPI |
| | `RST` | `13` | SPI |
| | `BL` (Backlight) | `39` | GPIO |
| **SPH0645 I2S Mic** | `WS` (`LRCLK`) | `26` | I2S |
| | `DOUT` (`DATA`) | `25` | I2S |
| | `BCLK` | `19` | I2S |
| **Tactile Button** | `BTN_PIN` | `27` (`INPUT_PULLDOWN`) | GPIO |
| **GPS Module** | `TX` → ESP32 `RX` | `7` | UART (`9600` baud) |
| | `RX` ← ESP32 `TX` | `8` | UART (`9600` baud) |
| **CMPS12 Compass** | `SDA` / `SCL` | `SDA` / `SCL` | I2C (`0x60`) |
| **DRV2605L Haptics** | `SDA` / `SCL` | `SDA` / `SCL` | I2C (`0x5A`) |

*(All peripherals share common `3V` and `GND` rails.)*

---

## Firmware Setup

1. **ESP32 Board Support**:
   - In Arduino IDE, open **Preferences** and add the ESP32 Boards Manager URL:
     ```text
     https://raw.githubusercontent.com/espressif/arduino-esp32/gh-pages/package_esp32_dev_index.json
     ```
   - Install the `esp32` platform via Boards Manager and select **Adafruit Feather ESP32 V2**.

2. **Install Required Libraries** (via Arduino Library Manager):
   - `Adafruit GFX Library`
   - `Adafruit GC9A01A`
   - `Adafruit DRV2605 Library`
   - `TinyGPSPlus`
   - `ArduinoJson` (v7+)

3. **Configure Wi-Fi & OpenAI Credentials**:
   - Open [`Arduino Code/Terra/config.h`](Arduino%20Code/Terra/config.h) and set your hotspot/Wi-Fi credentials and OpenAI API key locally:
     ```cpp
     const char* ssid = "YOUR_WIFI_SSID";
     const char* password = "YOUR_WIFI_PASSWORD";
     const char* openai_key = "YOUR_OPENAI_API_KEY";
     ```
   - > **Note**: Do **not** commit real Wi-Fi passwords or API keys to version control.

4. **Flash & Use**:
   - Open `Arduino Code/Terra/Terra.ino` in Arduino IDE and upload to the ESP32.
   - Wait for Wi-Fi connection and a valid outdoor GPS satellite lock.
   - Hold the push button, speak your desired duration and walking intention, and release—TERRA will display `THINKING` → `MAPPING...` and begin guiding you with directional arrows, distance in meters, and heartbeat haptic pulses.

---

## Optional Companion Web App (`App/`)

If you prefer generating static `config.h` route files from a browser:

```bash
cd App
npm install
OPENAI_API_KEY="your_api_key_here" node server.js
```

Then open `App/index.html` in your browser, allow location access, enter an optional vibe and duration, and download the generated `config.h`.

---

## Repository Structure

```text
├── Arduino Code/
│   ├── Terra/               # Upgraded standalone voice + haptic ESP32 firmware
│   └── Sensor Example Code/ # Individual hardware peripheral test sketches
├── STL Files/               # Modified translucent shell STLs + custom button cap STL
├── docs/                    # Hardware build photo and system block diagram
├── App/                     # Optional local Node.js + browser geolocation trail generator
├── Illustrations/           # Original compass arrow and checkpoint vector assets
└── TERRA_ASSEMBLY GUIDE.pdf # Original Modem Works baseline assembly guide
```

---

## Credits & License

- **Hardware, Voice/Haptic Firmware & CAD Upgrades**: Maxwell Smith (Georgia Tech — CS 3651 Prototyping Intelligent Devices)
- **Original Concept & Baseline Open-Source Design**: [Modem Works](https://modemworks.com/projects/terra/) (Industrial Design: Panter&Tourron; Baseline Software/Hardware: Alice Stewart; Renderings: Côme Lart; Illustrations: Hugo Bernier)

Licensed under the [GNU General Public License v3.0](LICENSE).
