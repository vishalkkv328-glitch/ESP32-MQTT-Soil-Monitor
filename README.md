# Network-connected soil moisture monitor

An ESP32 reads soil moisture every 5 s and publishes it over MQTT. Readings are buffered while offline and sent when the network returns.

## Run in the Wokwi simulator (no hardware)
1. Create a new ESP32 (Arduino) project at wokwi.com.
2. Replace `sketch.ino` and `diagram.json` with these files. Add the `PubSubClient` library in the Library Manager.
3. Start the simulation. The potentiometer stands in for the moisture sensor.

## Record the data
    pip install "paho-mqtt>=2.0"
    python logger.py

## Test offline buffering
1. Let a few readings arrive.
2. Type `o` in the Serial Monitor and send. Wait about 60 s; `buffered` goes up.
3. Type `n`. The board reconnects and sends the backlog, oldest first. In `data.csv`, `seq` has no gaps and `age_s` is large for buffered rows.

## Real hardware
Sensor analog output to GPIO34, VCC to 3V3, GND to GND. Set your WiFi name and password, and calibrate `DRY_RAW` and `WET_RAW`.

## Design decisions
- **ESP32** because it has built-in WiFi.
- **Reconnect:** WiFi is retried every 10 s; MQTT retries with backoff from 1 s up to 30 s.
- **Confirmed delivery:** a reading leaves the buffer only after the broker echoes it back. Unconfirmed ones are resent; the logger removes duplicates.
- **Buffer:** 200 readings in RAM (about 16 minutes). When full, the oldest is dropped and counted.

## Limitations
- The buffer is lost on reset or power cut.
- The public broker has no authentication, so anyone can read the topic.
- The `o` command simulates an outage; it is not a real router failure.

## Evidence
Add `data.csv` and screenshots of the offline test here after running it.
## Task 04 - Complete IoT System

### Project
ESP32 Soil Moisture Monitoring using MQTT and Adafruit IO.

### System Flow
ESP32 → Soil Moisture Sensor → WiFi → MQTT → Adafruit IO Dashboard.

### Dashboard
- Soil Moisture Gauge
- Soil Moisture History Graph

### Reliability
- WiFi reconnection
- MQTT reconnection
- Offline data buffering

### Power
ESP32 powered through USB or regulated power supply.
