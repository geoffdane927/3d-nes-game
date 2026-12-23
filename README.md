# Deep Passage

A first-person cave-diving game for the Nintendo Entertainment System.

## Rendering target

The game uses a 256x240 NES display, 2bpp CHR-RAM textures, and a perspective tunnel renderer. It aims for a continuous, cinematic 3D impression through a narrowing vanishing point, irregular limestone silhouettes, material-specific texture families, silt haze, gravel, and a diver's torch cone. It is not polygonal 3D: the NES has no 3D GPU, so the effect is constructed from perspective-projected tile surfaces.

Gameplay simulation advances at **10 FPS** (one gameplay update every six NTSC display frames). The PPU continues displaying at its normal refresh rate.

## Controls

- D-pad left/right: choose a branch while stopped at a junction
- A: enter the selected branch
- B: turn around 180 degrees
- Start: restart the dive

## Build

Install Python 3 and cc65, then run:

```sh
make
```

The build generates `src/cave_chr.h` (the 8 KiB CHR-RAM texture bank) and builds `deep-passage.nes`.

## Current status

This is an actively developed prototype. The rendering is tile-based and NES-native; it is not a real high-polygon mesh renderer. Build output and emulator/hardware behaviour still need verification. The cave graph, branch variety, reverse traversal, and lighting are prototype systems and will continue to be refined.
