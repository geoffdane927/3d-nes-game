#!/usr/bin/env python3
"""Validate and pack all prerendered views into a NES 2.0 UxROM ROM."""
import argparse
import struct
from pathlib import Path

BANK = 16 * 1024
MAX_PRG_BANKS = 255

def validate_archive(data: bytes):
    if len(data) < 12 or data[:4] != b"DPV2":
        raise ValueError("Missing DPV2 archive header")
    routes, frames, view_bytes, key_interval, _ = struct.unpack_from("<BHHBB", data, 4)
    if (routes, frames, view_bytes, key_interval) != (10, 1200, 960, 30):
        raise ValueError(f"Unexpected archive layout: {routes}/{frames}/{view_bytes}/{key_interval}")
    streams = routes * 2
    key_count = (frames + key_interval - 1) // key_interval
    directory_end = 12 + streams * key_count * 4
    if directory_end > len(data):
        raise ValueError("Truncated keyframe directory")
    directory, p = [], 12
    for _ in range(streams):
        directory.append(struct.unpack_from("<" + "I" * key_count, data, p))
        p += key_count * 4

    cursor = directory_end
    decoded = 0
    for stream in range(streams):
        screen = bytearray(view_bytes)
        for frame in range(frames):
            record_start = cursor
            if frame % key_interval == 0 and directory[stream][frame // key_interval] != record_start:
                raise ValueError(f"Bad keyframe pointer at stream {stream}, frame {frame}")
            if cursor + 2 > len(data):
                raise ValueError("Truncated record length")
            record_length = struct.unpack_from("<H", data, cursor)[0]
            cursor += 2
            record_end = cursor + record_length
            if record_end > len(data):
                raise ValueError(f"Truncated record at stream {stream}, frame {frame}")
            covered = bytearray(view_bytes) if frame % key_interval == 0 else None
            while cursor < record_end:
                if cursor + 3 > record_end:
                    raise ValueError("Truncated patch run header")
                offset = struct.unpack_from("<H", data, cursor)[0]
                count = data[cursor + 2]
                cursor += 3
                if count == 0 or offset + count > view_bytes or cursor + count > record_end:
                    raise ValueError("Invalid patch run bounds")
                screen[offset:offset + count] = data[cursor:cursor + count]
                if covered is not None:
                    covered[offset:offset + count] = b"\x01" * count
                cursor += count
            if covered is not None and not all(covered):
                raise ValueError(f"Incomplete keyframe at stream {stream}, frame {frame}")
            decoded += 1
    if cursor != len(data):
        raise ValueError(f"{len(data) - cursor:,} unreferenced trailing archive bytes")
    return routes, frames, view_bytes, decoded

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--base", default="build/deep-passage-base.nes")
    ap.add_argument("--archive", default="assets/cave_views.bin")
    ap.add_argument("--out", default="deep-passage.nes")
    args = ap.parse_args()
    base = Path(args.base).read_bytes()
    archive = Path(args.archive).read_bytes()
    if len(base) != 16 + BANK * 2:
        raise SystemExit("Expected a 16-byte header and two 16 KiB linker banks.")
    try:
        routes, frames, view_bytes, decoded = validate_archive(archive)
    except (ValueError, struct.error) as exc:
        raise SystemExit(f"Invalid prerender archive: {exc}") from exc

    data_banks = (len(archive) + BANK - 1) // BANK
    total_banks = data_banks + 1
    if total_banks > MAX_PRG_BANKS:
        raise SystemExit(f"Archive needs {total_banks} banks; maximum is {MAX_PRG_BANKS}.")
    fixed_code = base[16 + BANK:16 + BANK * 2]
    header = bytearray(base[:16])
    header[0:4] = b"NES\x1a"
    header[4] = total_banks
    header[5] = 0
    header[6] = 0x20               # Mapper 2.
    header[7] = 0x08               # NES 2.0.
    header[8] = 0x10               # Submapper 1: no bus conflicts.
    header[9] = 0x00               # Extended PRG/CHR size bits.
    header[10] = 0x07              # 8 KiB volatile PRG RAM.
    header[11] = 0x70              # 8 KiB volatile CHR RAM.
    header[12:16] = bytes(4)

    padded = archive + bytes([0xFF]) * (data_banks * BANK - len(archive))
    output = bytes(header) + padded + fixed_code
    if len(output) != 16 + total_banks * BANK:
        raise SystemExit("Packed ROM size does not match its header.")
    Path(args.out).write_bytes(output)
    if Path(args.out).read_bytes()[16:16 + len(archive)] != archive:
        raise SystemExit("Archive bytes changed during ROM packing.")
    print(f"Validated {decoded:,} complete views ({routes} routes x {frames} frames x 2 directions).")
    print(f"Embedded {len(archive):,} losslessly delta-compressed bytes in {data_banks} switchable banks.")
    print(f"Built {args.out}: {len(output):,} bytes, NES 2.0 mapper 2 submapper 1.")

if __name__ == "__main__":
    main()
