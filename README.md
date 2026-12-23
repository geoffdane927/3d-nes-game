# Deep Passage

A first-person cave-diving game for NES emulators. The renderer is inspired by the pre-rendered-tile approach used by BX3D: cave views are generated offline, then the NES streams tile IDs and uses a shared dithered CHR tile library to display them.

## Game length and frame rate

- **10 separate routes**
- **2 minutes per route** at the target 10 gameplay updates per second
- **1,200 frames per route**
- **Two directional image streams per route** (forward and backward)
- **24,000 prerendered views total**
- **10 FPS:** one new prerendered view is decoded and uploaded every six NTSC vblanks

Completing all ten routes takes 20 minutes of movement time. Branch stops pause the route until the player chooses a route.

## BX3D-style image pipeline

The offline prerenderer creates the full set of views before the game starts. Each view is a 32x30 NES tile map. The cave model uses layered, irregular tunnel bends and rolling cross-sections, strata, calcite seams, gravel, deep-water/silt, and diver torch falloff. Each route has a seeded sequence of roughly a dozen side forks; spacing varies from very close together to widely separated, and each side passage remains visible for a short randomized span.

The CHR generator creates a 4 KiB CHR-RAM tile set:

- 4 material families: deep water/silt, limestone, calcite, and gravel
- 4 dithered brightness levels per material
- 14 texture variants per material/shade combination
- 32 reserved HUD tiles

The 224 material tiles use ordered dithering inside their 8x8 2bpp patterns. Attribute bytes select one of four material palettes for each 2x2-tile quadrant. The game does not ray-cast or draw cave geometry at runtime.

The view archive uses delta patches between adjacent frames and a complete keyframe every 30 frames. This keeps the 24,000-view archive small while allowing a quick seek when the diver turns around.

## Emulator cartridge layout

The build packs the archive into switchable 16 KiB PRG banks and places the game code in the fixed final bank. It uses **mapper 2 (UxROM)** and CHR RAM. The generated image is intended for an NES emulator; this large banked cartridge is not intended as a standard small NROM cartridge or as a verified physical-cartridge build.

The archive is around 1.7 MiB in the current generator benchmark, so the finished ROM is larger than a normal NROM game but remains within the mapper-2 bank limit.

## Build

Requirements:

- Python 3.8 or newer
- cc65 / cl65
- GNU Make

Run:

~~~sh
make
~~~

The build:
1. Generates all 24,000 paired directional views and the DPV2 archive.
2. Generates the 256-tile, 4 KiB CHR tile library.
3. Compiles the fixed-bank game code using cfg/nes_uxrom.cfg.
4. Packs the archive into the switchable UxROM banks to create deep-passage.nes.

The generator uses only the Python standard library. In a benchmark run, it generated the complete archive in about 57 seconds, comfortably below the ten-minute limit. Actual time and archive size vary by computer.

## Controls

- **D-pad left/right:** at a branch, choose one of the ten routes
- **A:** enter the selected route; at the end of a route, start the next route
- **B:** turn around 180 degrees and continue in the opposite direction
- **Start:** restart at route 1

Many branches appear at irregular intervals throughout each route. Some forks are close together and some side passages are only briefly visible. At a fork, use left/right to choose a route and A to continue; leaving the current route selected continues straight.

## Runtime details and verification status

The game reads DPV2 records directly from the mapper-2 bank window, applies each delta patch to a 960-byte tile map, builds the NES attribute table, and uploads the view. Direction changes seek to the nearest 30-frame keyframe and decode forward to the requested position.

The offline generator and archive decoder have been exercised: sampled keyframes and delta frames from both directions decode back to the exact generated tile maps. The complete archive benchmark produced 24,000 views in about 57 seconds.

**The GitHub Actions workflow compiles the ROM and validates its iNES header and output size. Emulator playback still needs a manual test.** The custom UxROM linker layout, startup code, and mapper-2 bank switching still need a real make build and emulator test. The visual is a carefully textured NES tile-rendered cave, not a full-colour photograph or a polygon renderer.

<!-- CI verification branch -->
