# ESP32-C3 MQTT Audio Annunciator (I2S + MAX98357A)

A lightweight, network-triggered **audio annunciator** for embedded systems.

This project uses an **ESP32-C3**, a **MAX98357A I2S Class-D amplifier**, and **MQTT** to generate short audio cues (“chirps”, tones, or sound files) in response to system events.

Typical use cases:
- Automation alerts
- Equipment state changes
- Sensor threshold notifications
- Headless systems that need audible feedback
- Node-RED / Home Assistant / MQTT-driven workflows

---

## Design goals

- Deterministic (no PWM timing hacks)
- MQTT as the control plane
- Simple hardware (one MCU + one amp + one speaker)
- Expandable (multiple tones / chirps / file playback)
- Headless operation

---

## Hardware

### Required
- ESP32-C3 dev board
- MAX98357A I2S amplifier breakout
- 4–8 Ω speaker
- Wi‑Fi network
- MQTT broker

### Optional
- MicroSD card (for WAV/MP3 playback)
- External 3.3 V regulator (for higher speaker power)
- Enclosure

---

## Wiring

### ESP32-C3 → MAX98357A

| ESP32‑C3 | MAX98357A |
|---:|:---|
| GPIO4 | BCLK |
| GPIO5 | LRC / WS |
| GPIO6 | DIN |
| 3V3 | VIN |
| GND | GND |

**Important**
- `SD/EN` on the MAX98357A must be **HIGH** (tie to 3V3).
- Speaker connects to **SPK+ / SPK− only** (never to GND).
- MAX98357A is a **mono amplifier**, but it commonly expects a **stereo-framed I2S stream**. This project duplicates the mono signal into both L/R slots.

---

## Architecture

```
MQTT event
   ↓
ESP32‑C3
   ↓ (I2S)
MAX98357A
   ↓
Speaker
```

- MQTT messages trigger audio events
- Audio is generated digitally (I2S), not PWM
- Stereo I2S frames are used internally; mono is duplicated to L/R

---

## Features

- Wi‑Fi connect with optional Serial debug logging
- MQTT subscribe trigger (`speaker/true`)
- One-shot chirp annunciation (frequency sweep)
- MQTT heartbeat every 15 seconds (`speaker/heartbeat`, retained)
- Stable I2S streaming using buffered writes (avoids underruns/noise)

---

## MQTT interface

### Trigger (subscribe)
- **Topic:** `speaker/true`
- **Payload:** anything (e.g. `true`, `1`, `on`)

Each publish triggers **one chirp**.

### Heartbeat (publish)
- **Topic:** `speaker/heartbeat`
- **Payload:** `alive`
- **Retained:** `true`
- **Interval:** 15 seconds

---

## Build and flash

1. Install Arduino IDE and the ESP32 board support package (Espressif).
2. Install library **PubSubClient** (Arduino Library Manager).
3. Open the sketch: `esp32c3_mqtt_annunciator.ino`
4. Set:
   - `WIFI_SSID`, `WIFI_PASS`
   - `MQTT_HOST`
   - I2S pins if you changed wiring
5. Select the correct ESP32‑C3 board and COM port.
6. Upload.

---

## Expansion paths

### 1) Multiple tones / patterns
Map MQTT topics (or payload strings) to different chirps/tones:
- success chime
- error double-beep
- warning sweep
- alarm tone

### 2) WAV playback from SD (recommended)
WAV is the simplest embedded file format to stream:
- 16‑bit PCM
- mono
- 22,050 Hz or 44,100 Hz

No decoding required. Stream PCM frames from SD → I2S.

### 3) MP3 playback (optional)
Possible, but requires an MP3 decoder and more RAM/CPU. Use only if storage size matters.

---

## Status

- Hardware validated
- I2S transport stable
- MQTT control stable
- Suitable for unattended operation

---

## License

MIT
