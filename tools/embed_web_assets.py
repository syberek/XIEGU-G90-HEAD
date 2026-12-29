#!/usr/bin/env python3
"""Generate a deterministic gzip/PROGMEM header from the web UI assets."""

from __future__ import annotations

import gzip
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
OUTPUT = ROOT / "include" / "EmbeddedWebAssets.h"
ASSETS = (
    ("index_html", ROOT / "data" / "index.html", "text/html; charset=utf-8"),
    ("styles_css", ROOT / "data" / "styles.css", "text/css; charset=utf-8"),
    ("app_js", ROOT / "data" / "app.js", "application/javascript; charset=utf-8"),
)


def byte_lines(data: bytes) -> str:
    values = [f"0x{value:02x}" for value in data]
    return "\n".join("  " + ", ".join(values[i : i + 16]) + "," for i in range(0, len(values), 16))


parts = [
    "#pragma once",
    "",
    "#include <Arduino.h>",
    "",
    "namespace webassets {",
]
for name, path, mime in ASSETS:
    compressed = gzip.compress(path.read_bytes(), compresslevel=9, mtime=0)
    parts.extend(
        [
            "",
            f'constexpr char {name}_type[] = "{mime}";',
            f"const uint8_t {name}[] PROGMEM = {{",
            byte_lines(compressed),
            "};",
            f"constexpr size_t {name}_size = sizeof({name});",
        ]
    )
parts.extend(["", "}  // namespace webassets", ""])
content = "\n".join(parts)
if not OUTPUT.exists() or OUTPUT.read_text(encoding="utf-8") != content:
    OUTPUT.write_text(content, encoding="utf-8", newline="\n")
    print(f"generated {OUTPUT} ({OUTPUT.stat().st_size} bytes)")
else:
    print(f"unchanged {OUTPUT}")
