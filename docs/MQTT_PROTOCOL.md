# MQTT Protocol v3

Assume base topic `esp32c6/sensor`.

## Topics

| Direction | Topic | QoS | Retained |
|---|---|---:|---:|
| Device -> Host | `<base>/availability` | 1 | yes |
| Device -> Host | `<base>/telemetry` | 1 | no |
| Device -> Host | `<base>/state` | 1 | yes |
| Device -> Host | `<base>/ack` | 1 | no |
| Device -> Host | `<base>/ota/status` | 1 | yes |
| Host -> Device | `<base>/command` | 1 | no |

## Delivery semantics

Transport uses QoS 1 for command paths. QoS 1 may redeliver, so business commands carry a numeric `id`.

The device remembers the most recently completed non-zero command ID. Repeating that ID returns:

```json
{"id":1001,"status":"duplicate","detail":"already_processed"}
```

This is simple duplicate protection for sequential RK3506 control. It is not a persistent multi-command transaction log and must not be described as general exactly-once delivery.

## Desired/reported behavior

The RK3506 should treat a normal control command as desired state and reconcile it against `<base>/state`. An ACK means the command handler accepted/completed the immediate operation; `<base>/state` is the reported device state.

## Sensor validity

`valid:false` means the sample is not usable. Invalid telemetry uses JSON nulls rather than stale numeric samples. `age_ms` is measured from the last successful sensor sample using the device monotonic timer.

## OTA command

OTA is a manifest-style command:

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

Requirements:

- `url`: HTTPS only.
- `version`: strict `major.minor.patch`; it must match the image descriptor and be newer than the running firmware.
- `size`: exact application binary length in bytes and must fit the inactive OTA partition.
- `sha256`: 64 hexadecimal characters for SHA-256 of the exact application `.bin` bytes.

The immediate ACK only means the OTA request was queued:

```json
{"id":1003,"status":"ok","detail":"ota_queued"}
```

It does **not** mean the upgrade succeeded.

## OTA status lifecycle

OTA progress/final state is published to `<base>/ota/status` with QoS 1 and retain enabled.

Examples:

```json
{"id":1003,"status":"queued","detail":"accepted","progress":0,"version":"1.2.0"}
{"id":1003,"status":"downloading","detail":"writing_flash","progress":40,"version":"1.2.0"}
{"id":1003,"status":"verifying","detail":"sha256","progress":99,"version":"1.2.0"}
{"id":1003,"status":"rebooting","detail":"image_verified","progress":100,"version":"1.2.0"}
{"id":1003,"status":"success","detail":"boot_validated","progress":100,"version":"1.2.0"}
```

Representative terminal failures include:

- `https_begin_failed`
- `version_manifest_mismatch`
- `downgrade_or_same_version_rejected`
- `content_length_mismatch`
- `download_incomplete`
- `image_size_mismatch`
- `sha256_mismatch`
- `image_validation_failed`
- `critical_heartbeat_stale`
- `rolled_back / boot_validation_failed`

Final OTA result metadata is persisted in NVS when it cannot be reported immediately. On a later MQTT connection, the device republishes the result and clears the persisted result after a successful publish request.

## OTA boot semantics

With bootloader app rollback enabled, the new image boots in `ESP_OTA_IMG_PENDING_VERIFY`. The firmware waits through a local self-test window and requires fresh critical sensor/main task heartbeats before calling `esp_ota_mark_app_valid_cancel_rollback()`.

A startup failure can explicitly call `esp_ota_mark_app_invalid_rollback_and_reboot()`. A reset while the new image is still pending lets the bootloader return to the previous valid OTA slot.
