# Test Plan

## CI

Every push must:

1. Validate both partition tables and protocol fixtures.
2. Build ESP32-C6 4 MB firmware.
3. Build ESP32-C6 8 MB firmware.
4. Upload application, bootloader, partition table and SHA-256 hashes.

## Hardware-in-the-loop

### Boot
- Cold boot 20 times.
- Confirm no boot loop.
- Confirm UART console works before network credentials exist.

### DHT22
- Normal 20-60% RH / room temperature.
- Disconnect DATA.
- Short DATA to GND.
- Reconnect after offline state.
- Run through at least one long-duration timer test with an accelerated test build.

### MQTT
- Broker restart.
- Wi-Fi AP restart.
- Oversized command payload.
- Fragmented payload.
- Invalid JSON.
- Duplicate `id`.
- 1000 sequential LED commands.

### OTA
- Successful HTTPS OTA.
- Network loss during download.
- Invalid certificate.
- Invalid binary.
- Boot new partition and confirm rollback policy before production enablement.

### Long run
Record for 72 h minimum:
- free heap
- minimum free heap
- reconnect count
- sensor failure count
- command count
- task heartbeat status
- reset reason

## Acceptance targets

- No unexpected reset in 72 h.
- No duplicate business execution for repeated sequential command IDs.
- Recovery from broker/AP restart without manual reboot.
- Invalid MQTT input must not crash or overwrite memory.
- Sensor unplug must not block LED/MQTT operation.
