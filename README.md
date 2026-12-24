# NightHub

A Wi-Fi night-light with motion detection, built on the ESP32-S3 with ESP-IDF v6.0.3 and FastLED 3.10.10.

**Status:** in development. Wi-Fi pairing and wireless updates work. LED strips, motion detection and the settings app are not built yet.

- [SPEC.md](SPEC.md): requirements
- [docs/PLAN.md](docs/PLAN.md): build plan, LED meanings and decisions
- [HARDWARE.md](HARDWARE.md): board, pins and wiring

## Build and flash

```sh
source ~/.espressif/tools/activate_idf_v6.0.3.sh
python tools/create_secrets.py                  # first time only
idf.py build
idf.py -p /dev/cu.usbmodem2101 flash monitor    # use the board's direct USB port
```

Back up `secrets/signing_key.pem`. Without it, devices can only be updated over USB. Never commit `secrets/`.

## Pair

1. Join the Wi-Fi network `NightHub-Setup-XXXX`, password `nighthub`.
2. Choose your network on the page that opens, or go to <http://192.168.4.1>. Only 2.4 GHz networks work.
3. The device is then at <http://nighthub.local>, or at the IP address shown on the page.

To start again, hold BOOT for 10 seconds while the device is running.

## Update over Wi-Fi

```sh
idf.py build && python tools/ota_push.py nighthub.local
```

The device only accepts firmware signed with your key. New firmware must get back on the network within 60 seconds, or the device returns to the previous version.

Tested on the board on 2026-12-24:

| Update | Result |
|---|---|
| Good | Installed and confirmed |
| Missing or wrong token | Refused |
| Too small, not firmware, or from another project | Refused |
| One bit changed, unsigned, or signed with another key | Refused |
| Upload cut off | Kept running |
| Fails its health check | Rolled back |
