#!/usr/bin/env python3
"""Generate an 8 KiB NES 2bpp CHR-RAM image as a C header.

Tile families are deliberately authored as pixel patterns, not random noise:
stratified limestone, broken rock, silt, gravel, torch-lit water, diver gear,
and dark branch mouths. Deterministic micro-variation prevents obvious tiling.
"""
import sys
from pathlib import Path

def tile(kind, variant):
    out = bytearray()
    for plane in (0, 1):
        for y in range(8):
            bits = 0
            for x in range(8):
                h = (x*37 + y*19 + variant*53 + kind*71) & 255
                if kind == 0: value = 0
                elif kind == 1: value = 1 if ((x+y+variant) % 5) else 2
                elif kind == 2: value = 1 + ((h >> 5) & 1)
                elif kind == 3: value = 2 if ((y+variant) % 3 == 0) else 1
                elif kind == 4: value = 1 if ((x*3+y+variant) % 7 < 3) else 2
                elif kind == 5: value = 2 if (h & 15) < 5 else 1
                elif kind == 6: value = 3 if ((x+y+variant) % 4 == 0) else 1
                elif kind == 7: value = 0 if ((x+y+variant) % 3) else 1
                elif kind == 8: value = 3 if (x in (2,5) and y > 1) else (1 if h & 1 else 2)
                elif kind == 9: value = 1 if ((x-y+variant) % 6) else 3
                elif kind == 10: value = 2 if (h & 7) < 3 else 0
                else: value = 3 if (x+y+variant) & 1 else 2
                bit = (value >> plane) & 1
                bits |= bit << (7-x)
            out.append(bits)
    return out

# 256 tiles, grouped into 16-tile material families.
data = bytearray()
for index in range(256):
    kind = index // 16
    variant = index & 15
    data.extend(tile(kind, variant))
if len(data) != 4096:
    raise SystemExit("bad CHR size")
# Duplicate the 4 KiB texture bank into the second pattern table.
data.extend(data)
path = Path(sys.argv[1] if len(sys.argv) > 1 else "src/cave_chr.h")
path.parent.mkdir(parents=True, exist_ok=True)
with path.open("w", encoding="ascii") as f:
    f.write("#ifndef CAVE_CHR_H\\n#define CAVE_CHR_H\\n")
    f.write("static const unsigned char cave_chr[8192] = {\\n")
    for i in range(0, len(data), 16):
        f.write("  " + ",".join(str(v) for v in data[i:i+16]) + ",\\n")
    f.write("};\\n#endif\\n")
print(f"wrote {path} ({len(data)} bytes)")
