# ESP32-C6 / RK3506 MQTT Control Node

This repository contains a project-specific ESP32-C6 firmware used as the
near-device control node for an RK3506 host. The ESP32-C6 connects a DHT22
temperature/humidity sensor and one onboard WS2812-class addressable RGB pixel,
then exchanges telemetry, availability and LED control messages with the
RK3506 through MQTT.

## Hardware mapping

| Function | Connection |
| --- | --- |
| Onboard addressable RGB pixel data | GPIO8 |
| DHT22 DATA | GPIO10 |
| DHT22 supply | 3.3 V |
| DHT22 ground | ESP32-C6 GND |
| MQTT broker | `192.168.5.10:1883` |

The hardware project confirms that the onboard EGB-LED is a WS2812-class
digital pixel, GPIO8 is safe during boot/reset/download, and the sensor and
LED electrical conditions meet the target-board requirements.

## Build

The project uses PlatformIO and the Arduino framework on ESP32-C6. Install the
Node.js dependencies, build the web assets, and copy the tracked sample
override into the local filename:

```text
npm ci
npm run build
copy platformio_override.ini.sample platformio_override.ini
pio run -e rk3506_c6_4MB
```

For an 8 MB target, build `rk3506_c6_8MB`. The local override is ignored by
Git so machine-specific settings are not committed.

## MQTT interface

The current deployment uses MQTT keepalive 60 seconds and the base topic
`esp32c6/sensor`. The main structured telemetry topic is:

```json
{"temperature":25.60,"humidity":48.00,"valid":true}
```

published on `esp32c6/sensor/dht`. The DHT status is retained on
`esp32c6/sensor/dht/status` with `online` or `offline`. Existing LED control
topics remain available through the device topic, including `/g`, `/c` and
`/api`; the detailed contract is documented in
[`RK3506_MQTT.md`](RK3506_MQTT.md).

The current firmware publishes and subscribes with QoS 0. The RK3506-side
client uses QoS 1 for its publish path, but the project does not claim
application-level command ACK, sequence numbers, deduplication or exactly-once
execution. MQTT TLS is not configured in the current deployment, so the broker
should remain on the trusted project network with suitable ACLs and isolation.

## Software architecture

The application uses the Arduino `setup()`/`loop()` lifecycle. Wi-Fi, TCP/IP
and asynchronous MQTT processing use framework/library FreeRTOS tasks. The
project does not add a separate business FreeRTOS task; the DHT user module is
scheduled from the main loop using non-blocking sensor measurement logic.

The firmware retains the framework's JSON/HTTP configuration, LED effects,
filesystem, OTA and recovery facilities, while the project-specific work is
the ESP32-C6 build profile, DHT22 integration, MQTT telemetry/control contract,
input-boundary checks, sensor recovery and validation.

## Documentation

- [`AI_INTERVIEW_FINAL_PROJECT_DOCUMENT.md`](AI_INTERVIEW_FINAL_PROJECT_DOCUMENT.md)
  — complete technical document for interview preparation and project knowledge.
- [`AI_INTERVIEW_PERSONAL_CASE_STUDY.md`](AI_INTERVIEW_PERSONAL_CASE_STUDY.md)
  — first-person project explanation.
- [`AI_INTERVIEW_PROJECT_TECHNICAL_DOC.md`](AI_INTERVIEW_PROJECT_TECHNICAL_DOC.md)
  — detailed architecture and interview Q&A.
- [`RK3506_C6_HIL_TEST_PLAN.md`](RK3506_C6_HIL_TEST_PLAN.md)
  — hardware-in-the-loop and reliability test plan.
- [`RK3506_C6_HARDWARE_ASSUMPTIONS.md`](RK3506_C6_HARDWARE_ASSUMPTIONS.md)
  — confirmed hardware mapping and evidence boundaries.

All functional tests reported by the project owner—C6 build, flashing, boot,
DHT22, GPIO8 LED, MQTT, OTA, recovery, watchdog test build and long-running
stability—completed normally. Raw logs and quantitative performance metrics
should still be archived separately before a production release.

## Attribution and license

This is a project-specific adaptation built on an upstream open-source
addressable-LED firmware framework and its dependencies. Upstream license and
attribution files are retained in this repository; the project-specific
integration and documentation are maintained here. See [`LICENSE`](LICENSE)
for the applicable license terms.
