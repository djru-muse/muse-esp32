# muse-ota

ESP32-C3 firmware for Dan's headless office device (`dan-esp32`).

- WiFi station mode, hostname `dan-esp32`
- `GET /` — plain-text status: firmware version, IP, uptime
- `POST /update` — HTTP OTA firmware upload, Basic auth (user `bagel`, password from `secrets.h`)
- `POST /reboot` — authenticated reboot (same Basic auth)
- Automatic reboot after 24 hours of uptime
- ArduinoOTA also enabled as a LAN fallback

## Build

Requires arduino-cli with the Espressif core 3.3.12. Copy `secrets.example.h` to `secrets.h` and fill in real values (gitignored, never commit).

```bash
arduino-cli compile --fqbn "esp32:esp32:esp32c3:CDCOnBoot=cdc,PartitionScheme=min_spiffs" --output-dir build .
```

## OTA update

```bash
curl -u bagel:<ota-password> -F "firmware=@build/muse-ota.ino.bin" http://192.168.11.134/update
```
