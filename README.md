# Deep Passage

A cave-diving adventure for the Nintendo Entertainment System, built with cc65.

## Concept

Explore a submerged cave from a forward-facing pseudo-3D perspective. Movement advances smoothly through the passage. At junctions, forward motion stops and the diver must choose a branch. The diver can turn around and retrace the cave.

## Build

Install [cc65](https://cc65.github.io/), then run:

```sh
make
```

This produces `deep-passage.nes`.

## Controls

- D-pad: steer/select a branch at junctions
- A: confirm the selected branch
- B: turn around 180 degrees
- Start: begin/restart

The renderer is designed for the NES PPU and uses a low-resolution perspective tunnel built from tile graphics, rather than requiring a modern 3D GPU.

## Status

Early playable engine prototype. Hardware/emulator testing is still required.
