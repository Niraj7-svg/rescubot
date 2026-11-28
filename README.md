# 🤖 RescueBot

> 📱 Drive the robot from your phone · 🌡️ Read sensors · 📡 Send readings to AWS

![ESP32](https://img.shields.io/badge/Board-ESP32-00979D?logo=espressif&logoColor=white)
![Arduino](https://img.shields.io/badge/Framework-Arduino-00979D?logo=arduino&logoColor=white)
![Sensors](https://img.shields.io/badge/Sensors-DHT11%20%7C%20GPS%20%7C%20MQ--3-orange)

RescueBot is an **ESP32-powered phone-controlled rover**. Connect the ESP32 to a 2.4 GHz phone hotspot, open its local address in a browser, and use the on-screen controls. The robot also shows sensor readings and periodically posts them to a configured AWS endpoint.

## ✨ Features

- 🎮 Phone-friendly browser controller
- 🛑 Stops the motors if control commands stop arriving
- 📏 Ultrasonic distance, 🌡️ temperature, 💧 humidity, and 🧪 gas readings
- 🛰️ GPS position and satellite status
- ☁️ Periodic JSON uploads to AWS
- 📊 Live status dashboard hosted by the ESP32

## 🧩 Hardware

| Part | ESP32 connection |
|---|---|
| DHT11 data | GPIO 14 |
| Ultrasonic trigger | GPIO 5 |
| Ultrasonic echo | GPIO 18 **through a voltage divider** |
| GPS module TX → ESP32 RX | GPIO 16 |
| GPS module RX ← ESP32 TX | GPIO 17 |
| MQ-3 analog output | GPIO 34 |
| L298N motor inputs | IN1: GPIO 25 · IN2: GPIO 26 · IN3: GPIO 27 · IN4: GPIO 33 |

⚡ **Power and wiring:** Use a suitable motor supply and connect grounds as required by your motor driver setup. ESP32 GPIO pins are **not 5 V tolerant**; make sure sensor outputs, especially ultrasonic echo and MQ-3 analog output, stay within the ESP32's safe input voltage.

## 🔌 Wiring overview

```mermaid
flowchart LR
    P[📱 Phone hotspot] <--> E[🤖 ESP32]
    E --> D[🌡️ DHT11]
    E --> U[📏 Ultrasonic sensor]
    E --> G[🛰️ GPS module]
    E --> M[🧪 MQ-3]
    E --> L[⚙️ L298N driver]
    L --> W[🛞 Motors]
    E -->|HTTPS JSON| A[☁️ AWS API]
    P -->|Browser dashboard| E
```

## 🚀 Getting started

1. Install the **ESP32 board support** by Espressif in Arduino IDE.
2. Install these libraries:
   - **DHT sensor library** by Adafruit
   - **Adafruit Unified Sensor**
   - **TinyGPSPlus**
   - **ArduinoJson** (version 7)
3. Configure the Wi-Fi and AWS settings in the sketch. Use your own hotspot credentials and endpoint; **do not publish real passwords or API keys**.
4. Select **ESP32 Dev Module**, connect the board, then compile and upload.
5. Open Serial Monitor at **115200 baud**. Join the same hotspot on your phone and open the controller address printed by the ESP32.

📝 Arduino sketches normally need a folder name matching the main `.ino` file. If Arduino IDE asks for this, place `esp32.ino` in a folder named `esp32`.

## 🎮 Controls

| Button | Action |
|---|---|
| ▲ | Forward |
| ▼ | Backward |
| ◀ | Left |
| ▶ | Right |
| ■ / STOP | Stop |

The browser sends movement commands while a direction is held. The ESP32 automatically stops if it has not received a command for **500 ms**.

## 📟 Dashboard and data

- Open `/` for the controller and live dashboard.
- `/cmd?c=F` sends a movement command (`F`, `B`, `L`, `R`, or `S`).
- `/data` returns the latest sensor, GPS, motor, and AWS status as JSON.
- Sensor readings refresh about once per second; AWS uploads are attempted about every five seconds.

📦 Uploaded readings include the device ID, temperature, humidity, distance, gas value, GPS fix, and—when available—coordinates and satellite count.

## 🛠️ Troubleshooting

- **Can't connect to Wi-Fi?** Check the SSID/password and use a **2.4 GHz** hotspot.
- **Dashboard won't load?** Make sure your phone is on the same hotspot and use the IP printed in Serial Monitor.
- **No GPS fix?** Check the TX/RX crossover, baud rate, antenna view of the sky, and GPS power.
- **AWS status is an error?** Check the configured URL, API key, route, and backend logs.
- **Unexpected distance values?** Check the echo voltage divider and sensor wiring.

🔐 **Security note:** The sketch currently disables TLS certificate verification for its HTTPS request. This is convenient for testing, but should be replaced with certificate validation before relying on the connection for sensitive data.
