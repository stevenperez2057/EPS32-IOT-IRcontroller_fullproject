# ESP32 IoT Control — Project Report

## Objective

Build a local IoT prototype on an ESP32-WROOM-32. A phone browser controls a test LED, displays AM2302 readings, and replays an infrared command captured by the ESP32.

## Wiring

| Function | Connection |
| --- | --- |
| GPIO output | GPIO23 → 330 Ω → test LED anode. LED cathode → GND. |
| AM2302 | DATA → GPIO27, VDD → 3.3 V, GND → GND. Add a 4.7–5.1 kΩ pull-up from DATA to 3.3 V if the sensor lacks one. Verify the sensor pin labels. |
| TSOP38438 receiver | Pin 1 OUT → GPIO32, pin 2 GND → GND, pin 3 VS → 3.3 V. Place 100 nF across VS and GND close to the receiver. |
| TSAL4400 transmitter | 3.3 V → 100 Ω → LED anode. LED cathode → AO3400A drain. MOSFET source → GND. GPIO33 → 100 Ω → gate. Add 100 kΩ from gate to GND. |

Use a common ground for the ESP32 and the peripherals. GPIO23 starts low when the firmware initializes.

## Firmware behavior

- **Wi-Fi:** The ESP32 joins the local network as a station, prints its IP address, and starts the HTTP server. On Wi-Fi loss it stops the server and attempts to reconnect through the ESP32 Wi-Fi stack. Sensor sampling and IR capture continue locally.
- **Sensor:** The firmware samples the AM2302 every 2.5 seconds. The dashboard polls cached firmware readings and displays an unavailable state if the latest read fails.
- **Infrared:** IRremote decodes incoming frames. A valid NEC or NEC2 frame replaces the single saved command. The command is stored in RAM and is cleared on restart. The receiver is paused while the transmitter replays the command.
- **GPIO:** The dashboard sends a POST request for ON or OFF. The returned state represents the commanded output. Use the test LED or a meter to verify the physical output.

| HTTP method and path | Behavior |
| --- | --- |
| GET / | Open the dashboard |
| GET /status | Read output state, sensor readings, and saved IR metadata |
| POST /gpio/on | Set GPIO23 high |
| POST /gpio/off | Set GPIO23 low |
| POST /ir/send | Replay the captured command or return HTTP 409 if there is none |

## Bench verification

| Test | Pass condition | Status |
| --- | --- | --- |
| Build and flash | Arduino IDE compiles and uploads successfully | Pending |
| Wi-Fi | Serial Monitor prints an IP and the dashboard opens from a phone on the same LAN | Pending |
| GPIO | Test LED responds to both buttons and starts off after reset | Pending |
| AM2302 | Temperature and relative humidity appear. A missing sensor reports unavailable | Pending |
| IR capture | A tap on an NEC/NEC2 remote displays the address and command | Pending |
| IR replay | The target device responds to the captured command | Pending |
| Wi-Fi recovery | The dashboard becomes reachable again after the access point returns | Pending |

Validation status: package contents and dashboard JavaScript syntax checked. Arduino compilation and electrical testing require the target toolchain and board.

## Scope

The dashboard is unauthenticated and intended for a trusted local network. GPIO control is designed for the low-voltage LED test. IR replay supports NEC and NEC2. The ESP32 can report a transmission, while the target device response is the confirmation that it worked.

## References

- [Arduino-ESP32 Wi-Fi API](https://docs.espressif.com/projects/arduino-esp32/en/latest/api/wifi.html)
- [Arduino-IRremote](https://github.com/Arduino-IRremote/Arduino-IRremote)
- [Adafruit DHT library](https://github.com/adafruit/DHT-sensor-library)
- [Vishay TSAL4400 datasheet](https://www.vishay.com/docs/81006/tsal4400.pdf)
