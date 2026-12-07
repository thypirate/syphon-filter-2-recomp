#!/usr/bin/env python3
"""List members of Syphon Filter 2 FOG packs extracted from a user-supplied disc.

Run with `python -I scripts/fog_list.py PACK.FOG [PACK.FOG ...]`.
Offsets and sizes are in bytes. Sizes are sector allocations, including any
padding. Named entries with no stored data have offset and size zero. Type
comes from the filename suffix.
"""

import argparse
from pathlib import Path
from struct import Struct


SECTOR_SIZE = 2048
FOG_MAGIC = 0x80000001
HEADER = Struct("<4I")
RECORD = Struct("<20sII")
RECORD_COUNT = 20
UNUSED_RECORD = b"\xcd" * RECORD.size


def read_entries(path: Path) -> list[tuple[str, int, int, str]]:
    with path.open("rb") as pack:
        header_sector = pack.read(SECTOR_SIZE)
        file_size = pack.seek(0, 2)

    if len(header_sector) != SECTOR_SIZE:
        raise ValueError("truncated FOG header sector")

    magic, total_sectors, _, _ = HEADER.unpack_from(header_sector)
    if magic != FOG_MAGIC:
        raise ValueError(f"invalid FOG magic 0x{magic:08x}")
    if not 1 <= total_sectors <= file_size // SECTOR_SIZE:
        raise ValueError("declared FOG sector range exceeds the file or omits the header")

    entries = []
    table_end = HEADER.size + RECORD_COUNT * RECORD.size
    for pos in range(HEADER.size, table_end, RECORD.size):
        record = header_sector[pos : pos + RECORD.size]
        if record == UNUSED_RECORD:
            continue

        raw_name, start, count = RECORD.unpack(record)
        name_bytes, nul, _ = raw_name.partition(b"\0")
        if not nul or not name_bytes or any(byte < 32 or byte > 126 for byte in name_bytes):
            raise ValueError(f"invalid member name at header offset 0x{pos:x}")
        name = name_bytes.decode("ascii")
        stored = 1 <= start and 1 <= count and start + count <= total_sectors
        if (start, count) != (0, 0) and not stored:
            raise ValueError(f"{name}: extent lies outside the declared member area")

        suffix = Path(name).suffix[1:].upper()
        entries.append((name, start * SECTOR_SIZE, count * SECTOR_SIZE, suffix))

    return entries


def main() -> None:
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter
    )
    parser.add_argument("packs", metavar="PACK.FOG", nargs="+", type=Path)
    args = parser.parse_args()

    print("pack\tname\toffset\tsize\ttype")
    for pack in args.packs:
        try:
            entries = read_entries(pack)
        except (OSError, ValueError) as error:
            parser.exit(1, f"{pack}: {error}\n")
        for name, offset, size, suffix in entries:
            print(f"{pack}\t{name}\t{offset}\t{size}\t{suffix}")


if __name__ == "__main__":
    main()
