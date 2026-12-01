<!-- Animated Waving Header Banner -->
<p align="center">
  <img src="https://capsule-render.vercel.app/api?type=waving&color=0:0A192F,100:00B894&height=220&section=header&text=AIDO&fontSize=75&fontColor=ffffff&animation=fadeIn&fontAlignY=38&desc=Smart%20Care%20%26%20Automated%20Medication%20Dispenser&descAlignY=62&descSize=20" width="100%"/>
</p>

<!-- Live Typing Animation -->
<p align="center">
  <a href="https://youtu.be/2wjM15UCLe0">
    <img src="https://readme-typing-svg.demolab.com?font=Fira+Code&weight=600&size=20&duration=2800&pause=1000&color=00B894&center=true&vCenter=true&width=700&lines=Dual-ESP32+IoT+Medication+Dispenser;3+Motorized+Hoppers+%2B+Touchless+Smart+Tray;Kotlin+%26+Jetpack+Compose+Companion+App;Real-Time+MQTT+Sync+%2B+Offline+NVS+Storage" alt="AIDO Features" />
  </a>
</p>

<!-- Quick Action Badges -->
<p align="center">
  <a href="[YOUR_VERCEL_URL]">
    <img src="https://img.shields.io/badge/🌐_Live_Website-Vercel-000000?style=for-the-badge&logo=vercel&logoColor=white" />
  </a>
  <a href="https://github.com/ALX32066/AIDO-APP">
    <img src="https://img.shields.io/badge/💻_App_Source_Code-GitHub-7F52FF?style=for-the-badge&logo=kotlin&logoColor=white" />
  </a>
  <a href="https://github.com/ALX32066/AIDO-APP/releases">
    <img src="https://img.shields.io/badge/📱_Download_APK-Releases-3DDC84?style=for-the-badge&logo=android&logoColor=white" />
  </a>
  <a href="https://youtu.be/2wjM15UCLe0">
    <img src="https://img.shields.io/badge/🎥_Watch_Intro_Video-YouTube-FF0000?style=for-the-badge&logo=youtube&logoColor=white" />
  </a>
</p>

<p align="center">
  <img src="https://img.shields.io/badge/Hardware-Dual%20ESP32-00979D?style=flat-square&logo=espressif" />
  <img src="https://img.shields.io/badge/Firmware-C%2B%2B%20%2F%20Arduino-00599C?style=flat-square&logo=cplusplus" />
  <img src="https://img.shields.io/badge/Mobile%20App-Kotlin%20%7C%20Jetpack%20Compose-7F52FF?style=flat-square&logo=kotlin" />
  <img src="https://img.shields.io/badge/Protocol-MQTT%20%7C%20UART%20%7C%20I2C-660066?style=flat-square" />
</p>

---

## 📖 Overview

**AIDO** is an IoT-enabled automated tabletop medication scheduling and dispensing system engineered for older adult care. It eliminates missed or incorrect doses by dispensing pills from **three independent motorized hoppers**, presenting them via a **touchless sensor-driven sliding tray**, delivering **clear voice and OLED reminders**, and synchronizing live status logs with a companion **Android application** over MQTT.

---

## 🎥 Intro & Product Showcase

<p align="center">
  <a href="https://youtu.be/2wjM15UCLe0" target="_blank">
    <img src="https://img.youtube.com/vi/2wjM15UCLe0/maxresdefault.jpg" alt="Watch AIDO Intro Video on YouTube" width="85%" />
  </a>
  <br/>
  <sub><b>▶️ Click the banner above to watch the full AIDO introduction video on YouTube:</b> <a href="https://youtu.be/2wjM15UCLe0">https://youtu.be/2wjM15UCLe0</a></sub>
</p>

---

## ✨ Key Features

