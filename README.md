# 🤖 RescueBot

> 📱 Drive the robot from your phone · 🌡️ Read sensors · 📡 Send readings to AWS

![ESP32](https://img.shields.io/badge/Board-ESP32-00979D?logo=espressif&logoColor=white)
![Arduino](https://img.shields.io/badge/Framework-Arduino-00979D?logo=arduino&logoColor=white)
![Sensors](https://img.shields.io/badge/Sensors-DHT11%20%7C%20GPS%20%7C%20MQ--3-orange)

RescueBot is an **ESP32-powered phone-controlled rover**. Connect the ESP32 to a 2.4 GHz phone hotspot, open its local address in a browser, and use the on-screen controls. We built a live dashboard into the ESP32 sketch, and the ESP32 periodically sends sensor readings to an AWS API Gateway endpoint.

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

## 📟 Dashboards

**Local ESP32 controller:** The sketch contains a web page served directly by the ESP32. Open its local IP address on a phone connected to the same hotspot to use the driving controls and see distance, temperature, humidity, gas, GPS, and the latest AWS HTTP status.

**AWS-hosted live dashboard:** [Open the RescueBot dashboard](https://d8egmdpkuitf6.cloudfront.net/). This CloudFront site presents sensor data delivered through the AWS side of the project.

![Screenshot of the AWS-hosted RescueBot live dashboard showing sensor readings and GPS status](assets/rescuebot-dashboard.png)

The local page refreshes its readings from the ESP32's `/data` route about once per second. It sends movement commands to `/cmd?c=F` (`F`, `B`, `L`, `R`, or `S`) while you hold a control. If commands stop arriving for 500 ms, the ESP32 stops the motors.

## ☁️ AWS data upload

The sketch sends sensor data from the ESP32 to the configured **AWS API Gateway HTTPS endpoint**. It attempts an upload about every five seconds, using an HTTP `POST` with a JSON body. When configured, the API key is sent in the `x-api-key` header.

Example payload shape:

```json
{
  "device_id": "your-device-id",
  "temperature": 24.5,
  "humidity": 60,
  "distance": 32.1,
  "gas_value": 1200,
  "gps_fix": true,
  "latitude": -33.8688,
  "longitude": 151.2093,
  "satellites": 8
}
```

Unavailable sensor or GPS readings are sent as `null`. The dashboard displays the latest HTTP result from the upload attempt. **This project contains the ESP32 client and local dashboard; it does not create or configure the AWS API, Lambda function, database, or cloud dashboard.** Those AWS services must be set up separately to receive and use the readings. Configure your own endpoint and API key, and do not commit real credentials.

🔐 The sketch currently disables TLS certificate verification for its HTTPS request. This is convenient for testing, but should be replaced with certificate validation before relying on the connection for sensitive data.

## 📡 Local routes

- Open `/` for the controller and live dashboard.
- `/cmd?c=F` sends a movement command (`F`, `B`, `L`, `R`, or `S`).
- `/data` returns the latest sensor, GPS, motor, and AWS status as JSON.
- Sensor readings refresh about once per second; AWS uploads are attempted about every five seconds.

## 🛠️ Troubleshooting

- **Can't connect to Wi-Fi?** Check the SSID/password and use a **2.4 GHz** hotspot.
- **Dashboard won't load?** Make sure your phone is on the same hotspot and use the IP printed in Serial Monitor.
- **No GPS fix?** Check the TX/RX crossover, baud rate, antenna view of the sky, and GPS power.
- **AWS status is an error?** Check the configured URL, API key, route, and backend logs.
- **Unexpected distance values?** Check the echo voltage divider and sensor wiring.

