# Deep Passage

A first-person NES cave-diving game prototype.

## Pre-rendered cave system

`tools/prerender_cave.py` is an offline 3D cave renderer. It ray-marches a procedurally generated limestone cave and creates **two separate views per cave place**: looking forward and looking backward. The camera position, tunnel curvature, pockets, rock ribs, mineral seams, silt, and torch falloff are baked into the view data before the game runs.

The output is a compact RLE stream of 32x30 NES tile-map views. The default build generates 64 places (128 views). The intended route duration is 10 minutes: 64 places at approximately 9.375 seconds per place, with gameplay logic targeting 10 updates per second. Adjust the number of places with `CAVE_PLACES`.

Run the offline renderer separately:

```sh
python tools/prerender_cave.py --places 64
```

Or generate the assets as part of the build:

```sh
make
```

The generator uses only the Python standard library and is designed to complete in seconds, not minutes. Its manifest records the exact compressed sizes and render duration.

## Controls

- D-pad left/right: choose a branch while stopped at a junction
- A: enter the selected branch
- B: turn around 180 degrees
- Start: restart

## Hardware reality and current integration status

The prerenderer is an offline asset-generation stage, not a runtime polygon renderer. The NES displays the baked views as tile graphics. The current game source is still an early prototype and does **not yet stream the generated DPV1 view archive into the PPU**. That requires a banked-ROM mapper layout and a runtime RLE decoder; the current `-t nes` build is the small default cartridge target and cannot simply hold the full view archive. The next integration step is the mapper/bank-switching implementation.

The generated views are 32x30 tile maps, not full-colour photographs. The NES is limited to 2bpp tile graphics and its palette/attribute rules. No emulator or hardware verification is claimed yet.
