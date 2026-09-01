# ESP32-C6 / RK3506 Edge Control Node

A standalone ESP-IDF/FreeRTOS firmware for an ESP32-C6 edge node paired with an RK3506 host.

The current application code does **not** depend on WLED or another application firmware framework. ESP-IDF/FreeRTOS provides the platform SDK and protocol stacks; this repository implements the product architecture, device-facing drivers, application protocol, state management, failure handling and OTA policy.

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
| OTA validation + rollback service         |
| NVS config/result persistence             |
| Health supervisor + Task WDT              |
| UART provisioning console                 |
+-------------------------------------------+
```

## Implemented capabilities

- ESP-IDF + FreeRTOS application architecture.
- Wi-Fi station lifecycle with bounded reconnect backoff.
- MQTT client with retained availability/LWT, QoS 1 commands, telemetry/state topics and reconnect resubscription.
- Fragment-aware MQTT receive assembly with explicit payload/topic bounds.
- JSON command protocol with `id`, execution ACK and simple duplicate-command rejection.
- DHT22 driver implemented directly from the wire timing protocol, checksum validation and range validation.
- DHT22 retry/offline policy and stale-safe telemetry (`null` values when invalid).
- WS2812 driver implemented with ESP32-C6 RMT symbols.
- Mutex-protected device state shared by sensor, MQTT and control code.
- HTTPS OTA with manifest version/size/SHA-256 validation, image descriptor validation, downgrade rejection and dual-partition boot rollback.
- OTA boot confirmation after a local critical-task heartbeat self-test window.
- Persistent OTA final-result reporting after reboot/reconnect.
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
| `<base>/ack` | 1 | no | Command-handler ACK |
| `<base>/ota/status` | 1 | yes | OTA lifecycle/final result |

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

HTTPS OTA manifest:

```json
{
  "id":1003,
  "type":"ota",
  "url":"https://example.com/esp32c6.bin",
  "version":"1.2.0",
  "size":758000,
  "sha256":"0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef"
}
```

The `size` and `sha256` values refer to the exact application `.bin` file delivered by the URL. The image's embedded ESP-IDF app version must equal `version`, and the requested semantic version must be newer than the running image.

Command ACK example:

```json
{"id":1003,"status":"ok","detail":"ota_queued"}
```

OTA lifecycle example:

```json
{"id":1003,"status":"downloading","detail":"writing_flash","progress":40,"version":"1.2.0"}
{"id":1003,"status":"verifying","detail":"sha256","progress":99,"version":"1.2.0"}
{"id":1003,"status":"rebooting","detail":"image_verified","progress":100,"version":"1.2.0"}
{"id":1003,"status":"success","detail":"boot_validated","progress":100,"version":"1.2.0"}
```

A repeated non-zero command `id` is not executed twice when it matches the last completed ID; it returns `duplicate`. This is deliberately a lightweight sequential-command safeguard, not a persistent exactly-once transaction ledger.

## OTA reliability flow

```text
RK3506 manifest
   |
   v
HTTPS/TLS connection
   |
   v
read image descriptor -> version match/newer check
   |
   v
stream to inactive OTA partition
   |
   v
size check + read-back SHA-256 check
   |
   v
ESP-IDF image validation / set boot partition
   |
   v
persist pending command metadata -> reboot
   |
   v
ESP_OTA_IMG_PENDING_VERIFY
   |
   v
5 s local task-health self-test
   |                      |
 healthy                  failure/reset
   |                      |
mark app valid            bootloader rollback
   |                      |
   +------ final OTA status persisted/reported ------+
```

`CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE=y` is enabled. A newly booted OTA image remains pending until local critical services start and the sensor/main heartbeat channels remain fresh through the self-test window. Startup failure can explicitly request rollback; a reset before validation lets the bootloader rollback policy protect the previous image.

Network reachability is not used as the final health criterion after service initialization, so an AP/broker outage does not by itself make a locally healthy firmware roll back.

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

Defaults can be set with `idf.py menuconfig`, or from the UART console:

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
- MQTT fragmented input is assembled only after offset/length/total validation.
- Commands use an application-level `id` and ACK.
- DHT22 checksum and physical range are validated.
- After repeated sensor failures the node publishes `valid:false`.
- Health heartbeats detect stuck critical services and force a restart.
- Task WDT remains enabled as a scheduler-liveness layer.
- OTA uses two application partitions, manifest integrity checks and boot validation/rollback.

## Security boundary

The firmware supports `mqtt://` and `mqtts://`; `mqtts://` uses the ESP-IDF CA certificate bundle. OTA commands only accept `https://` URLs and the downloaded application binary must match the supplied SHA-256 digest.

This repository does **not** ship production signing private keys and does not automatically burn eFuses. Hardware-rooted Secure Boot, Flash Encryption and eFuse secure-version anti-rollback require a device provisioning process. ESP-IDF image validation will enforce signed-image validation when Secure Boot is configured for the deployed device.

Production deployments should also use unique device credentials and broker ACLs.

## Documentation

- [Architecture](docs/ARCHITECTURE.md)
- [MQTT protocol](docs/MQTT_PROTOCOL.md)
- [Test plan](docs/TEST_PLAN.md)
- [Engineering decisions](docs/ENGINEERING_DECISIONS.md)

## License

MIT. See [LICENSE](LICENSE).
