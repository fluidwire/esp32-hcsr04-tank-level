# esp32-hcsr04-tank-level — measure water tank level with an HC-SR04 and publish to MQTT

Sample sketch for an [ESP32 dev board](https://fluidwire.com/) that measures the distance to a water surface with an **HC-SR04 ultrasonic sensor**, converts that distance into a calibrated **0–100% tank level**, and publishes it to MQTT as a JSON message every 30 seconds.

Pattern shown: turning a noisy distance sensor into a stable, meaningful level reading — a water-tank or flood-gauge node.

## What you need

- 1x ESP32 dev board
- 1x HC-SR04 ultrasonic distance sensor
- 2x resistors for a voltage divider on ECHO (e.g. 1kΩ + 2kΩ)
- MQTT broker
- WiFi network

## Wiring

The HC-SR04 is a **5V** sensor. Power it from 5V, but its ECHO pin idles at 5V and must be dropped to 3.3V before it touches the ESP32.

| HC-SR04 pin | ESP32 pin                    |
|-------------|------------------------------|
| VCC         | 5V (VIN)                     |
| GND         | GND                          |
| TRIG        | GPIO5                        |
| ECHO        | GPIO18 **via divider**       |

Voltage divider on ECHO: `ECHO ──[1kΩ]──┬──[2kΩ]── GND`, and tap the junction to **GPIO18**. That lands the 5V echo pulse at ~3.3V, safe for the ESP32. TRIG can be driven directly — a 3.3V pulse is enough to trigger the sensor.

## Required libraries

Install via Library Manager:

- **NewPing** by Tim Eckel
- **PubSubClient** by Nick O'Leary

## Calibrate your tank (do this once)

Mount the sensor at the top of the tank pointing straight down at the water, then:

1. Flash the sketch, open Serial Monitor at **115200 baud**, and watch the `dist_cm` value.
2. With the tank **empty**, note the distance sensor → bottom. That's `TANK_EMPTY_CM` (the larger number).
3. With the tank **full**, note the distance sensor → water surface. That's `TANK_FULL_CM` (the smaller number).
4. Put both numbers in `config.h`.

Because level is derived from distance, EMPTY is always the *larger* distance and FULL the *smaller* one. The mapping clamps to 0–100% so a slightly-off calibration never reports a negative or >100% level.

## Setup

1. Copy `config.h.example` → `config.h`. Fill in WiFi + MQTT + your tank calibration values.
2. Wire the sensor (mind the divider on ECHO).
3. Flash. Serial Monitor at **115200 baud**.

## Sample payload

```json
{"level_pct":73.4,"dist_cm":58,"uptime_s":120}
```

## Notes

- **Median filtering**: each measurement is a median of 7 pings (`ping_median`). Ultrasonic readings scatter badly on ripples, foam, and stray echoes off the tank walls — a median throws out the outliers far better than a plain average.
- **No-echo handling**: if nothing echoes back (surface out of range, or a wiring fault), the reading comes back as 0 and the sketch skips that publish instead of reporting a bogus level.
- **Mounting**: keep the sensor clear of the tank walls and any inlet splashing; angled walls near the beam are the most common source of false short readings.
- **Condensation**: in a humid closed tank the sensor face can fog. A short standoff tube or a splash guard keeps it reading cleanly.

## Security note

`config.h` holds your WiFi and MQTT credentials and is git-ignored — never commit it. Only `config.h.example` (with placeholder values) belongs in the repo. For anything beyond a demo broker, put the broker behind TLS and a username/password.

## License

MIT — see [LICENSE](LICENSE).

## Got stuck?

Drop by [fluidwire.com](https://fluidwire.com/) — happy to help.
