# SmartHatch | IoT Egg Incubator

An educational ESP32-based prototype for monitoring and controlling an egg incubator through a local web interface.

## Features
- DHT11 temperature and humidity monitoring and 16×2 I2C LCD display.
- Automatic heater control using hysteresis, manual relay control and software cutoff logic.
- Local Wi-Fi access point and HTTP JSON API.
- Adjustable upper temperature threshold stored using ESP32 Preferences.
- Optional ESP32-CAM image preview integration.
- Standalone mobile dashboard with simulated sensor data.

## Architecture
```mermaid
flowchart LR
  D[DHT11] --> E[ESP32]
  E --> L[I2C LCD]
  E --> R[Heater relay]
  E <-->|Local HTTP| W[Web dashboard]
  C[Optional ESP32-CAM] --> W
```

## Hardware pin assignments
| Component | ESP32 pin |
|---|---|
| DHT11 | GPIO 4 |
| Relay input | GPIO 5 |
| LCD SDA | GPIO 21 |
| LCD SCL | GPIO 22 |

LCD address: `0x27`. Relay logic in the supplied code is active-high; confirm your module before use.

## Try the browser demo
Open `docs/index.html` in a browser. Demo mode is enabled by default and does not require hardware. Temperature and humidity are simulated. Camera and SD-saving functions require a separate compatible camera service, not included here. For a public GitHub Pages demo, publish the `/docs` folder from the main branch and leave demo mode enabled.

## Firmware setup (bench testing only)
1. Install Arduino IDE and the ESP32 board package.
2. Install DHT sensor library, a compatible LiquidCrystal_I2C library and ArduinoJson (the sketch uses the version 6-style API). Wire, WiFi, WebServer and Preferences come with the relevant platform libraries.
3. Open `firmware/SmartHatch/SmartHatch.ino` and select your ESP32 board.
4. Set private local AP credentials in a local copy; never commit real credentials. The supplied values are masked placeholders.
5. Compile and test with an indicator or dummy load rather than a live heater. Join the AP and open the address printed in Serial Monitor (115200 baud).

## HTTP API
| Method | Path | Purpose |
|---|---|---|
| GET | `/` | Embedded dashboard |
| GET | `/api/status` | Sensor readings, relay state, mode, thresholds and uptime |
| POST | `/api/control` | JSON keys `relay`, `auto_mode`, `temp_off_threshold` |

## Status and limitations
Historical ESP32 prototype; not the later Raspberry Pi / machine-learning design. No ML model or camera firmware is included. Source copied as supplied, not compiled or hardware-tested for this portfolio. The standalone demo and firmware differ in temperature bounds, and the standalone auto-mode button does not send the backend auto-mode command. Cross-origin and HTTPS restrictions can prevent live-device connections. The firmware has no application-level authentication and must not be exposed to the public internet. The original Preferences key exceeds the typical ESP32 NVS key length limit; persistence needs verification/fixing. The original temperature thresholds are not validated incubation recommendations. Independent thermal protection, sensor validation, secure controls and hardware testing are required before operating a real heater. Manual commands can briefly energize the relay before safety checks run.

## Credits
Confirm individual contributions and permission to publish any shared code before making this repository public. No license has been assigned in this starter.
