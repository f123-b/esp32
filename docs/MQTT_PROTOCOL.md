# MQTT Protocol v2

## Topics

Assume base topic `esp32c6/sensor`.

| Direction | Topic |
|---|---|
| Device -> Host | `esp32c6/sensor/availability` |
| Device -> Host | `esp32c6/sensor/telemetry` |
| Device -> Host | `esp32c6/sensor/state` |
| Device -> Host | `esp32c6/sensor/ack` |
| Host -> Device | `esp32c6/sensor/command` |

## Delivery semantics

Transport uses QoS 1 for command subscribe/publish paths. QoS 1 may redeliver, so business commands carry a numeric `id`.

The device remembers the most recently completed non-zero command ID. Repeating that ID returns:

```json
{"id":1001,"status":"duplicate","detail":"already_processed"}
```

This provides simple duplicate protection for sequential RK3506 control. It is not a persistent multi-command transaction log.

## Desired/reported behavior

The RK3506 should treat the command as desired state and reconcile against `<base>/state`. An ACK means the device command handler completed successfully; `<base>/state` is the reported state.

## Sensor validity

`valid:false` means the values are not usable. Invalid telemetry uses JSON nulls rather than stale numeric samples.

`age_ms` is measured from the last successful sensor sample using the device monotonic timer.