* **💊 3 Motorized Hoppers (`A`, `B`, `C`):** Each hopper pairs a coin vibration motor (5-second pill alignment) with an SG90 servo dispensing mechanism and an IR drop sensor to verify pill release (`DISPENSED` / `INCOMPLETE`).
* **🖐️ Touchless Smart Tray:** Activated by an HC-SR04 ultrasonic sensor (`< 20 cm`) and front IR approach sensor, driving a 28BYJ-48 stepper motor to smoothly slide the tray open. Dual inside-tray IR sensors (OR-gate logic) confirm whether the patient picked up the medication (`COLLECTED` / `UNCOLLECTED`).
* **🔊 Live OLED & Voice Alerts:** Displays a real-time digital clock and scrolling `"MEDICINE TIME"` alerts on an SSD1306 OLED screen, accompanied by DFPlayer Mini voice prompts for both scheduled medication and daily water intake reminders.
* **📴 Offline-First Reliability:** Schedules received from the mobile app are stored in ESP32 **Non-Volatile Storage (NVS)** alongside a battery-backed **DS3231 RTC** (auto-synced with NTP), ensuring accurate dispensing even without Wi-Fi or after a power outage.
* **🚨 Emergency SOS & Health Telemetry:** Features a physical debounced SOS push button that triggers a local alarm and sends instant emergency alerts to caregivers, along with DHT22 room temperature updates and 20-second online heartbeats.

---

## 🏗️ System Architecture

To prevent motor PWM jitter and guarantee responsive sensor tracking alongside uninterrupted Wi-Fi/MQTT connectivity, AIDO splits responsibilities across a **Dual-ESP32 Architecture** linked via wired **UART (`Serial2` @ 9600 baud)**:

```text
┌──────────────────────────────┐        UART (Serial2)        ┌──────────────────────────────┐
│         MASTER ESP32         │ ◄──────────────────────────► │       SECONDARY ESP32        │
│                              │   'S','B','C','E','W'  ───►  │                              │
│ • Wi-Fi & MQTT Client        │   ◄─── '1','0','T','X','R','N'│ • Hopper B & C Servos/Vib    │
│ • NVS Schedule Storage       │                              │ • 28BYJ-48 Stepper Tray      │
│ • DS3231 RTC & NTP Sync      │                              │ • Ultrasonic & Front IR      │
│ • SSD1306 OLED Display       │                              │ • Dual Inside-Tray IRs (OR)  │
│ • DFPlayer Mini Voice Alerts │                              └──────────────────────────────┘
│ • DHT22 Temp & SOS Button    │
│ • Hopper A Servo/Vib/IR      │
└──────────────┬───────────────┘
               │ Wi-Fi / MQTT (broker.hivemq.com)
               ▼
┌──────────────────────────────┐
│    ANDROID COMPANION APP     │
│  (Kotlin & Jetpack Compose)  │
│  [github.com/ALX32066/AIDO-APP](https://github.com/ALX32066/AIDO-APP)│
└──────────────────────────────┘
```

---

## 🔌 Hardware Pinout & MQTT Protocol

<details>
  <summary><b>Click to expand Master & Secondary ESP32 Pin Mapping</b></summary>
  <br/>

  ### Master ESP32 Pinout
  | Component | GPIO Pin | Interface / Notes |
  | :--- | :--- | :--- |
  | **OLED Display (SSD1306)** | `GPIO 21` (SDA), `GPIO 22` (SCL) | I2C (`0x3C`) |
  | **DS3231 RTC Module** | `GPIO 21` (SDA), `GPIO 22` (SCL) | Shared I2C Bus |
  | **DFPlayer Mini (Audio)** | `GPIO 32` (RX), `GPIO 33` (TX) | `Serial1` (9600 baud) |
  | **Secondary ESP32 Link** | `GPIO 16` (RX), `GPIO 17` (TX) | `Serial2` (9600 baud) |
  | **DHT22 Temp Sensor** | `GPIO 25` | Digital Data |
  | **Emergency SOS Button** | `GPIO 26` | `INPUT_PULLUP` (to GND) |
  | **Hopper A Servo** | `GPIO 18` | PWM Control |
  | **Hopper A Vibration Motor** | `GPIO 19` | Digital Output |
  | **Hopper A Drop IR Sensor** | `GPIO 23` | Digital Input (`LOW` = Detected) |

  ### Secondary ESP32 Pinout
  | Component | GPIO Pin | Interface / Notes |
  | :--- | :--- | :--- |
  | **Master ESP32 Link** | `GPIO 16` (RX), `GPIO 17` (TX) | `Serial2` (9600 baud) |
  | **Tray Stepper (ULN2003)** | `GPIO 25, 27, 26, 32` | IN1, IN2, IN3, IN4 |
  | **Hopper B Servo / Vib / IR** | `GPIO 18` / `GPIO 12` / `GPIO 4` | Dispensing Mechanism B |
  | **Hopper C Servo / Vib / IR** | `GPIO 19` / `GPIO 14` / `GPIO 15` | Dispensing Mechanism C |
  | **Ultrasonic Sensor (HC-SR04)** | `GPIO 13` (Trig), `GPIO 33` (Echo) | Hand Distance (`< 20 cm`) |
  | **Front Approach IR Sensor** | `GPIO 23` | Hand Detection |
  | **Inside Tray IR Sensors (×2)** | `GPIO 34`, `GPIO 35` | OR-Gate Pill Verification |
