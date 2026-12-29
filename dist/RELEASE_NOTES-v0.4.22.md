# G90 Web Head CYD - v0.4.22

- Generic full firmware image for ordinary ESP32/CYD boards; no launcher is required.
- Standard PlatformIO ESP32 layout with a complete image for flashing at offset 0x0.
- LovyanGFX is fetched from the official Git repository at tag 1.2.19, so clean Linux CI builds work reliably.
- Reproducible GitHub Actions build pinned to Python 3.11 and PlatformIO 6.1.19.
- Includes the current CW decoder, manual waterfall scale, NVS settings, and web/TFT controls.
