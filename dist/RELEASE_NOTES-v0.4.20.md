# G90 Web Head CYD - v0.4.20

- Generic full firmware image for ordinary ESP32/CYD boards; no launcher is required.
- Standard PlatformIO ESP32 layout with a complete image for flashing at offset 0x0.
- GitHub Actions now pins Python 3.11 for a reproducible PlatformIO build.
- Includes the current CW decoder, manual waterfall scale, NVS settings, and web/TFT controls.
- Verified locally: 13/13 native protocol tests and a clean ESP32 build.
