# RK3506 MQTT control-node protocol v1.0

Status: draft for integration review. This document defines the current
ESP32-C6 wire contract; it does not claim that RK3506 end-to-end testing has
already been completed.

This build treats the ESP32-C6 as an MQTT node controlled by an RK3506. It
uses the firmware's existing MQTT transport, so the MQTT broker address is
set at runtime in the device's MQTT configuration. No RK3506 IP address is
hard-coded in the firmware.

## RK3506 deployment profile

| Item | Current project value |
|---|---|
| Broker | `192.168.5.10` |
| MQTT port | `1883` |
| Keepalive | `60 s` |
| Base/device topic | `esp32c6/sensor` |
| Combined sensor JSON topic | `esp32c6/sensor/dht` |
| RK3506 application publish QoS | `1` |
| Authentication | Username/password supported; current default values are empty |
| TLS | Not configured in the current firmware |

The ESP32 connection sequence is: allocate and initialize the MQTT client,
configure server and client identity, set username/password when non-empty,
configure the LWT and keepalive, then start the connection. The RK3506 acts as
an MQTT client and connects to the same Broker; the Broker's switch, gateway,
subnet and physical deployment location are not represented in this firmware
repository.

```text
RK3506 MQTT client
       │ MQTT TCP
       ▼
192.168.5.10:1883 Broker
       │
       └── esp32c6/sensor
             └── dht   (numeric JSON telemetry)
```

## Hardware assumed by this build

| Function | ESP32-C6 pin |
| --- | ---: |
| Onboard addressable RGB LED data | GPIO8 |
| DHT22 DATA | GPIO10 |
| DHT22 VCC | 3.3 V |
| DHT22 GND | GND |

GPIO10 is the confirmed physical DHT22 DATA connection in the current project.
A bare DHT22 needs a 4.7 kOhm-10 kOhm pull-up from DATA to 3.3 V; the project
has confirmed that the sensor power, pull-up and common ground meet the current
electrical requirements. The onboard EGB-LED is confirmed to be a WS2812-class
addressable pixel on GPIO8, so the analog RGB path is not part of this build.

## Protocol rules

- Transport: MQTT over the deployment network; current deployment uses port
  1883. The RK3506 application publish path uses QoS 1. The ESP32 firmware in
  this repository currently calls its own publish/subscribe APIs with QoS 0;
  these are two different client-side paths and must not be conflated.
- Device topic: the current deployment uses `esp32c6/sensor`; keep the topic
  within the firmware compatibility limit of 32 characters.
- Payload encoding: UTF-8 text. Temperature and humidity use Celsius and
  relative-humidity percent, formatted with two decimal places.
- The combined sensor message uses JSON numeric fields, not quoted strings.
  `temperature` and `humidity` are required numbers; `valid` is an optional
  boolean and defaults to true in the RK3506 parser.
- QoS 1 only provides MQTT delivery acknowledgement and possible transport
  retransmission; it does not provide an application command ID, execution
  ACK, sequence number, deduplication table or exactly-once business effect.
  The current v1 command path has none of those application mechanisms.
- RK3506 should publish LED commands only to the documented control topics
  (`<deviceTopic>`, `/col` or `/api`). It should not publish sensor JSON to the
  device root topic, because the ESP32 command parser treats that topic as a
  brightness/ON/OFF command. Sensor JSON is published by the ESP32 on
  `<deviceTopic>/dht` and consumed by RK3506.
- The RK3506 client displays MQTT offline when the connection state drops and
  can detect an explicit `valid:false`. It currently does not apply a
  timestamp/TTL rule: after a disconnect or long gap it may still display the
  last valid sample while the connection indicator is abnormal. Received
  samples still flow into Web state and SQLite records. Adding `last_update`
  and a stale timeout is a future improvement.
- In the current RK3506 source, `g_latest_temp` and `g_latest_humi` store the
  last sample, `g_latest_valid` reflects the message's `valid` field,
  `g_new_data` only indicates that the UI has a refresh pending, and
  `mqtt_client_is_connected()` reports transport state. SQLite `timestamp`
  records database-write time for history; it is not a real-time TTL clock.
