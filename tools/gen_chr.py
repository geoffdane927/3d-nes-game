#!/usr/bin/env python3
"""Generate the 4 KiB BX3D-style cave CHR tile library."""
import sys
from pathlib import Path

BAYER = ((0, 8, 2, 10), (12, 4, 14, 6),
         (3, 11, 1, 9), (15, 7, 13, 5))

def pack_tile(pixels):
    out = bytearray()
    for plane in (0, 1):
        for y in range(8):
            bits = 0
            for x in range(8):
                bits |= ((pixels[y][x] >> plane) & 1) << (7 - x)
            out.append(bits)
    return out

def cave_tile(material, shade, variant):
    pixels = [[0] * 8 for _ in range(8)]
    for y in range(8):
        for x in range(8):
            b = BAYER[(y + variant) & 3][(x + variant * 3) & 3]
            n = (x * 37 + y * 19 + variant * 53 + material * 71) & 15
            if material == 0:
                texture = b < 3 or n == 0
            elif material == 1:
                texture = ((y + ((x + variant) // 3)) % 5 == 0) or b < 2
            elif material == 2:
                texture = ((x + y + variant) % 7 == 0) or b < 3
            else:
                texture = (n < 5) or (b < 2 and (x + y) % 3 == 0)
            value = shade
            if shade < 3 and texture:
                value += 1
            pixels[y][x] = value
    return pack_tile(pixels)

DIGITS = [
[".###..","##..##","##..##","##..##","##..##","##..##",".###..","......"],
["..##..",".###..","..##..","..##..","..##..","..##..",".####.","......"],
[".###..","##..##","....##","...##.","..##..",".##...","######","......"],
["#####.","....##","....##","..###.","....##","....##","#####.","......"],
["...##..","..###..",".####..","##.##..","######","...##..","...##..","......."],
["######","##.....","#####.","....##","....##","##..##",".####.","......"],
["..###..",".##....","##.....","#####.","##..##","##..##",".####.","......"],
["######","....##","...##..","..##...",".##....",".##....",".##....","......."],
[".####.","##..##","##..##",".####.","##..##","##..##",".####.","......"],
[".####.","##..##","##..##",".#####","....##","...##..","####...","......"]
]

def digit_tile(rows):
    pixels = [[0] * 8 for _ in range(8)]
    for y, row in enumerate(rows):
        for x, ch in enumerate(row[:6]):
            if ch == "#":
                pixels[y][x + 1] = 3
    return pack_tile(pixels)

def main():
    path = Path(sys.argv[1] if len(sys.argv) > 1 else "src/cave_chr.h")
    data = bytearray()
    # 4 materials x 4 shade levels x 14 texture variants = 224 tiles.
    for material in range(4):
        for shade in range(4):
            for variant in range(14):
                data.extend(cave_tile(material, shade, variant))
    # Tiles 224-233 are digits; 234 is blank; 235-255 are HUD symbols.
    for rows in DIGITS:
        data.extend(digit_tile(rows))
    data.extend(pack_tile([[0] * 8 for _ in range(8)]))
    data.extend(pack_tile([[3 if x in (1, 2, 5, 6) and y in (2, 3, 4, 5)
                            else 0 for x in range(8)] for y in range(8)]))
    data.extend(pack_tile([[3 if (x + y) % 2 == 0 else 0
                            for x in range(8)] for y in range(8)]))
    while len(data) < 4096:
        data.extend(pack_tile([[0] * 8 for _ in range(8)]))
    if len(data) != 4096:
        raise SystemExit("bad CHR size: %d" % len(data))
    path.parent.mkdir(parents=True, exist_ok=True)
    with path.open("w", encoding="ascii") as f:
        f.write("#ifndef CAVE_CHR_H\n#define CAVE_CHR_H\n")
        f.write("static const unsigned char cave_chr[4096] = {\n")
        for i in range(0, len(data), 16):
            f.write("  " + ",".join(str(v) for v in data[i:i + 16]) + ",\n")
        f.write("};\n#endif\n")
    print("wrote %s (4096 bytes, 256 tiles)" % path)

if __name__ == "__main__":
    main()
