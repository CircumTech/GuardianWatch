# Guardian Watch 1.1 engineering guide

## First end-to-end run

1. Use a development Firebase project with matching Android and iOS app registrations. Check package IDs, Android signing fingerprints, the iOS URL scheme and Firebase options. Set GOOGLE_SERVER_CLIENT_ID to the web OAuth client ID. Never embed a client secret. Replace API_BASE_URL with a trusted HTTPS staging endpoint. Authentication still contacts Firebase and the API when reading sync is off.
2. Install the app on a physical phone. Use a compatible ESP-IDF development board or a simulator implementing the profile below. Only a verified bench setup should be powered. The firmware expects a MAX30101, LIS2DW12, MAX30205, MAX17048 and other board-specific drivers. The older SDK configuration assumes 8 MB flash. Validate the actual partition map and drivers first.
3. Generate a separate setup key per new bench unit. Run `python3 guardianwatch-firmware/tools/provision.py /private/location/unit.csv` with a fresh path outside the checkout. Keep the file private. Use an approved ESP-IDF provisioning process to install the two NVS blobs in namespace `gw`. Preserve existing settings. This tool only generates input and never writes to a device. Do not commit setup files, keys or QR codes.
4. Grant Bluetooth access and choose the watch. Enter the 64 hexadecimal characters of the device_secret value. Leave the field blank on later connections to reuse the key in phone secure storage. A factory reset or key rotation requires pairing again. A saved Bluetooth address or name alone grants no access.
5. Check Dashboard for pulse and battery. The internal temperature is a board reading. An absent or poor-quality signal should show no pulse. Watch fit and activity influence measurements. The optical estimate may be wrong, particularly during movement or irregular beats.
6. Under Insights → My pattern, choose whether to upload eligible readings and reports. The default is off for each account. Enabling includes previously queued items. Rows collected while disabled are local only. Switching off cannot withdraw requests already sent. HealthKit and Health Connect have a separate opt-in. The SQLite database is local and is not application-level encrypted.
7. The Reports tab compares two successive five-minute blocks. It needs ten readings per minute in the last ten complete minutes. These are observed pulse values. No resting condition or exercise readiness is inferred.

## What the model learns

The phone groups the signed-in account and selected device by complete UTC minutes. Each minute contributes one average. The trailing half hour needs ten distinct pulse minutes including a reading within the latest three complete minutes. Each reference day uses the same UTC time window and minimum coverage. At least 14 of the preceding 28 days must qualify. The model abstains on stale or sparse data.

Each window contributes a median. A three-nearest-neighbor model measures the mean distance to the three closest other windows. To compare like with like, all windows including the query share median absolute deviation scaling with a one-unit floor. A second oxygen dimension is used only with complete coverage. The novelty rank is the fraction of historical windows with a strictly lower distance score. Ties do not increase it. A high rank means unusual relative to this history. Neither a high nor a low rank establishes a health outcome. The model has no diagnostic labels or population training. Travel, changing activity schedules, old cached samples and missing data can shift the baseline.

The previous oxygen coefficients were placeholders. This firmware sends zero for unavailable oxygen and the decoder returns null. Never replace it with a normal-looking value. Internal temperature is excluded from health export, alert messages and reading uploads. Existing historical or remote reports need separate review. The bundled rhythm model is disabled in the app. Avoid selling unsupported features. No claims of AFib, apnea, infection or fatigue detection are supported.

## Transport and storage

The primary service UUID and characteristic UUIDs are in [constants.dart](guardianwatch/lib/config/constants.dart). The peripheral advertises the service. Use an ATT MTU of at least 51. Encrypted reads expose an eight-byte ID and a new 16-byte challenge for each connection. The phone writes its random 16-byte nonce followed by HMAC-SHA256 over byte 01, ID, watch challenge and phone nonce. The watch verifies once and returns a proof over the same fields with byte 02. Invalid proofs fail closed. A development-only ALLOW_LEGACY_BLE flag permits unauthenticated legacy telemetry in debug builds. Never enable this for actual health data.

The packed little-endian v1 frame is 34 bytes. Fields are version, ID, sequence, uptime in ms, quality flags, pulse ×10, oxygen ×10, board °C ×100, motion ×1000, quality score and CRC-16/MODBUS. The phone timestamps receipt in UTC for storage. Sequence checks apply within a connection. CRC detects corruption. It does not authenticate frames. Bluetooth bonding uses no input/output and the proof is not bound to the BLE link. Evaluate relay resistance and authenticated encryption of individual frames before field use. Review production key lifecycle, lost phones, revocation and encrypted NVS.

SQLite queues opted-in records atomically. The API preserves accepted for newly inserted rows and returns acknowledged for rows present under the caller’s account. The phone keeps partial batches pending. Deploy the API update before the mobile update. An older endpoint may leave duplicate retries pending. Sensor processing now uses a one-element handoff queue for live values. Raw watch flash logging is disabled pending a consent-aware encrypted retention design. The phone must remain connected and executing to persist observations.

## Reproducible checks

From the checkout root with Dart, Python 3, a C compiler and OpenSSL development headers installed, run these checks.

```sh
dart guardianwatch/tool/verify.dart
dart analyze guardianwatch/lib/analytics guardianwatch/tool/verify.dart
python3 -B guardianwatch-firmware/tools/check_wire.py
cc -std=c11 -Wall -Werror guardianwatch-firmware/tools/check_pulse.c -lm -o /tmp/gw-pulse
/tmp/gw-pulse
```

The synthetic pulse test spans 45 through 180 bpm in steps of 15 and every circular-buffer alignment. It also rejects flat and clipped inputs. The wire test extracts the C checksum and proof implementation and uses host cryptography with a simulated GATT write. These checks exercise code paths only.

## Release gates

- Use a trusted Flutter environment with dependencies installed to run Flutter analysis, widget and integration tests. The standalone checks use Dart 3.14.3. Android minSdk is 26. Use JDK 17 and verify foreground connected-device permissions on a physical phone. Signing uses GW_KEYSTORE, GW_STORE_PASSWORD, GW_KEY_ALIAS and GW_KEY_PASSWORD. With those absent the release artifact is unsigned. Verify the Bluetooth package license before commercial use.
- Build on macOS with Xcode, CocoaPods and iOS 15 or newer. Confirm HealthKit provisioning, background Bluetooth behavior and Google callback handling. Test denial, opt-out, app termination, stale data, watch replacement and two accounts on a shared phone. Do not rely on uninterrupted background sampling.
- Run the FastAPI suite including tests/test_mobile_sync.py against a disposable test database. Simulate lost responses, retries and token expiry. Verify storage deletion and authorization independently.
- Build the ESP-IDF target, verify the sensor clock with captured timestamps, and test pairing, disconnects, rapid reconnection, notification delivery, battery draw and recovery from FIFO gaps on hardware. Confirm the board pin map and resolve the hardware differences before powering any custom board.
- Validate on representative paired reference measurements with prespecified error limits, signal coverage and subgroup analysis before considering health claims. AI rank and pulse-estimator engineering thresholds remain provisional.

[Optical sensor data sheet](https://www.analog.com/media/en/technical-documentation/data-sheets/MAX30101.pdf) · [Android Bluetooth permissions](https://developer.android.com/develop/connectivity/bluetooth/bt-permissions) · [Flutter health integration](https://pub.dev/packages/health) · [FDA pulse oximeter information](https://www.fda.gov/medical-devices/products-and-medical-procedures/pulse-oximeters)
