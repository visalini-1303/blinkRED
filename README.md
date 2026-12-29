# Blink-to-Speak

**Wearable Infrared Eye-Blink Assistive Communication and Environmental Control System**

Blink-to-Speak is a low-cost (under ₹700), wearable, non-invasive Augmentative and Alternative Communication (AAC) and room-automation prototype designed for individuals with severe neuromotor paralysis, locked-in syndrome, amyotrophic lateral sclerosis (ALS), brainstem stroke, or post-operative intubation.

Developed by **Team Xenia** (FUSION Hardware Hackathon) at **KPR Institute of Engineering and Technology (Autonomous), Coimbatore**.

---

## Overview

Conventional camera-based eye-gaze tracking systems are prohibitively expensive (often exceeding ₹1.5 lakhs), sensitive to ambient lighting, and rarely support direct control over bedside appliances. Blink-to-Speak addresses these limitations by mounting a reflective infrared (IR) proximity sensor onto a standard lightweight plastic eyeglass frame interfaced with an ESP32 Wi-Fi microcontroller.

The embedded firmware automatically calibrates the user's open-eye baseline on startup, filters involuntary blinking through temporal debouncing, and maps deliberate multi-blink patterns to caregiver alerts, emergency alarms, and room appliance controls.

---

## Key Features

* **Cost-Effective Architecture:** Built for under ₹700, representing a 99%+ cost reduction compared to commercial camera-based eye-gaze trackers.
* **24/7 Ambient-Independent Operation:** Uses an active reflective IR sensor that operates reliably in complete darkness.
* **Automatic Calibration & Noise Filtering:** Learns the wearer's open-eye resting state within 3 seconds of boot, filters electrical jitter, and ignores natural involuntary blinks (100–400 ms).
* **Zero-App Local Caregiver Dashboard:** The ESP32 hosts a standalone Wi-Fi Access Point (`BlinkToSpeak`) and serves a browser-based nurse dashboard (`http://192.168.4.1`) with real-time visual banners, elapsed timestamps, and Web Speech Synthesis (TTS) voice announcements.
* **Bedside Environmental Autonomy:** Enables direct toggling of room lighting and bedside fans via specific blink sequences.
* **Emergency Alerting:** A prolonged eye closure triggers an immediate audible buzzer at the nursing station and elevates the dashboard status to a high-priority crimson alert.

---

## Hardware Architecture

| Component | Specification | Functional Role |
| :--- | :--- | :--- |
| **Eyeglass Frame** | Lightweight polymer frame | Ergonomic wearable mount holding the IR sensor stably near the eye without skin contact |
| **IR Reflective Sensor** | 3.3V–5V digital/analog IR module | Emits invisible infrared light and detects eyelid closure via changes in reflected intensity |
| **Microcontroller** | ESP32 DevKit V1 (32-bit dual-core Wi-Fi) | Baseline calibration, debounce filtering, blink counting, GPIO switching, and HTTP hosting |
| **Piezo Buzzer** | 3.3V–5V active acoustic buzzer | Sounds an immediate audible alarm at the nursing station during prolonged emergency closures |
| **LED & Small DC Fan** | 5mm LED / 3V–5V DC motor fan | Prototypes bedroom light switching and bedside fan control |
| **Prototyping Hardware** | 830-point breadboard, resistors, jumpers | Circuit interconnection and current limiting between MCU pins and peripherals |

---

## Blink-to-Action Mapping

Isolated single blinks are ignored to prevent false triggers. Intentional sequences map to the following commands:

| Blink Pattern | Command | System Execution & Notification |
| :--- | :--- | :--- |
| **2 Quick Blinks** | Request Water | Dispatches `EVENT: WATER` to dashboard; displays blue alert card and triggers TTS voice alert |
| **3 Quick Blinks** | Request Food / Assistance | Dispatches `EVENT: ASSISTANCE` to dashboard; displays amber alert card and triggers TTS voice alert |
| **4 Quick Blinks** | Switch Off Lights | Toggles room light control GPIO pin (demonstrated via LED indicator) |
| **5 Quick Blinks** | Switch Off Fan | Toggles room fan control GPIO pin (demonstrated via DC prototype fan) |
| **Prolonged Blink (≥ 1.5 s)** | Medical Emergency | Activates nurse-station buzzer and displays crimson alert card (`EVENT: EMERGENCY`) |

---

## Signal Processing Parameters

The ESP32 firmware implements a deterministic state machine with the following default timing thresholds:

* `SETTLE_MS = 3000`: Startup eye-open baseline calibration window (supports automatic pin discovery on **GPIO 27** and **GPIO 23**).
* `DEBOUNCE_MS = 30`: Minimum transition duration to filter electrical spikes and optical jitter.
* `MIN_BLINK_MS = 60`: Minimum valid eye-closure duration received as an input from the user.
* `PATTERN_GAP_MS = 1200`: Eye-open silence window marking the completion of a blink sequence.
* `LONG_BLINK_MS = 1500`: Prolonged closure threshold to trigger the emergency alarm.
* `REBASE_MS = 5000`: Automatic recalibration timeout if frame displacement shifts the resting state.
* `COOLDOWN_MS = 2000`: Post-command refractory lockout to prevent duplicate alerts.

---

## Setup and Deployment

### 1. Hardware Assembly
1. Mount the reflective IR sensor onto the inside edge of the eyeglass frame, positioned adjacent to the eyelid without skin contact.
2. Connect the IR sensor output to **GPIO 27** (or **GPIO 23**) on the ESP32 DevKit V1.
3. Connect the LED indicator, DC fan module, and active piezo buzzer to their respective GPIO pins via the breadboard with appropriate current-limiting resistors.

### 2. Firmware Flashing
1. Open the Arduino IDE and install the **ESP32** board package.
2. Load the project `.ino` firmware (requires standard `WiFi.h` and `WebServer.h` libraries).
3. Select **ESP32 Dev Module** and upload the sketch.
4. Open the Serial Monitor at **115200 baud** to monitor calibration status (`SENSOR:...`) and real-time event logs (`EVENT:...`).

### 3. Caregiver Dashboard Connection
1. Power on the device and keep eyes open for **3 seconds** to complete baseline calibration.
2. Connect a caregiver's laptop or smartphone to the ESP32 Wi-Fi Access Point:
   * **SSID:** `BlinkToSpeak`
   * **Password:** `Blink@12345`
3. Open a web browser and navigate to **`http://192.168.4.1`**.
4. The dashboard polls the `/status` JSON endpoint every **500 ms** and announces incoming alerts via the browser's Web Speech Synthesis API without requiring external internet access.

---

## API Reference

### `GET /status`
Returns the most recent blink event payload in JSON format (CORS enabled):

```json
{
  "event": "WATER",
  "id": 1,
  "agoMs": 420
}