- The RK3506 reconnect policy is asynchronous with retry delays of 5 s, 10 s,
  30 s and 60 s. There is no evidence of a persistent business-command queue,
  automatic replay of unfinished control state or application-level duplicate
  suppression after reconnect.
- The default Modbus/CAN test-control functions are disabled and are not part
  of the claimed closed-loop control path.
- Security: the current client does not provide TLS configuration. For a
  release network, use a private VLAN or equivalent isolation plus Broker ACLs;
  TLS/certificate support remains a release blocker if the network is not
  trusted.

## MQTT topics

Set the device **Device Topic** to `esp32c6/sensor` for the current RK3506
deployment. The topics below then use that value as `<deviceTopic>`.

### ESP32-C6 -> RK3506

| Topic | Payload | Meaning |
| --- | --- | --- |
| `<deviceTopic>/dht/temperature` | number | DHT22 temperature in Celsius |
| `<deviceTopic>/dht/humidity` | number | DHT22 relative humidity in percent |
| `<deviceTopic>/dht/status` | `online` / `offline` | Retained DHT sensor availability |
| `<deviceTopic>/dht` | `{"temperature":25.60,"humidity":48.00,"valid":true}` | Combined numeric JSON for RK3506 |
| `<deviceTopic>/g` | number 0-255 | LED brightness |
| `<deviceTopic>/c` | `#RRGGBB` | LED primary color |
| `<deviceTopic>/status` | `online` / `offline` | MQTT availability (LWT) |
| `<deviceTopic>/v` | XML | Full node state, published on state changes |

The combined JSON message is the primary RK3506 telemetry interface. The two
component topics remain available for compatibility. Values are published
after boot and then at the configured measurement interval (60 seconds by
default). If the sensor fails for ten measurement intervals, the node
publishes JSON with `valid:false`, retained `offline` status, and retries every
five minutes in the RK3506 build. After recovery it publishes numeric JSON with
`valid:true`, `online`, and the latest values. The node publishes LED state when
it changes and when MQTT reconnects.

### RK3506 -> ESP32-C6

The RK3506 can control the onboard RGB LED using the standard node MQTT API:

| Topic | Example payload | Meaning |
| --- | --- | --- |
| `<deviceTopic>` | `ON`, `OFF`, `TOGGLE`, or `0`-`255` | Power/brightness |
| `<deviceTopic>/col` | `#00FF00` | Set RGB color |
| `<deviceTopic>/api` | `{"on":true,"bri":128,"seg":[{"col":[[255,0,0]]}]}` | JSON LED control |

The `/api` topic is the recommended interface for RK3506 software because it
can set power, brightness, color, effects, and segments in one message.

### State and failure semantics

| Situation | Expected behavior | RK3506 handling |
| --- | --- | --- |
| Device connects | `<deviceTopic>/status=online` retained | Mark node available |
| MQTT connection drops | Broker LWT publishes `<deviceTopic>/status=offline` | Mark node unavailable |
| DHT read succeeds | Temperature, humidity, then `/dht/status=online` | Update values and sample time |
| DHT read fails for ten intervals | JSON `valid:false`, retained `/dht/status=offline`; firmware retries every five minutes | Mark sensor invalid; current client may retain the last value until a future TTL feature is added |
| Command accepted | LED state is eventually reflected on `/g`, `/c`, `/v` | Reconcile desired and reported state |
| Command not acknowledged | No application ACK exists; QoS 1 is not an execution ACK | Do not claim exactly-once execution; repeated commands are not protected by a deduplication table |
| RK3506 MQTT reconnect | Asynchronous retry at 5/10/30/60 s | Show connection state; do not assume unfinished commands were replayed |
| Duplicate command | No application command ID or deduplication mechanism | Business-level single execution is not guaranteed |

## First-time setup

1. Build/flash `rk3506_c6_4MB` (or `rk3506_c6_8MB` for the 8 MB board).
2. Configure Wi-Fi and point MQTT Server at the broker used by RK3506.
3. Enable MQTT and set Device Topic to `esp32c6/sensor`.
4. Subscribe on RK3506 to `<deviceTopic>/#` and publish commands to the topics
   above.
