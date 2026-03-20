# 💧 ESP32-Based Smart Irrigation System

Automated drip irrigation system for smallholder farmers in NTT, Indonesia. Features ESP32 + RTC scheduling, relay control, I2C LCD, and a responsive web dashboard — deployed as part of a community service project.

---

## 📸 Preview

> *(Add photo of the deployed hardware here)*

---

## ✨ Features

- ⏰ **Dual Auto-Schedule** — Set two daily watering times (e.g. morning & afternoon) via web dashboard
- 🖐️ **Manual Override** — Turn pump on/off anytime with custom duration from the web UI
- 📟 **I2C LCD Display** — Real-time clock, pump status, and mode indicator on a 20×4 LCD
- 🌐 **Web Dashboard** — Mobile-friendly UI accessible via WiFi Access Point (no internet needed)
- 🕐 **RTC DS3231** — Accurate timekeeping even when powered off; syncable via web UI
- 💾 **LittleFS** — Serves static assets (logo, background) from ESP32 flash storage

---

## 🛠️ Hardware

| Component | Description |
|---|---|
| ESP32 DevKit | Main microcontroller |
| DS3231 RTC Module | Real-time clock |
| 20×4 I2C LCD | Display (address 0x27) |
| Relay Module | Controls water pump |
| Water Pump | DC pump for drip irrigation |
| Power Supply | 5V/12V depending on pump |

---

## 📁 Project Structure

```
esp32-based-smart-irrigation/
├── src/
│   └── IrigasiTetes/
│       └── IrigasiTetes.ino    # Main sketch
├── hardware/
│   └── wiring_pictural.png     # Wiring diagram
├── assets/
│   ├── logo.png                # Project logo (LittleFS)
│   └── bg.jpg                  # Background image (LittleFS)
└── README.md
```

---

## ⚙️ Pin Configuration

| Pin | Function |
|---|---|
| GPIO 4 | Relay control |
| GPIO 21 | I2C SDA (LCD + RTC) |
| GPIO 22 | I2C SCL (LCD + RTC) |

---

## 🚀 Getting Started

### Requirements

- Arduino IDE 2.x
- ESP32 Board Package
- Libraries:
  - `RTClib`
  - `LiquidCrystal_I2C`
  - `LittleFS` (built-in ESP32)

### Upload Steps

1. **Clone this repository**
   ```bash
   git clone https://github.com/migel-new/esp32-based-smart-irrigation.git
   ```

2. **Open sketch**
   ```
   src/IrigasiTetes/IrigasiTetes.ino
   ```

3. **Upload filesystem (LittleFS)**
   - Copy `assets/logo.png` and `assets/bg.jpg` into the `data/` folder inside the sketch folder
   - Use **ESP32 LittleFS Data Upload** plugin to upload

4. **Upload sketch**
   - Select your ESP32 board and COM port
   - Click Upload

5. **Connect to WiFi AP**
   - SSID: `IRIGASI TETES`
   - Password: `12345678`
   - Open browser: `http://192.168.4.1`

---

## 🌐 Web Dashboard

| Endpoint | Method | Description |
|---|---|---|
| `/` | GET | Main dashboard UI |
| `/status` | GET | JSON: pump state, schedule, countdown |
| `/on?durasi=N` | GET | Turn pump ON for N minutes |
| `/off` | GET | Turn pump OFF |
| `/jadwal` | GET | Update auto-schedule |
| `/setwaktu` | GET | Sync RTC time |

---

## 📷 Wiring Diagram

![Wiring Diagram](hardware/wiring_diagram.png)

---

## 📄 License

This project is open source and available under the [MIT License](LICENSE).

---

> Built with ❤️ for the farming community of Desa Oeltua, NTT, Indonesia.