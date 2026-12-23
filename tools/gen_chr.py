#!/usr/bin/env python3
"""Generate a compact 2 KiB NES CHR bank for Deep Passage."""
import sys
from pathlib import Path

# Each tile is a deliberately chunky 2-bit texture.  The renderer varies
# tile placement to suggest wet limestone, sediment, shadow and diver gear.
patterns = [
 [0,0,0,0,0,0,0,0],
 [0,1,1,0,1,0,1,1],
 [1,1,0,1,1,1,0,1],
 [1,0,1,1,0,1,1,0],
 [0,2,2,2,2,2,2,0],
 [2,2,0,2,2,0,2,2],
 [0,1,2,1,2,1,2,1],
 [1,2,1,2,1,2,1,2],
 [0,1,0,1,2,1,0,1],
 [1,0,1,2,1,0,1,2],
 [2,2,2,1,1,2,2,2],
 [0,3,0,0,3,0,0,0],
 [0,0,0,0,3,3,0,0],
 [0,0,0,3,3,3,3,0],
 [0,0,3,3,0,3,3,0],
 [0,3,3,3,3,3,3,0],
 [3,3,0,3,3,0,3,3],
 [3,3,3,3,3,3,3,3],
]
# Pad to 256 tiles.  Tile 0 is blank; remaining unused tiles are safe copies.
out = bytearray()
for p in patterns:
    lo = hi = 0
    for y, row in enumerate(p):
        for x in range(8):
            v = (row >> (7-x)) & 1
            lo |= (v & 1) << (7-x)
    out.extend([lo] * 8)
    out.extend([hi] * 8)
while len(out) < 8192:
    out.extend(bytes(16))
path = Path(sys.argv[1] if len(sys.argv) > 1 else "assets/cave.chr")
path.parent.mkdir(parents=True, exist_ok=True)
path.write_bytes(out[:8192])
print(f"wrote {path} ({path.stat().st_size} bytes)")
