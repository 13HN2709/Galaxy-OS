#!/usr/bin/env python3
"""Embed the Galaxy OS splash and About PNGs as PROGMEM arrays for Arduino-ESP32."""
from pathlib import Path
import struct
import sys

ROOT = Path(__file__).resolve().parents[1]
SIGNATURE = b"\x89PNG\r\n\x1a\n"
EXPECTED_SIZE = (320, 170)


def embed(asset: Path, output: Path, symbol: str, max_bytes: int | None = None) -> None:
    data = asset.read_bytes()
    if len(data) < 33 or data[:8] != SIGNATURE:
        raise SystemExit(f"ERROR: {asset} is not a valid PNG stream")
    if data[12:16] != b"IHDR":
        raise SystemExit("ERROR: PNG IHDR chunk is missing")
    width, height = struct.unpack(">II", data[16:24])
    if (width, height) != EXPECTED_SIZE:
        raise SystemExit(
            f"ERROR: {asset.name} dimensions are {width}x{height}; "
            f"expected {EXPECTED_SIZE[0]}x{EXPECTED_SIZE[1]}"
        )
    if b"IEND" not in data[-16:]:
        raise SystemExit("ERROR: PNG IEND terminator is missing")
    if max_bytes is not None and len(data) > max_bytes:
        raise SystemExit(f"ERROR: {asset.name} exceeds {max_bytes} flash bytes")

    rows = []
    for offset in range(0, len(data), 12):
        chunk = data[offset:offset + 12]
        rows.append("  " + ", ".join(f"0x{byte:02X}" for byte in chunk) + ",")
    source = (
        "#pragma once\n"
        "#include <Arduino.h>\n\n"
        f"// Generated from {asset.relative_to(ROOT)} by\n"
        "// tools/embed_boot_splash.py. Do not edit this generated file.\n"
        "// The bytes are part of the Galaxy OS application image (PROGMEM);\n"
        "// no LittleFS access is used.\n"
        f"static const uint8_t {symbol}[] PROGMEM = {{\n"
        + "\n".join(rows)
        + "\n};\n"
        f"static constexpr size_t {symbol}_LEN = {len(data)};\n"
    )
    output.write_text(source, encoding="utf-8", newline="\n")
    print(
        f"Embedded {asset.relative_to(ROOT)}: {width}x{height}, "
        f"{len(data)} bytes -> {output.relative_to(ROOT)}"
    )


def main() -> int:
    assets = ROOT / "firmware/galaxy-os/assets"
    display = ROOT / "firmware/galaxy-os/src/display"
    embed(assets / "splash.png", display / "GalaxyOsBootImage.h", "GALAXY_OS_BOOT_PNG")
    embed(assets / "about.png", display / "GalaxyOsAboutImage.h", "GALAXY_OS_ABOUT_PNG", 65536)
    return 0


if __name__ == "__main__":
    sys.exit(main())
