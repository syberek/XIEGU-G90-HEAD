#!/usr/bin/env python3
"""Package G90 Web Head as an app-only image for the installed CYD Launcher."""

from __future__ import annotations

import hashlib
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / ".pio" / "build" / "esp32dev"
OUTPUT = ROOT / "dist"
# The installed two-app CYD Launcher partition table places this application in
# the OTA_1 partition named "g90web". 0x160000 belongs to the other app
# ("cydda1") and must not be used for a manual G90 flash.
SLOT_LABEL = "g90web"
SLOT_OFFSET = 0x2E0000
SLOT_SIZE = 0x110000
NAME = "G90-Web-Head-SP7THC-CYD-LAUNCHER-app.bin"


def sha256(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest().upper()


firmware_path = BUILD / "firmware.bin"
partitions_path = BUILD / "partitions.bin"
if not firmware_path.exists() or not partitions_path.exists():
    raise SystemExit("Build first: pio run -e esp32dev")

firmware = firmware_path.read_bytes()
if not firmware or firmware[0] != 0xE9:
    raise SystemExit("firmware.bin is not an ESP32 application image")
if len(firmware) > SLOT_SIZE:
    raise SystemExit(
        f"firmware is {len(firmware)} bytes and does not fit the 0x{SLOT_SIZE:X} app slot"
    )

OUTPUT.mkdir(parents=True, exist_ok=True)
app_path = OUTPUT / NAME
app_path.write_bytes(firmware)

manifest = "\n".join(
    [
        "G90 Web Head SP7THC for CYD Launcher",
        "",
        f"File: {app_path.name}",
        f"Size: {len(firmware)} bytes (slot {SLOT_LABEL}: {SLOT_SIZE} bytes)",
        f"SHA-256: {sha256(firmware)}",
        "",
        "Install this app-only file from Launcher.",
        f"Manual app partition: {SLOT_LABEL}",
        f"Manual app offset for this device table: 0x{SLOT_OFFSET:06X}",
        "Read the device partition table before flashing a different CYD/Launcher layout.",
        "It does not contain bootloader, partition table, NVS or SPIFFS.",
        "The resident Launcher and the cydda1 application remain untouched.",
        "Web assets are embedded in the application; shared SPIFFS is untouched.",
        "",
    ]
)
(OUTPUT / "SHA256SUMS-LAUNCHER.txt").write_text(manifest, encoding="utf-8")
print(manifest)
