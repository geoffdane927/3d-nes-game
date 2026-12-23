#!/usr/bin/env python3
"""Pack the prerender archive into a mapper-2 UxROM cartridge image."""
import argparse
from pathlib import Path

BANK = 16 * 1024
MAX_PRG_BANKS = 255  # iNES 1.0 byte 4; last bank is the fixed code bank.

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
    if archive[:4] != b"DPV2":
        raise SystemExit("The asset archive is not a DPV2 cave-view archive.")
    data_banks = (len(archive) + BANK - 1) // BANK
    total_banks = data_banks + 1
    if total_banks > MAX_PRG_BANKS:
        raise SystemExit("Archive exceeds the mapper-2 4 MiB PRG bank limit.")
    # The custom linker places all executable code in the final fixed bank.
    fixed_code = base[16 + BANK:16 + BANK * 2]
    header = bytearray(base[:16])
    header[0:4] = b"NES\x1a"
    header[4] = total_banks
    header[5] = 0                 # CHR RAM; the game uploads its 4 KiB tile set.
    header[6] = 0x20              # Mapper 2 (UxROM), horizontal mirroring.
    header[7] = 0x00
    header[8] = 1                 # 8 KiB PRG RAM for cc65's data/stack.
    header[9] = 0
    header[10] = 0
    header[11] = 0
    padded = archive + bytes([0xff]) * (data_banks * BANK - len(archive))
    output = bytes(header) + padded + fixed_code
    Path(args.out).write_bytes(output)
    print("Packed %d archive banks + 1 fixed code bank: %s (%s bytes)" %
          (data_banks, args.out, format(len(output), ",")))

if __name__ == "__main__":
    main()
