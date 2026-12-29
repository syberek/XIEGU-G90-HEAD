#!/usr/bin/env python3
"""Create a complete, standard ESP32 image and a shareable release ZIP."""

from __future__ import annotations

import hashlib
import zipfile
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / ".pio" / "build" / "esp32dev"
OUTPUT = ROOT / "dist"
PREFIX = "G90-Web-Head-SP7THC"

# Standard ESP32 flash locations used by PlatformIO's default board layout.
IMAGES = {
    "bootloader.bin": (0x1000, BUILD / "bootloader.bin"),
    "partitions.bin": (0x8000, BUILD / "partitions.bin"),
    "firmware.bin": (0x10000, BUILD / "firmware.bin"),
}


def sha256(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest().upper()


for name, (_, path) in IMAGES.items():
    if not path.exists():
        raise SystemExit(f"Build first: missing {path}")

OUTPUT.mkdir(parents=True, exist_ok=True)

end = max(offset + path.stat().st_size for offset, path in IMAGES.values())
merged = bytearray(b"\xff" * end)
for _, (offset, path) in IMAGES.items():
    payload = path.read_bytes()
    merged[offset : offset + len(payload)] = payload

full_path = OUTPUT / f"{PREFIX}-firmware-full.bin"
full_path.write_bytes(merged)

install_text = """G90 Web Head SP7THC - standard ESP32/CYD firmware

This is a complete image for a normal 4 MB ESP32/CYD board.
Flash the file at address 0x0, for example:

  esptool.py --chip esp32 write_flash 0x0 G90-Web-Head-SP7THC-firmware-full.bin

The first flash should be done with the board in download/bootloader mode.
After flashing, configure Wi-Fi and radio settings from the TFT or web panel.
The firmware stores settings in NVS and embeds its web assets.
"""
(OUTPUT / "INSTALL.txt").write_text(install_text, encoding="utf-8")

manifest_lines = [
    "G90 Web Head SP7THC - standard ESP32/CYD release",
    "",
    f"File: {full_path.name}",
    f"Size: {len(merged)} bytes",
    f"SHA-256: {sha256(merged)}",
    "",
    "Flash the complete image at address 0x0.",
    "This release is independent of any preinstalled application on the board.",
]
manifest = "\n".join(manifest_lines) + "\n"
(OUTPUT / "SHA256SUMS.txt").write_text(manifest, encoding="utf-8")

zip_path = OUTPUT / f"{PREFIX}-firmware.zip"
with zipfile.ZipFile(zip_path, "w", compression=zipfile.ZIP_DEFLATED) as archive:
    archive.write(full_path, full_path.name)
    archive.write(OUTPUT / "INSTALL.txt", "INSTALL.txt")
    archive.write(OUTPUT / "SHA256SUMS.txt", "SHA256SUMS.txt")

print(manifest)
print(f"ZIP: {zip_path}")
