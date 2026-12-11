#!/usr/bin/env python3
"""List Syphon Filter 2 DLF sections and exports from an extracted FOG member."""
import argparse
import struct
from pathlib import Path


def word(data, offset):
    return struct.unpack_from("<I", data, offset)[0]


def parse(data):
    header_len = 0xB8
    if len(data) < header_len:
        raise ValueError("truncated DLF header")
    retained = word(data, 0x2C)
    if not header_len <= retained <= len(data):
        raise ValueError("DLF header copy falls outside the member")
    sections = {
        "primary_archive": word(data, 0x00),
        "secondary_archive": word(data, 0x04),
        "world_cell_data": word(data, 0x08),
        "level_bin": word(data, 0x0C),
        "early_data": word(data, 0x10),
        "early_code": word(data, 0x14),
        "directory_at_68": word(data, 0x68),
        "handler_directory": word(data, 0x6C),
        "header_copy_destination": retained,
    }
    if any(offset > retained for offset in sections.values()):
        raise ValueError("DLF section offset outside the retained file")
    start = sections["handler_directory"]
    size = word(data, 0x70)
    if size == 0:
        return sections, []
    end = start + size
    if start < header_len or not start + 0x14 <= end <= retained:
        raise ValueError("handler directory extent outside the retained file")
    count, offsets_offset, names_offset, payload_offset = struct.unpack_from("<4I", data, start + 4)
    if not (0x14 <= offsets_offset <= names_offset <= payload_offset <= size):
        raise ValueError("handler directory tables are out of order")
    if count > (names_offset - offsets_offset) // 4 - 1:
        raise ValueError("truncated handler offset table")
    offsets = struct.unpack_from(f"<{count + 1}I", data, start + offsets_offset)
    if offsets[0] != 0 or offsets[-1] != size - payload_offset:
        raise ValueError("handler offsets do not cover the declared payload")
    names = start + names_offset
    payload = start + payload_offset
    symbols = []
    for lo, hi in zip(offsets, offsets[1:]):
        if not lo < hi or (lo | hi) & 3:
            raise ValueError("unaligned or empty handler extent")
        nul = data.find(b"\0", names, payload)
        if nul <= names:
            raise ValueError("missing handler name")
        symbols.append((data[names:nul].decode("ascii"), payload + lo, hi - lo))
        names = nul + 1
    return sections, symbols


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("member", type=Path)
    args = parser.parse_args()
    try:
        sections, symbols = parse(args.member.read_bytes())
    except (OSError, ValueError, struct.error) as error:
        parser.exit(1, f"{error}\n")
    for name, offset in sections.items():
        print(f"{offset:#08x}  {name}")
    for name, offset, size in symbols:
        print(f"{offset:#08x}  {size:#06x}  {name}")


if __name__ == "__main__":
    main()
