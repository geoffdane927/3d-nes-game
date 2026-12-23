#!/usr/bin/env python3
"""Generate ten complete two-minute cave routes as paired NES views.

Each route contains 1,200 forward frames and 1,200 reverse-facing frames.
Views are 32x30 tile maps. The shared CHR library provides four material
families, four dithered brightness levels, and fourteen texture variants.
Delta frames are stored relative to the previous frame; every 30th frame
is a keyframe so the runtime can seek quickly when the diver turns around.
"""
from __future__ import annotations
import argparse, json, math, struct, time
from functools import lru_cache
from pathlib import Path

W, H = 32, 30
ROUTES, FRAMES, KEY = 10, 1200, 30
VIEW_BYTES = W * H
MAGIC = b"DPV2"

def h32(x: int, y: int, z: int) -> int:
    n = (x * 0x1f123bb5 + y * 0x5f356495 + z * 0x6c8e9cf5) & 0xffffffff
    n ^= n >> 15
    n = (n * 0x2c1b3c6d) & 0xffffffff
    n ^= n >> 12
    return n & 0xffffffff

@lru_cache(maxsize=None)
def fork_positions(route: int) -> tuple[int, ...]:
    """Deterministic, irregular fork locations shared with the NES runtime."""
    state = (0x9E3779B9 ^ (route * 0x85EBCA6B)) & 0xFFFFFFFF
    position = 24
    forks = []
    while position < FRAMES - 18:
        state = (state * 1664525 + 1013904223) & 0xFFFFFFFF
        position += 26 + (state % 112)
        if position < FRAMES - 18:
            forks.append(position)
    return tuple(forks)

def fork_span(route: int, position: int) -> int:
    return 8 + ((h32(route, position, 0xB12A) >> 8) % 22)

