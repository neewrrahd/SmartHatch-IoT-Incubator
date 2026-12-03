# SmartHatch | IoT Egg Incubator

An educational ESP32-based prototype for monitoring and controlling an egg incubator through a local web interface.

## Features
- DHT11 temperature and humidity monitoring and 16×2 I2C LCD display.
- Automatic heater control using hysteresis, manual relay control and software cutoff logic.
- Local Wi-Fi access point and HTTP JSON API.
- Adjustable upper temperature threshold stored using ESP32 Preferences.
- Dedicated ESP32-CAM firmware for local continuous MJPEG visual monitoring and JPEG snapshots (recreated, validation pending).
- Standalone mobile dashboard with simulated sensor data.

## Architecture
```mermaid
flowchart LR
  D[DHT11] --> E[ESP32]
  E --> L[I2C LCD]
  E --> R[Heater relay]
  E <-->|Local HTTP| W[Web dashboard]
  C[ESP32-CAM] -->|MJPEG over local Wi-Fi| W
  E -. Wi-Fi access point .- C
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
[Open the public SmartHatch demo](https://neewrrahd.github.io/smarthatch-iot-incubator/). Alternatively, open `docs/index.html` locally. Sensor readings and controls are simulated, and the camera panel explicitly indicates that a physical camera is required. The public demo makes no hardware requests. For GitHub Pages, publish `/docs` from the main branch. The link requires successful Pages deployment.

## Firmware setup (bench testing only)
1. Install Arduino IDE and the ESP32 board package.
2. Install DHT sensor library, a compatible LiquidCrystal_I2C library and ArduinoJson (the sketch uses the version 6-style API). Wire, WiFi, WebServer and Preferences come with the relevant platform libraries.
3. Open `firmware/SmartHatch/SmartHatch.ino` and select your ESP32 board.
4. Set private local AP credentials in a local copy; never commit real credentials. The supplied values are masked placeholders.
5. Compile and test with an indicator or dummy load rather than a live heater. Join the AP and open the address printed in Serial Monitor (115200 baud).

## ESP32-CAM live monitoring
The dedicated `firmware/SmartHatchCAM/SmartHatchCAM.ino` sketch targets an AI-Thinker ESP32-CAM with OV2640 and Arduino ESP32 3.x. Its purpose is visual monitoring of the incubator, not automated candling, egg classification or machine learning.

1. Select the AI-Thinker ESP32-CAM board in Arduino IDE. Confirm the physical board matches the assumed pinout.
2. Set local camera Wi-Fi credentials to match the main ESP32 access point. Do not commit real credentials.
3. Upload the camera sketch, join the main access point, and check the camera's Serial Monitor at 115200 baud for its IP address.
4. Open the camera's local monitoring page or the main incubator's dashboard. If the `.local` hostname fails, replace `ESP32_CAM_IP` in the main sketch with the camera IP address and reflash the main ESP32.

| Camera endpoint | Function |
|---|---|
| `http://eggincubator-cam.local/` | Standalone monitor |
| `http://eggincubator-cam.local:81/stream` | Continuous MJPEG feed |
| `http://eggincubator-cam.local/capture` | JPEG snapshot |
| `http://eggincubator-cam.local/status` | Camera status JSON |

Use the feed only on a trusted local network. The camera has no application-level authentication. SD-card storage is not included. The camera firmware and dashboard integration have not been compiled or tested on hardware.

## HTTP API
| Method | Path | Purpose |
|---|---|---|
| GET | `/` | Embedded dashboard |
| GET | `/api/status` | Sensor readings, relay state, mode, thresholds and uptime |
| POST | `/api/control` | JSON keys `relay`, `auto_mode`, `temp_off_threshold` |

## Status and limitations
Historical ESP32 prototype; not the later Raspberry Pi / machine-learning design. No ML model is included. The original heater-control logic is retained; camera firmware and streaming integration are newly recreated, not compiled or hardware-tested for this portfolio. The standalone public demo is simulation-only. The local dashboard still has a temperature-adjustment UI bound that differs from the backend limits. Browser behavior and local hostname resolution may affect streaming. The firmware has no application-level authentication and must not be exposed to the public internet. The original Preferences key exceeds the typical ESP32 NVS key length limit; persistence needs verification/fixing. The original temperature thresholds are not validated incubation recommendations. Independent thermal protection, sensor validation, secure controls and hardware testing are required before operating a real heater. Manual commands can briefly energize the relay before safety checks run.

## Credits
Confirm individual contributions and permission to publish any shared code before making this repository public. No license has been assigned in this starter.
