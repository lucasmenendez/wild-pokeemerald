#!/usr/bin/env python3
"""Validate the GBA header of a built Modern Emerald ROM."""

from pathlib import Path
import sys

MIN_SIZE = 16 * 1024 * 1024
MAX_SIZE = 32 * 1024 * 1024
GAME_CODE = b"BPEE"
FIXED_HEADER_BYTE = 0x96


def main() -> int:
    if len(sys.argv) != 2:
        print(f"usage: {sys.argv[0]} <rom.gba>", file=sys.stderr)
        return 2

    path = Path(sys.argv[1])
    if not path.is_file():
        print(f"error: ROM not found: {path}", file=sys.stderr)
        return 1

    rom = path.read_bytes()
    errors = []

    if not MIN_SIZE <= len(rom) <= MAX_SIZE:
        errors.append(
            f"invalid size: {len(rom)} bytes (expected {MIN_SIZE}..{MAX_SIZE})"
        )
    if rom[0xAC:0xB0] != GAME_CODE:
        errors.append(f"unexpected game code: {rom[0xAC:0xB0]!r} (expected {GAME_CODE!r})")
    if rom[0xB2] != FIXED_HEADER_BYTE:
        errors.append(
            f"unexpected fixed header byte: 0x{rom[0xB2]:02X} "
            f"(expected 0x{FIXED_HEADER_BYTE:02X})"
        )

    checksum = (-sum(rom[0xA0:0xBD]) - 0x19) & 0xFF
    if rom[0xBD] != checksum:
        errors.append(
            f"invalid header checksum: 0x{rom[0xBD]:02X} (expected 0x{checksum:02X})"
        )

    if errors:
        for error in errors:
            print(f"error: {error}", file=sys.stderr)
        return 1

    print(
        f"Valid GBA header: {len(rom)} bytes, game code {GAME_CODE.decode()}, "
        f"header checksum 0x{checksum:02X}"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
