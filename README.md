# ESP32-C6 / RK3506 Edge Control Node

A from-scratch ESP-IDF firmware for an ESP32-C6 edge node paired with an RK3506 host.

The current codebase does **not** depend on WLED or another application firmware framework. It uses ESP-IDF/FreeRTOS as the platform SDK and implements the product architecture, device drivers, services, protocol and failure handling in this repository.

## Hardware

| Function | Pin / interface |
|---|---|
| MCU | ESP32-C6 |
| DHT22 DATA | GPIO10 |
| WS2812 RGB DATA | GPIO8 |
| Network | Wi-Fi STA |
| Host link | MQTT to RK3506 |
| Flash layouts | 4 MB / 8 MB dual-OTA |

## Architecture

```text
RK3506
  |
  | MQTT QoS 1
  v
Broker
  |
  v
+---------------- ESP32-C6 ----------------+
| Wi-Fi manager                             |
| MQTT service + fragmented RX protection  |
| Protocol parser + command ACK/dedup       |
| Device state (mutex protected)            |
| DHT22 task        WS2812/RMT driver       |
| OTA service       NVS config              |
| Health supervisor + Task WDT              |
| UART provisioning console                 |
+-------------------------------------------+
```

## Implemented capabilities

- ESP-IDF + FreeRTOS application architecture.
- Wi-Fi station lifecycle with bounded reconnect backoff.
- MQTT client with retained availability/LWT, QoS 1 commands, telemetry/state topics and reconnect resubscription.
- Fragment-aware MQTT receive assembly with explicit payload/topic bounds.
- JSON command protocol with `id`, execution ACK and duplicate-command rejection.
- DHT22 driver implemented directly from the wire timing protocol, checksum validation and range validation.
- DHT22 retry/offline policy and stale-safe telemetry (`null` values when invalid).
- WS2812 driver implemented with ESP32-C6 RMT symbols.
- Mutex-protected device state shared by sensor, MQTT and control code.
- HTTPS OTA queue using ESP-IDF OTA APIs and the certificate bundle.
- NVS-backed Wi-Fi/MQTT configuration.
- UART console for provisioning.
- Software heartbeat supervisor plus ESP-IDF Task WDT subscription.
- Dedicated 4 MB and 8 MB dual-OTA partition layouts.
- GitHub Actions builds both flash variants and uploads firmware artifacts with SHA-256 hashes.

## MQTT contract

Default base topic:

```text
esp32c6/sensor
```

### Device -> RK3506

| Topic | QoS | Retained | Purpose |
|---|---:|---:|---|
| `<base>/availability` | 1 | yes | `online` / broker LWT `offline` |
| `<base>/telemetry` | 1 | no | DHT22 telemetry |
| `<base>/state` | 1 | yes | Reported device state |
| `<base>/ack` | 1 | no | Command execution ACK |

Telemetry:

```json
{"temperature":25.60,"humidity":48.00,"valid":true,"age_ms":20}
```

Invalid/offline sensor telemetry never reuses the old value as current data:

```json
{"temperature":null,"humidity":null,"valid":false,"age_ms":300000}
```

### RK3506 -> Device

Topic:

```text
<base>/command
```

Set LED:

```json
{"id":1001,"type":"set_led","r":255,"g":0,"b":32,"brightness":128}
```

Power:

```json
{"id":1002,"type":"set_power","on":false}
```

HTTPS OTA:

```json
{"id":1003,"type":"ota","url":"https://example.com/firmware.bin"}
```

ACK:

```json
{"id":1001,"status":"ok","detail":"ok"}
```

A repeated non-zero command `id` is not executed twice; it returns `duplicate`.

## Build

Install ESP-IDF 5.4.x, then:

```bash
idf.py -D IDF_TARGET=esp32c6 \
  -D SDKCONFIG_DEFAULTS="sdkconfig.defaults;sdkconfig.4mb.defaults" \
  build
```

For 8 MB:

```bash
idf.py -D IDF_TARGET=esp32c6 \
  -D SDKCONFIG_DEFAULTS="sdkconfig.defaults;sdkconfig.8mb.defaults" \
  build
```

Flash:

```bash
idf.py -p <PORT> flash monitor
```

## Provisioning

Defaults can be set with:

```bash
idf.py menuconfig
```

or from the UART console:

```text
set wifi <ssid> <password>
set mqtt <uri> <base_topic> [username] [password]
show
reboot
```

Configuration is persisted in NVS.

## Reliability model

- Wi-Fi reconnect uses bounded exponential backoff.
- MQTT reconnect is asynchronous through ESP-MQTT.
- MQTT fragmented input is assembled only after validating `offset + len <= total`.
- Commands use an application-level `id` and ACK.
- Repeated command IDs are rejected as duplicates.
- DHT22 checksum and physical range are validated.
- After repeated sensor failures the node publishes `valid:false`.
- Health heartbeats detect stuck critical services and force a restart.
- Task WDT remains enabled as a second scheduler-liveness layer.
- OTA uses two application partitions.

## Security

The firmware supports both `mqtt://` and `mqtts://`. For `mqtts://`, the ESP-IDF CA certificate bundle is attached automatically. Production deployments should use unique device credentials and broker ACLs.

OTA commands only accept `https://` URLs.

## Documentation

- [Architecture](docs/ARCHITECTURE.md)
- [MQTT protocol](docs/MQTT_PROTOCOL.md)
- [Test plan](docs/TEST_PLAN.md)
- [Engineering decisions](docs/ENGINEERING_DECISIONS.md)

## License

MIT. See [LICENSE](LICENSE).
