# SentinelGate — Offline BLE & NFC Smart Lock (Firmware)

[![PlatformIO](https://img.shields.io/badge/PlatformIO-An%20open%20source%20ecosystem-orange.svg)](https://platformio.org/)

An enterprise-grade, offline-first smart lock firmware developed for **Siddhivinayak Residential Society** to address building demand for high-durability, cloud-independent entrance control. 

This firmware orchestrates dual-relays (for redundancy), a PN532 NFC reader, an SH1106 OLED display, a hardware interrupt-driven exit button, and a BLE server to deliver a highly secure, reliable, and maintenance-free access control system.

---

## 🏗️ Project Origin & Problem Statement

Modern residential buildings often face maintenance and security bottlenecks with conventional cloud-connected smart locks (reliance on internet connectivity, API subscription fees, and complex user management). The management of **Siddhivinayak Residential Society** required a solution that met the following constraints:
1. **100% Offline Operation:** No internet connection allowed at the gate due to structural Wi-Fi dead zones and privacy mandates.
2. **Dual-Factor Access:** Legacy-compatible NFC cards for elderly residents and secure Bluetooth Low Energy (BLE) app access for younger occupants.
3. **Audit Trails & Management:** A simple local admin interface to register cards, manage rooms, and export logs without cloud dependency.
4. **Hardware Fail-Safety:** Protection against microcontroller latch-up or single-relay failures.

This repository contains the firmware running on the gate-side ESP32 controller. It interfaces with a companion Flutter application (distributed to residents as a pre-compiled APK in a sibling repository).

---

## 🚀 Key Features & Engineering Highlights

### 1. Cryptographically Secure BLE Unlock (No RTC Required)
* **HMAC-SHA256 Authentication:** Verification of unlock commands uses HMAC-SHA256 signatures generated from a shared 256-bit cryptokey.
* **Replay Attack Prevention:** Requests are signed with a Unix timestamp. The ESP32 enforces a sliding 30-second window.
* **Dynamic Clock Calibration:** Since the ESP32 lacks a physical Real-Time Clock (RTC), its internal clock drifts. Every authenticated BLE request includes a verified timestamp, which the ESP32 automatically uses to calibrate its system clock. All access logs are timestamped accurately without NTP servers or RTC hardware.

### 2. Multi-Channel Access Control
* **NFC / RFID Reader:** Reads all standard ISO14443A physical cards (Mifare Classic, Ultralight, NTAG, keyfobs) as well as **mobile device NFC signals (smartphone-emulated NFC cards)** using a PN532 reader configured in UART High-Speed Utility (HSU) mode. This enables residents to unlock the gate by tapping their NFC-enabled mobile devices directly against the reader interface.
* **Physical Quick-Release:** A long-wire momentary physical exit button wired via GPIO interrupts. Uses external RC hardware filtering combined with software debounce and a 4-second lockout cooldown to prevent Electromagnetic Interference (EMI) from the lock relay coils.
* **Redundant Dual-Relay Controls:** Dual relays wired in parallel drive a 12V electromagnetic lock. If one relay contacts fail open or weld, the other ensures the gate remains secure and operational.

### 3. On-Demand Local Admin Console & Web Dashboard
* **Wi-Fi / BLE Coexistence:** ESP32 shares its single radio antenna between Wi-Fi and BLE. In idle mode, only BLE is active. Tapping the Master NFC card stops BLE and activates a secure local Wi-Fi Access Point (`SocietyLock-Admin`).
* **Embedded REST Web API:** A responsive HTML/JS/CSS dashboard is stored directly inside the flash memory (`PROGMEM`). Admins connect directly to the gate's AP and open a local dashboard in a web browser to manage cards, view logs, generate room access keys, and take system backups.
* **Auto-Timeout Sandbox:** The AP automatically shuts down and restarts the ESP32 (to restore BLE mode) after 5 minutes of inactivity or 1 minute after the last client disconnects.

### 4. Robust Offline Storage & Circular Logging
* **Thread-Safe Storage:** Uses ESP32 Non-Volatile Storage (NVS) through the `Preferences` API. Operations are synchronized using FreeRTOS mutexes to prevent collision between asynchronous Web Server requests and the main execution loop.
* **Circular Buffer Log:** Keeps a circular index of the last 200 entry/exit logs (room, access method, UID, timestamp) in NVS, protecting data against sudden power losses.

---

## 📊 System Topology & Wiring Diagram

The diagram below represents the hardware routing of the controller. The circuit schematic is saved as `circuit_diagram.png` in this repository.

![Security Lock Circuit Diagram](circuit_diagram.png)

```
Redundant Relays Configuration:
  - Relay 1 & 2 COM ────────→ 12V Power Supply (+)
  - Relay 1 & 2 NO (Parallel) → Electromagnetic Lock (+)
  - Electromagnetic Lock (-) ─→ 12V Power Supply (-)
```

---

## 🛠️ Hardware Specification List

| Component | Model/Spec | Communication | Role |
|-----------|------------|---------------|------|
| **Microcontroller** | ESP32 DevKit v1 | — | Core processor executing all control algorithms. |
| **NFC Reader** | PN532 | UART (HSU @ 115200) | Scans keyfobs/cards, verifies UID against NVS db. |
| **OLED Display** | 1.3" SH1106 OLED | I2C (0x3C) | Local status display (Lock state, admin feedback, lockouts). |
| **Relay System** | 2-Channel Relay Module | Digital GPIO (High/Low) | Switches 12V current to electromagnetic lock. |
| **Alert system** | Passive Piezo Buzzer | LEDC PWM (GPIO18) | Generates non-blocking custom musical warning/success tones. |
| **Exit Trigger** | Momentary Push Button | GPIO Interrupt | Local gate exit override (GPIO15, Pull-up). |

---

## 💻 Firmware Architecture

The code is organized into modular hardware abstraction files:

* `src/main.cpp`: Main execution loop, task scheduling, button interrupts, and system state machine.
* `src/ble_server.cpp`: BLE GATT Server, authentication verification, and client command processing.
* `src/nfc.cpp`: Polls the PN532 reader asynchronously, manages card enrollments, and handles brute-force lockout states.
* `src/storage.cpp`: Thread-safe NVS database wrapper implementing CRUD for rooms and RFID cards.
* `src/admin_panel.cpp`: Wi-Fi Access Point lifecycle manager, API routers, and JSON parser for backup/restore.
* `src/logger.cpp`: Access log coordinator with circular indexing and dynamic calibration logic.
* `src/display.cpp`: OLED graphics renderer implementing status icons, load bars, and text overlays.
* `src/web_ui.h`: Responsive HTML admin dashboard written in vanilla JS/CSS/HTML and embedded in program memory.

---

## 🔌 Compilation & Deployment

This project is built using the [PlatformIO Core](https://platformio.org/) CLI or VS Code Extension.

### Dependencies
All libraries are auto-fetched by PlatformIO:
* `olikraus/U8g2@^2.35.19` (OLED display driver)
* `ESP32Async/ESPAsyncWebServer` (Asynchronous HTTP server)
* `ESP32Async/AsyncTCP` (Asynchronous TCP layer)
* `bblanchon/ArduinoJson@^7.1.0` (JSON serializer/deserializer)

### Building and Flashing
1. Connect the ESP32 DevKit v1 via micro-USB.
2. Compile and upload using PlatformIO:
   ```bash
   # Compile project
   pio run
   
   # Flash firmware to board
   pio run -t upload
   
   # Launch Serial Monitor (115200 baud)
   pio device monitor
   ```

### First Boot Registration
1. On fresh boot, the OLED display will read: `"SocietyLock v1.0 — Register Master Card"`.
2. Tap any Mifare card. This card becomes the designated **Master Card**.
3. Once set, tap the Master Card once to boot up the local AP admin portal. Tap twice to enter NFC enrollment mode directly.

---

## 🔒 Security Posture

* **Brute-Force Lockout:** Exceeding 3 wrong NFC card taps or BLE HMAC attempts triggers a hardware lockout state for 60 seconds. Warning buzzer sound plays, and OLED displays lockout timer.
* **Slide-Window Authentication:** Protects BLE unlocking against sniff-and-replay attacks using unix timestamp difference calculation.
* **Offline Security Sandbox:** Since the gate lacks internet connectivity, it cannot be targeted by external remote network exploits. Physical wire tempering of the exit button line is mitigated by high-active trigger checking.
