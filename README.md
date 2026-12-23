# Deep Passage

A first-person cave-diving game for NES emulators. The renderer uses a BX3D-inspired prerendered-tile pipeline: the cave views are generated offline, then the NES streams tile IDs and uses a shared dithered CHR tile library to display them.

## Game length and image data

- **10 routes**, each containing 1,200 forward frames and 1,200 reverse-facing frames
- **24,000 prerendered views total**
- Each view is a complete **32 x 30 tilemap (960 bytes uncompressed)**
- **23,040,000 bytes** of uncompressed tilemap image data, stored losslessly as keyframes plus delta patches
- 10 gameplay updates per second; one view is decoded and uploaded every six NTSC vblanks

The archive is not a handful of sample images or a runtime-generated approximation. The build walks and decodes every record, checks all 800 keyframe directory entries, confirms every keyframe covers all 960 tiles, and verifies that the exact archive bytes are embedded in the final ROM.

The delta encoding is lossless: every patch replaces literal tile IDs at explicit tilemap offsets. A complete keyframe is stored every 30 frames, so playback and reverse-direction seeking do not depend on decoding from the beginning of a route.

## BX3D-style image pipeline

The offline prerenderer creates every view before the game starts. The cave model uses irregular tunnel bends, rolling cross-sections, strata, calcite seams, gravel, deep-water/silt, and diver torch falloff. Routes use seeded side passages with irregular spacing and short/long appearances.

The CHR generator creates a 4 KiB CHR-RAM tile set:

- 4 material families: deep water/silt, limestone, calcite, and gravel
- 4 dithered brightness levels per material
- 14 texture variants per material/shade combination
- 32 reserved HUD tiles

The 224 material tiles use ordered dithering inside their 8x8 2bpp patterns. Attribute bytes select one of four material palettes per 2x2-tile quadrant. The game does not ray-cast or generate cave geometry at runtime.

## Cartridge layout

The ROM uses **NES 2.0 mapper 2 (UxROM), submapper 1**, with bus conflicts disabled. The archive occupies switchable 16 KiB PRG banks; executable code and vectors occupy the fixed final bank. The NES 2.0 header explicitly identifies the mapper variant, PRG RAM, and CHR RAM.

The final ROM size is determined by the generated archive size. For example, an archive around 2.5 MB produces a ROM around 2.55 MB. This is smaller than the 23.04 MB raw tilemap set because the image data is losslessly delta-compressed; it still contains all 24,000 views.

## Build

Requirements: Python 3.8+, cc65/cl65, and GNU Make.

~~~sh
make
~~~

The build generates the complete DPV2 archive and CHR tile library, compiles the fixed-bank program, validates all 24,000 archive records, and packs the archive into `deep-passage.nes`.

GitHub Actions builds the ROM and uploads it as the `deep-passage-nes` artifact. It also uploads the archive and manifest as build diagnostics.

## Controls

- **D-pad left/right:** choose a route at a branch
- **A:** enter the selected route; at the end, start the next route
- **B:** turn around 180 degrees and continue in the opposite direction
- **Start:** restart at route 1

## Verification notes

The archive validation proves that every generated view is present, every keyframe pointer is valid, every delta record stays within its tilemap, and the archive bytes in the ROM match the generated source archive. A successful build does not by itself prove correct visual output in an emulator; emulator startup and playback still require visual testing.
