# Architecture

## Runtime model

The firmware is intentionally split by responsibility rather than placing business logic in MQTT callbacks.

| Context | Responsibility |
|---|---|
| Wi-Fi event loop | STA lifecycle and reconnect |
| ESP-MQTT task | Transport callbacks and message assembly |
| `sensor_task` | DHT22 acquisition/retry |
| `ota_task` | Blocking HTTPS OTA |
| `health_task` | Heartbeat and TWDT supervision |
| `console_task` | UART provisioning |
| `main_heartbeat` | Application-liveness heartbeat |

Shared device state is protected by a FreeRTOS mutex.

## Data flow

```text
DHT22 -> sensor_task -> app_state -> telemetry JSON -> MQTT -> RK3506
RK3506 -> MQTT -> parser -> command -> WS2812/OTA -> app_state -> ACK/state
```

## Failure boundaries

1. Sensor failure does not stop MQTT or LED control.
2. MQTT disconnect does not stop local sensor acquisition.
3. OTA runs in its own task so MQTT callbacks remain short.
4. Invalid or oversized MQTT fragments are dropped before pointer arithmetic/copy.
5. A stale critical heartbeat results in a controlled reboot.
