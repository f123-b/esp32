# Test Plan

## CI

Every pushed implementation revision must:

1. Validate both partition tables and protocol fixtures.
2. Build ESP32-C6 4 MB firmware with ESP-IDF 5.4.x.
3. Build ESP32-C6 8 MB firmware with ESP-IDF 5.4.x.
4. Upload application, bootloader, partition table and SHA-256 artifact data.

CI proves build/static-contract integrity only. It does not replace board-level OTA, Wi-Fi, sensor or power-loss tests.

## Hardware-in-the-loop

### Boot
- Cold boot 20 times.
- Confirm no normal boot loop.
- Confirm UART console works before network credentials exist.
- Confirm reset reason is captured during intentional fault tests.

### DHT22
- Normal 20-60% RH / room temperature.
- Disconnect DATA.
- Short DATA to GND.
- Reconnect after offline state.
- Confirm sensor failure does not block LED/MQTT tasks.
- Run through at least one long-duration timer test with an accelerated test build.

### MQTT
- Broker restart.
- Wi-Fi AP restart.
- Oversized command payload.
- Fragmented payload.
- Non-contiguous fragment sequence.
- Invalid JSON.
- Duplicate `id`.
- 1000 sequential LED commands.

### OTA happy path
- Host generates exact `.bin` byte size and SHA-256.
- Send a newer semantic version manifest.
- Confirm lifecycle: `queued -> downloading -> verifying -> rebooting -> success`.
- Confirm the embedded image version equals manifest version.
- Confirm new image starts in `PENDING_VERIFY` then becomes valid only after the local self-test window.
- Confirm the previous OTA slot remains available until validation succeeds.

### OTA negative-path validation
- HTTP/TLS connection failure.
- Invalid/unknown certificate chain.
- Manifest SHA-256 mismatch.
- Manifest size smaller/larger than actual binary.
- Manifest version differs from embedded image version.
- Same-version update.
- Semantic downgrade attempt.
- Image larger than inactive OTA partition.
- Corrupt/invalid ESP-IDF application image.

Expected result: reject the image or keep the previous valid boot image; do not enter a permanent boot loop.

### OTA rollback / fault injection
- Force a critical local service initialization failure in the new image.
- Stop the sensor/main heartbeat during the boot validation window.
- Reset or trip watchdog before `mark_app_valid`.
- Verify bootloader returns to the previous valid OTA slot.
- Verify a rollback/failure result is reported after connectivity returns when the running firmware supports persisted OTA-result recovery.

### OTA power/network interruption
Test power loss or reset at several points:
- before download starts
- during download
- during flash write
- after SHA-256 verification but before reboot
- immediately after first boot of new image, before validation

Also drop Wi-Fi during download and restart the broker during status reporting. The device must retain a bootable previous image and recover without manual reflashing.

### Security provisioning tests
When production Secure Boot / Flash Encryption / eFuse anti-rollback are enabled on provisioned hardware:
- valid signed image accepted
- image signed with an untrusted key rejected
- modified signed image rejected
- secure-version downgrade rejected
- encrypted flash still boots/updates normally

These tests are provisioning-stage tests; the repository intentionally does not contain production private signing keys or automatically burn eFuses.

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
- No duplicate business execution for the immediately repeated sequential command ID.
- Recovery from broker/AP restart without manual reboot.
- Invalid MQTT input must not crash or overwrite memory.
- Sensor unplug must not block LED/MQTT operation.
- Wrong OTA version/size/SHA-256 must never become the next validated application.
- A deliberately unhealthy pending image must roll back to the previous valid slot.
- Power/network interruption must not require serial reflashing to recover a previously valid image.
