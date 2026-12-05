# IoT-Based Smart Energy Monitoring System

Mini project (ECD481), Department of Electronics and Communication Engineering, Government Engineering College Palakkad.

An ESP32 reads a PZEM-004T v3 energy module with a CT, shows live values on an OLED, averages the readings over fixed time windows, and uploads one record per window to a Firebase Realtime Database. A web dashboard shows live values, history, analytics, alerts and cost.

![Block diagram](docs/images/block_diagram.png)

## Features
- Measures voltage, current, active power, energy, frequency and power factor
- Rejects invalid readings (voltage outside 100-300 V, frequency outside 45-65 Hz)
- Time-weighted averages, peak values and energy per clock-aligned window (60 s for testing, 900 s for 15 minutes)
- Stores both the module energy (1 Wh steps) and the energy from integrating power
- Pending record is kept and retried if WiFi drops
- Dashboard with six pages (Dashboard, Devices, History, Analytics, Alerts, Settings) and CSV export

## Hardware
| Part | Use |
|---|---|
| ESP32 DevKit | Microcontroller with WiFi |
| PZEM-004T v3 (100 A) with ring-type CT | Measures V, I, P, E, frequency, PF |
| 0.96" SSD1306 OLED (I2C) | Local display |
| Bulb and holder | Test load |

### Connections (low-voltage side)
| From | To |
|---|---|
| PZEM 5V | ESP32 VIN (5 V) |
| PZEM GND | ESP32 GND |
| PZEM TX | ESP32 GPIO16 (RX2) |
| PZEM RX | ESP32 GPIO17 (TX2) |
| OLED VCC / GND | ESP32 3V3 / GND |
| OLED SDA / SCL | ESP32 GPIO21 / GPIO22 |


![Block diagram](docs/images/diagram.jpg)

The PZEM TX line is a 5 V signal. A 1 kOhm + 2 kOhm resistor divider before GPIO16 is recommended for permanent use.

### Safety
The PZEM measures 230 V mains. Only the live wire passes through the CT ring, and the voltage terminals go across live and neutral. Wire it with the plug removed, keep all mains parts insulated and enclosed, and never place mains wires on the breadboard.

## Setup
1. Install the Arduino IDE with the ESP32 board package. Libraries: PZEM004Tv30 (Jakub Mandula), Adafruit SSD1306, Adafruit GFX.
2. Create a Firebase project with a Realtime Database.
3. Open `firmware/smart_energy_meter/smart_energy_meter.ino` and set `WIFI_SSID`, `WIFI_PASS`, `DB_URL` and `METER_ID`. Do not commit real credentials.
4. Upload to the ESP32 and open the Serial Monitor at 115200 baud.
5. Open `dashboard/index.html` in a browser and set your database address in Settings.

## Database structure
    /<METER_ID>/readings/<window end time>   one record per window
    /devices/<METER_ID>                      name and type shown on the dashboard

Each record has: `ts, duration, avg_power, peak_power, avg_current, peak_current, avg_voltage, energy_calc, energy_pzem, pf, samples`.

## Results
Tested with an incandescent bulb (about 99 W, 0.434 A, PF 1.00) and an LED bulb (about 7.8 W, 0.035 A). V x I matched the measured power, and the window energy matched P x t.

## Limitations and future work
- Database is in test mode; add authentication and security rules
- Add a resistor divider on the PZEM TX line and an insulated enclosure with a fuse for the mains side
- Forecasting and anomaly detection on the stored data
- Tests with inductive loads

## Team
Abhinav Krishna K, Anuja K, Athulyakrishna K, Ranjini M

## License
MIT