def render(route: int, frame: int, backwards: bool) -> bytes:
    # Reverse streams are stored in travel order: far end back to entrance.
    pos = FRAMES - 1 - frame if backwards else frame
    t = pos / (FRAMES - 1)
    seed = route * 97 + 13
    out = bytearray(VIEW_BYTES)
    # Several incommensurate bends make the passage snake, kink, and roll
    # instead of following a repeated smooth sine-wave tube.
    bend = (0.27 * math.sin(t * 18.0 + route * 1.7) +
            0.13 * math.sin(t * 47.0 + route * 2.9) +
            0.07 * math.sin(t * 91.0 + route * 0.7))
    bend2 = (0.14 * math.sin(t * 12.5 + route * 2.1) +
             0.09 * math.sin(t * 31.0 + route * 1.3))
    roll = 0.18 * math.sin(t * 14.0 + route * 2.6) + 0.07 * math.sin(t * 39.0 + route)
    torch_x = 0.08 * math.sin(pos * 0.035 + route)
    torch_y = 0.05 * math.sin(pos * 0.027 + route * 2)
    forks = fork_positions(route)
    active_fork = next((fp for fp in forks if fp <= pos < fp + fork_span(route, fp)), None)
    fork_side = -1 if active_fork is not None and (h32(route, active_fork, 0x51DE) & 1) == 0 else 1
    cross_scale = 0.91 + 0.08 * math.sin(t * 8.0 + route)
    wall_base = (0.70 + 0.045 * math.sin(t * 21.0 + route * 1.2) +
                 0.025 * math.sin(t * 57.0 + route * 2.4))
    for y in range(H):
        sy = (14.5 - y) / 13.0
        for x in range(W):
            sx = (x - 15.5) / 15.0
            if backwards:
                sx = -sx
            xx = sx - bend - (0.11 + roll * 0.30) * sy
            yy = sy - bend2 + roll * sx * 0.24
            radial = math.sqrt((xx * cross_scale) ** 2 + (yy * 0.78) ** 2)
            angle = math.atan2(yy, xx)
            ridge = (0.045 * math.sin(angle * 7 + pos * .011 + seed) +
                     0.025 * math.sin(angle * 13 - pos * .017) +
                     0.018 * math.sin(angle * 3 + pos * .043 + route))
            wall_r = wall_base + ridge
            if radial < wall_r:
                depth = min(15.0, 1.8 / max(0.045, wall_r - radial))
                grain = h32(x, y, seed)
                haze = max(0.0, 1.0 - depth / 17.0)
                shade = int(0.12 + haze * 1.25 + (grain & 3) * .12)
                material = 0
                # Silhouetted ceiling teeth and floor rubble break the tube
                # outline and give the diver recognizable cave landmarks.
                tooth = (x + route * 3 + pos // 60) % 13
                if y < 8 and tooth == 0 and y < 2 + ((x + route) % 4):
                    material = 2
                    shade = 2
                elif y > 20 and (x + route * 5 + pos // 75) % 15 == 0 and y > 26 - ((x * 3 + route) % 5):
                    material = 3
                    shade = 1
            else:
                depth = max(0.7, 1.25 / max(0.10, radial - wall_r + .08))
                grain = h32(x * 3, y * 2, seed)
                strata = abs(math.sin(angle * 8 + pos * .018 + seed) +
                             .28 * math.sin(angle * 17 - pos * .009))
                if strata > 1.02:
                    material = 2
                elif y > 21 and (grain & 7) < 3:
                    material = 3
                else:
                    material = 1
                beam = max(0.0, 1.0 - abs(sx - torch_x) * .82 -
                           abs(sy - torch_y) * .43)
                falloff = max(0.0, 1.0 - depth / 13.0)
                shade = int(.12 + beam * falloff * 3.05 + ((grain >> 5) & 3) * .13)
            shade = max(0, min(3, shade))
            # Irregular side passages are cut into the rock for a short,
            # independently seeded span. Their side and duration vary per fork.
            if active_fork is not None and 7 <= y <= 21:
                if fork_side < 0 and x < 9:
                    material = 0
                    shade = 0
                elif fork_side > 0 and x > 22:
                    material = 0
                    shade = 0
            variant = (h32(x, y, seed + material) >> 8) % 14
            out[y * W + x] = material * 56 + shade * 14 + variant
    # Tiny torch sparkle/bubble detail is baked into the frame.
    bx = 15 + ((pos // 37 + route) % 3) - 1
    for by in range(3):
        out[(5 + by) * W + bx] = 3 * 14 + ((pos + by) % 14)
    return bytes(out)

def encode_patch(previous: bytes | None, current: bytes) -> bytes:
    out = bytearray()
    if previous is None:
        # Four full-image literal runs make a complete keyframe.
        for start in range(0, len(current), 255):
            chunk = current[start:start + 255]
            out.extend(struct.pack("<HB", start, len(chunk)))
            out.extend(chunk)
        return bytes(out)
    i = 0
    while i < len(current):
        if current[i] == previous[i]:
            i += 1
            continue
        start = i
        i += 1
        # Include gaps of one or two unchanged tiles to reduce run headers.
        while i < len(current) and i - start < 255:
            if current[i] == previous[i]:
                gap = 0
                while (i + gap < len(current) and
                       current[i + gap] == previous[i + gap] and gap < 3):
                    gap += 1
                if gap == 3 or i + gap >= len(current) or i - start + gap > 255:
                    break
                i += gap
            else:
                i += 1
        chunk = current[start:i]
        if not chunk or len(chunk) > 255:
            raise ValueError("delta patch run is outside the 1..255 byte range")
        out.extend(struct.pack("<HB", start, len(chunk)))
        out.extend(chunk)
    return bytes(out)

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--routes", type=int, default=ROUTES)
    ap.add_argument("--frames", type=int, default=FRAMES)
    ap.add_argument("--out", default="assets/cave_views.bin")
    ap.add_argument("--manifest", default="assets/cave_views.json")
    args = ap.parse_args()
    if args.routes != ROUTES or args.frames != FRAMES:
        raise SystemExit("This cartridge layout is fixed at 10 routes x 1200 frames.")
    started = time.perf_counter()
    streams = ROUTES * 2
    key_count = (FRAMES + KEY - 1) // KEY
    header_size = 12 + streams * key_count * 4
    blob = bytearray(header_size)
    blob[:4] = MAGIC
    struct.pack_into("<BHHBB", blob, 4, ROUTES, FRAMES, VIEW_BYTES, KEY, 0)
    key_offsets = [[0] * key_count for _ in range(streams)]
    max_patch = 0
    for route in range(ROUTES):
        for direction in range(2):
            stream = route * 2 + direction
            previous = None
            for frame in range(FRAMES):
                current = render(route, frame, bool(direction))
                if frame % KEY == 0:
                    key_offsets[stream][frame // KEY] = len(blob)
                    patch = encode_patch(None, current)
                else:
                    patch = encode_patch(previous, current)
                max_patch = max(max_patch, len(patch))
                blob.extend(struct.pack("<H", len(patch)))
                blob.extend(patch)
                previous = current
            print("route %02d/10 %s complete" %
                  (route + 1, "backward" if direction else "forward"))
    # Header directory stores absolute offsets for each 30-frame keyframe.
    p = 12
    for stream in range(streams):
        for offset in key_offsets[stream]:
            struct.pack_into("<I", blob, p, offset)
            p += 4
    out = Path(args.out)
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_bytes(blob)
    elapsed = time.perf_counter() - started
    manifest = {
        "format": "DPV2", "routes": ROUTES, "frames_per_route": FRAMES,
        "seconds_per_route_at_10fps": FRAMES / 10,
        "total_gameplay_minutes": ROUTES * FRAMES / 600,
        "gameplay_fps": 10, "views": streams * FRAMES,
        "views_per_route": FRAMES * 2, "tilemap": [W, H],
        "chr_tiles": 256, "chr_bytes": 4096, "dither_shades": 4,
        "materials": ["deep water/silt", "stratified limestone",
                      "calcite seams", "gravel/rubble"],
        "keyframe_interval": KEY, "archive_bytes": len(blob),
        "uncompressed_tilemap_bytes": streams * FRAMES * VIEW_BYTES,
        "max_patch_bytes": max_patch, "render_seconds": round(elapsed, 2),
        "under_10_minute_generation": elapsed < 600,
        "directory_entries": streams * key_count
    }
    Path(args.manifest).write_text(json.dumps(manifest, indent=2), encoding="utf-8")
    print("Built %s prerendered views (%s bytes) in %.1fs" %
          (format(streams * FRAMES, ","), format(len(blob), ","), elapsed))

if __name__ == "__main__":
    main()
