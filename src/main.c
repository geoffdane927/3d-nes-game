#include <stdint.h>
#include "cave_chr.h"

#define PPU_CTRL   (*(volatile uint8_t*)0x2000)
#define PPU_MASK   (*(volatile uint8_t*)0x2001)
#define PPU_STATUS (*(volatile uint8_t*)0x2002)
#define PPU_ADDR   (*(volatile uint8_t*)0x2006)
#define PPU_SCROLL (*(volatile uint8_t*)0x2005)
#define PPU_DATA   (*(volatile uint8_t*)0x2007)
#define JOY1       (*(volatile uint8_t*)0x4016)
#define PRG_BANK   (*(volatile uint8_t*)0x8000)

#define A 0x01
#define B 0x02
#define START 0x08
#define LEFT 0x40
#define RIGHT 0x80
#define NT 0x2000
#define W 32
#define VIEW_BYTES 960
#define ROUTES 10
#define FRAMES 1200
#define KEY_INTERVAL 30
#define KEY_COUNT 40
#define FPS_DIV 6
#define DIRECTORY_OFFSET 12UL

static uint8_t screen[VIEW_BYTES];
static uint8_t pad, old_pad, frame_tick;
static uint8_t route, choice, facing_back, moving = 1, junction;
static uint16_t route_frame, stream_frame;
static uint32_t archive_pos;
static uint8_t archive_bank = 0xff;

static const uint8_t palette[32] = {
  0x0f,0x01,0x11,0x21, /* deep water */
  0x0f,0x07,0x17,0x27, /* limestone */
  0x0f,0x10,0x20,0x30, /* calcite */
  0x0f,0x06,0x16,0x26, /* gravel */
  0x0f,0x01,0x11,0x21,
  0x0f,0x07,0x17,0x27,
  0x0f,0x10,0x20,0x30,
  0x0f,0x06,0x16,0x26
};

static void addr(uint16_t a) {
  PPU_ADDR = (uint8_t)(a >> 8);
  PPU_ADDR = (uint8_t)a;
}
static void vblank(void) {
  while (!(PPU_STATUS & 0x80)) {}
}
static uint8_t read_pad(void) {
  uint8_t i, v = 0;
  JOY1 = 1; JOY1 = 0;
  for (i = 0; i < 8; ++i) {
    v >>= 1;
    if (JOY1 & 1) v |= 0x80;
  }
  return v;
}
static uint8_t is_fork_frame(uint8_t selected_route, uint16_t target) {
  uint32_t state = 0x9E3779B9UL ^ ((uint32_t)selected_route * 0x85EBCA6BUL);
  uint16_t position = 24;
  while (position < FRAMES - 18) {
    state = state * 1664525UL + 1013904223UL;
    position = (uint16_t)(position + 26u + (uint16_t)(state % 112u));
    if (position >= FRAMES - 18) break;
    if (position == target) return 1;
    if (position > target) return 0;
  }
  return 0;
}
static void archive_seek(uint32_t offset) {
  archive_pos = offset;
  archive_bank = 0xff;
}
static uint8_t archive_read(void) {
  uint8_t bank = (uint8_t)(archive_pos >> 14);
  uint16_t address = (uint16_t)(0x8000u + (uint16_t)(archive_pos & 0x3fffu));
  uint8_t value;
  if (bank != archive_bank) {
    PRG_BANK = bank;
    archive_bank = bank;
  }
  value = *(volatile uint8_t*)address;
  ++archive_pos;
  return value;
}
static uint32_t archive_read32_at(uint32_t offset) {
  uint32_t saved = archive_pos, value;
  archive_seek(offset);
  value = (uint32_t)archive_read();
  value |= (uint32_t)archive_read() << 8;
  value |= (uint32_t)archive_read() << 16;
  value |= (uint32_t)archive_read() << 24;
  archive_pos = saved;
  archive_bank = 0xff;
  return value;
}

/* Records contain (tilemap offset, run length, literal tile IDs).
   Keyframes cover all 960 tiles; intervening frames patch changed tiles. */