</details>

<details>
  <summary><b>Click to expand MQTT Topics & JSON Payloads</b></summary>
  <br/>

  * **Broker:** `broker.hivemq.com` (Port `1883`) | **Base Topic:** `aido_box_01`

  | Topic | Direction | Payload Example |
  | :--- | :--- | :--- |
  | `aido_box_01/schedules` | App → Device | `[{"hopper":"A","hour":8,"minute":0,"pills":1}]` |
  | `aido_box_01/command` | App → Device | `TEST_A`, `TEST_B`, `TEST_C`, `EMERGENCY`, `STOP_EMERGENCY` |
  | `aido_box_01/medicine_logs` | Device → App | `{"event":"DISPENSED","hopper":"A"}` / `{"event":"COLLECTED","hopper":"A"}` |
  | `aido_box_01/status` | Device → App | `{"online": true}` (Heartbeat every 20s) |
  | `aido_box_01/sensor/temperature` | Device → App | `{"roomTempC": 30.1}` (Every 30s) |
  | `aido_box_01/alert/sos` | Device → App | `{"alert": "SOS_TRIGGERED"}` |
</details>

---

## 🛠️ Tech Stack

<p align="center">
  <img src="https://skillicons.dev/icons?i=cpp,arduino,kotlin,androidstudio,vercel,git,github" />
</p>

* **Embedded Firmware:** C++ (Arduino Core for ESP32), `ESP32Servo`, `PubSubClient`, `ArduinoJson`, `Preferences` (NVS), `RTClib`, `Adafruit_SSD1306`, `DFRobotDFPlayerMini`, `DHT`, `Stepper`
* **Mobile Application:** Kotlin, Jetpack Compose, Android Studio — [View App Repository](https://github.com/ALX32066/AIDO-APP)
* **Project Website:** Hosted on Vercel — [Visit Live Website]([YOUR_VERCEL_URL])

---

## 🚀 Getting Started

1. **Clone This Repository:**
   ```bash
   git clone [https://github.com/ALX32066/](https://github.com/ALX32066/)[YOUR_MAIN_REPO_NAME].git
   ```
2. **Flash Firmware:**
   * Open the Master and Secondary `.ino` sketches in Arduino IDE.
   * Update `ssid` and `password` in the Master sketch with your Wi-Fi credentials.
   * Upload each sketch to its respective ESP32 board and connect `TX2 ↔ RX2`, `RX2 ↔ TX2`, and `GND ↔ GND`.
3. **Install Companion Android App:**
   * Download the latest APK from [AIDO-APP Releases](https://github.com/ALX32066/AIDO-APP/releases) or build from source via [ALX32066/AIDO-APP](https://github.com/ALX32066/AIDO-APP).

---

## 🧩 System Modules

* **Mechanical Assembly:** 3-hopper servo/vibration dispensing mechanism, drop verification, Dual-ESP32 UART link, and physical SOS alarm.
* **Communication:** Companion Kotlin Android app, MQTT real-time messaging, JSON schedule synchronization, and NVS offline storage.
* **Display, Audio & Temperature:** DS3231 RTC + NTP timekeeping, OLED clock/alerts, DFPlayer Mini voice prompts, and DHT22 thermal monitoring.
* **Tray System:** Stepper-driven sliding medication tray, ultrasonic/IR user detection, and dual-IR collection verification.

<!-- Animated Waving Footer -->
<p align="center">
  <img src="https://capsule-render.vercel.app/api?type=waving&color=0:0A192F,100:00B894&height=110&section=footer" width="100%"/>
</p>