static void decode_record(void) {
  uint16_t length;
  uint32_t end;
  length = archive_read();
  length |= (uint16_t)archive_read() << 8;
  end = archive_pos + length;
  while (archive_pos < end) {
    uint16_t offset;
    uint8_t count, i;
    offset = archive_read();
    offset |= (uint16_t)archive_read() << 8;
    count = archive_read();
    for (i = 0; i < count; ++i) {
      uint8_t tile = archive_read();
      if (offset < VIEW_BYTES) screen[offset] = tile;
      ++offset;
    }
  }
}
static void load_stream_frame(uint8_t selected_route, uint8_t backwards,
                              uint16_t target_frame) {
  uint16_t key_frame = (uint16_t)((target_frame / KEY_INTERVAL) * KEY_INTERVAL);
  uint16_t key_number = (uint16_t)(target_frame / KEY_INTERVAL);
  uint16_t i;
  uint32_t directory = DIRECTORY_OFFSET +
    ((uint32_t)(selected_route * 2u + backwards) * KEY_COUNT + key_number) * 4UL;
  uint32_t offset = archive_read32_at(directory);
  archive_seek(offset);
  decode_record();
  for (i = (uint16_t)(key_frame + 1); i <= target_frame; ++i) decode_record();
  stream_frame = target_frame;
}
static uint8_t tile_palette(uint8_t tile) {
  if (tile >= 224) return 1;
  if (tile < 56) return 0;
  if (tile < 112) return 1;
  if (tile < 168) return 2;
  return 3;
}
static uint8_t quadrant_palette(uint8_t x, uint8_t y) {
  uint8_t a, b, c, d;
  uint8_t sum[4] = {0,0,0,0};
  /* Attribute rows 30-31 are outside the visible 30-row nametable. */
  if (y > 28) y = 28;
  a = tile_palette(screen[(uint16_t)y * W + x]);
  b = tile_palette(screen[(uint16_t)y * W + x + 1]);
  c = tile_palette(screen[(uint16_t)(y + 1) * W + x]);
  d = tile_palette(screen[(uint16_t)(y + 1) * W + x + 1]);
  ++sum[a]; ++sum[b]; ++sum[c]; ++sum[d];
  if (sum[1] > sum[0] && sum[1] >= sum[2] && sum[1] >= sum[3]) return 1;
  if (sum[2] > sum[0] && sum[2] > sum[1] && sum[2] >= sum[3]) return 2;
  if (sum[3] > sum[0] && sum[3] > sum[1] && sum[3] > sum[2]) return 3;
  return 0;
}
static void draw_hud(void) {
  uint8_t number = (uint8_t)(route + 1);
  screen[W + 1] = number >= 10 ? 225 : 234;
  screen[W + 2] = (uint8_t)(224 + (number % 10));
  screen[W + 29] = junction ? 235 : 234;
  screen[W + 30] = junction ? (uint8_t)(224 + ((choice + 1) % 10)) : 234;
}
static void upload_chr(void) {
  uint16_t i;
  addr(0x0000);
  for (i = 0; i < 4096; ++i) PPU_DATA = cave_chr[i];
}
static void upload_view(void) {
  uint16_t i;
  uint8_t row, col, value;
  PPU_MASK = 0;
  addr(NT);
  for (i = 0; i < VIEW_BYTES; ++i) PPU_DATA = screen[i];
  addr(0x23c0);
  for (i = 0; i < 64; ++i) {
    row = (uint8_t)((i >> 3) * 4);
    col = (uint8_t)((i & 7) * 4);
    value = quadrant_palette(col, row);
    value |= (uint8_t)(quadrant_palette((uint8_t)(col + 2), row) << 2);
    value |= (uint8_t)(quadrant_palette(col, (uint8_t)(row + 2)) << 4);
    value |= (uint8_t)(quadrant_palette((uint8_t)(col + 2),
                                        (uint8_t)(row + 2)) << 6);
    PPU_DATA = value;
  }
  addr(0x3f00);
  for (i = 0; i < 32; ++i) PPU_DATA = palette[i];
  /* PPU_SCROLL shares the address latch. Explicitly pin the camera at the
     top-left of $2000 instead of relying on power-on scroll register state. */
  PPU_SCROLL = 0;
  PPU_SCROLL = 0;
  PPU_MASK = 0x0a;
}
static void refresh(void) {
  draw_hud();
  upload_view();
}
static void reset_game(void) {
  route = 0;
  choice = 0;
  route_frame = 0;
  stream_frame = 0;
  facing_back = 0;
  moving = 1;
  junction = 0;
  load_stream_frame(route, facing_back, 0);
}
static void next_route(void) {
  route = (uint8_t)((route + 1) % ROUTES);
  choice = route;
  route_frame = 0;
  stream_frame = 0;
  facing_back = 0;
  moving = 1;
  junction = 0;
  load_stream_frame(route, 0, 0);
}
static void update(void) {
  uint8_t pressed = (uint8_t)(pad & (uint8_t)~old_pad);
  if (pressed & START) {
    reset_game();
  } else if (pressed & B) {
    facing_back ^= 1;
    junction = 0;
    moving = 1;
    load_stream_frame(route, facing_back,
      facing_back ? (uint16_t)(FRAMES - 1 - route_frame) : route_frame);
  } else if (junction) {
    if (pressed & LEFT) choice = (uint8_t)((choice + ROUTES - 1) % ROUTES);
    if (pressed & RIGHT) choice = (uint8_t)((choice + 1) % ROUTES);
    if (pressed & A) {
      route = choice;
      load_stream_frame(route, facing_back, stream_frame);
      junction = 0;
      moving = 1;
    }
  } else if (moving) {
    if ((!facing_back && route_frame >= FRAMES - 1) ||
        (facing_back && route_frame == 0)) {
      moving = 0;
      if (pressed & A) next_route();
    } else {
      if (facing_back) --route_frame;
      else ++route_frame;
      ++stream_frame;
      decode_record();
      if (!facing_back && is_fork_frame(route, route_frame)) {
        junction = 1;
        moving = 0;
        choice = route;
      }
    }
  } else if (pressed & A) {
    next_route();
  }
}
void main(void) {
  /* Establish deterministic PPU and mapper state before touching VRAM.
     The PPU's scroll registers are not guaranteed to power up as zero. */
  PPU_CTRL = 0x00;       /* $2000 nametable, $0000 background pattern table */
  PPU_MASK = 0x00;       /* keep rendering disabled during initialization */
  (void)PPU_STATUS;      /* reset the shared $2005/$2006 write toggle */
  vblank(); vblank();
  PPU_SCROLL = 0;
  PPU_SCROLL = 0;
  PRG_BANK = 0;          /* archive begins in switchable UxROM bank zero */
  archive_bank = 0;
  upload_chr();
  /* The first keyframe fills the complete tilemap. */
  reset_game();
  refresh();
  while (1) {
    vblank();
    old_pad = pad;
    pad = read_pad();
    if (++frame_tick >= FPS_DIV) {
      frame_tick = 0;
      update();
      refresh();
    }
  }
}
