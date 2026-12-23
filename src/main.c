#include <stdint.h>

#define PPU_CTRL   (*(volatile uint8_t*)0x2000)
#define PPU_MASK   (*(volatile uint8_t*)0x2001)
#define PPU_STATUS (*(volatile uint8_t*)0x2002)
#define PPU_ADDR   (*(volatile uint8_t*)0x2006)
#define PPU_DATA   (*(volatile uint8_t*)0x2007)
#define JOY1       (*(volatile uint8_t*)0x4016)
#define JOY2       (*(volatile uint8_t*)0x4017)

#define BTN_A      0x01
#define BTN_B      0x02
#define BTN_START  0x08
#define BTN_UP     0x10
#define BTN_DOWN   0x20
#define BTN_LEFT   0x40
#define BTN_RIGHT  0x80

#define NT 0x2000
#define WIDTH 32
#define HEIGHT 30
#define VIEW_TOP 3
#define VIEW_BOTTOM 25

static uint8_t frame[WIDTH * HEIGHT];
static uint8_t last_pad;
static uint8_t pad;
static uint8_t junction;
static uint8_t choice;
static uint8_t facing_back;
static uint8_t depth;
static uint8_t tick;
static uint8_t oxygen = 99;
static uint8_t visited[16];
static uint8_t node = 0;

static const uint8_t palette[32] = {
  0x0f,0x0c,0x1c,0x2c, 0x0f,0x00,0x10,0x20,
  0x0f,0x02,0x12,0x22, 0x0f,0x06,0x16,0x26,
  0x0f,0x0c,0x1c,0x2c, 0x0f,0x00,0x10,0x20,
  0x0f,0x02,0x12,0x22, 0x0f,0x06,0x16,0x26
};

static void ppu_addr(uint16_t a) { PPU_ADDR = (uint8_t)(a >> 8); PPU_ADDR = (uint8_t)a; }
static void wait_vblank(void) { while (!(PPU_STATUS & 0x80)) {} }
static void ppu_off(void) { PPU_MASK = 0; }
static void ppu_on(void) { PPU_CTRL = 0x90; PPU_MASK = 0x1e; }

static uint8_t read_pad(void) {
  uint8_t i, v = 0;
  JOY1 = 1; JOY1 = 0;
  for (i = 0; i < 8; ++i) { v >>= 1; if (JOY1 & 1) v |= 0x80; }
  return v;
}

static void put_text(uint8_t x, uint8_t y, const char *s) {
  uint16_t a = (uint16_t)(NT + (uint16_t)y * 32 + x);
  ppu_addr(a);
  while (*s) PPU_DATA = (uint8_t)(*s++ - 32);
}

static void upload_screen(void) {
  uint16_t i;
  ppu_off();
  ppu_addr(NT);
  for (i = 0; i < WIDTH * HEIGHT; ++i) PPU_DATA = frame[i];
  ppu_addr(0x23c0);
  for (i = 0; i < 64; ++i) PPU_DATA = 0;
  ppu_addr(0x3f00);
  for (i = 0; i < 32; ++i) PPU_DATA = palette[i];
  ppu_on();
}

static void text_to_frame(uint8_t x, uint8_t y, const char *s) {
  while (*s && x < 32) frame[(uint16_t)y * 32 + x++] = (uint8_t)(*s++ - 32);
}

/* A perspective tunnel: the projected passage widens toward the diver.
   Tile variation and irregular edges give the limestone walls depth. */
static void draw_cave(void) {
  uint8_t x, y;
  for (y = 0; y < HEIGHT; ++y) {
    for (x = 0; x < WIDTH; ++x) {
      uint8_t t = 0;
      if (y < VIEW_TOP || y > 27) t = 0;
      else {
        uint8_t d = (uint8_t)(y - VIEW_TOP);
        uint8_t half = (uint8_t)(3 + d * 1);
        uint8_t left = (uint8_t)(16 - half + ((y + node * 3) % 4 == 0));
        uint8_t right = (uint8_t)(16 + half - ((y + node) % 5 == 0));
        if (x < left) t = ((x + y + node) & 3) ? 1 : 2;       /* rock wall */
        else if (x > right) t = ((x * 3 + y + node) & 3) ? 1 : 3;
        else if (y < 12) t = ((x + y) & 3) ? 4 : 5;           /* ceiling */
        else if (y < 18) t = ((x + y + depth) & 3) ? 6 : 7;   /* water haze */
        else t = ((x + y + depth) & 3) ? 8 : 9;               /* sandy floor */
        if (y > 20 && (x == left || x == right)) t = 10;      /* wet edge */
        if (((x * 13 + y * 7 + node * 11) & 63) == 0 && t < 4) t = 11;
      }
      frame[(uint16_t)y * 32 + x] = t;
    }
  }
  /* A small diver silhouette remains fixed in the foreground. */
  frame[22 * 32 + 15] = 12; frame[22 * 32 + 16] = 13;
  frame[23 * 32 + 14] = 14; frame[23 * 32 + 15] = 15; frame[23 * 32 + 16] = 16; frame[23 * 32 + 17] = 14;
  text_to_frame(1, 1, "DEEP PASSAGE");
  text_to_frame(23, 1, "O2");
  frame[1 * 32 + 26] = (uint8_t)(oxygen / 10 + 16);
  frame[1 * 32 + 27] = (uint8_t)(oxygen % 10 + 16);
}

static void draw_junction(void) {
  draw_cave();
  /* Branch mouths are dark openings in the vanishing wall. */
  frame[10 * 32 + 7] = 17; frame[11 * 32 + 6] = 17; frame[12 * 32 + 7] = 17;
  frame[10 * 32 + 24] = 17; frame[11 * 32 + 25] = 17; frame[12 * 32 + 24] = 17;
  text_to_frame(5, 26, "CHOOSE A PASSAGE");
  text_to_frame(4, 28, choice ? " LEFT <   RIGHT >" : "< LEFT   RIGHT >");
  text_to_frame(4, 29, "A:ENTER  B:TURN BACK");
}

static void draw_turnaround(void) {
  uint8_t x, y;
  draw_cave();
  /* Reversed perspective cue: a receding pool of light behind the diver. */
  for (y = 5; y < 17; ++y) for (x = 11; x < 21; ++x)
    if (((x + y + tick) & 3) == 0) frame[(uint16_t)y * 32 + x] = 6;
  text_to_frame(8, 26, facing_back ? "FACING BACK" : "FACING ON");
}

static void new_junction(void) { junction = 1; choice = 0; depth = 0; }

static void update_game(void) {
  uint8_t pressed = (uint8_t)(pad & (uint8_t)~last_pad);
  if (pressed & BTN_START) { junction = 0; depth = 0; oxygen = 99; node = 0; facing_back = 0; }
  if (pressed & BTN_B) { facing_back ^= 1; tick = 0; }
  if (junction) {
    if (pressed & BTN_LEFT) choice = 0;
    if (pressed & BTN_RIGHT) choice = 1;
    if (pressed & BTN_A) {
      node = (uint8_t)((node * 3 + choice + 1) & 15);
      visited[node] = 1; junction = 0; depth = 0;
    }
  } else {
    if (++tick >= 3) {
      tick = 0;
      if (depth < 24) ++depth;
      else if ((node % 3) == 1) new_junction();
      else { depth = 0; node = (uint8_t)((node + (facing_back ? 15 : 1)) & 15); }
      if (oxygen) --oxygen;
    }
    if (pressed & BTN_A) { depth = 0; }
  }
}

void main(void) {
  uint8_t i;
  PPU_CTRL = 0; PPU_MASK = 0;
  wait_vblank(); wait_vblank();
  for (i = 0; i < 32; ++i) palette[i] ;
  junction = 0; depth = 0; tick = 0;
  draw_cave(); upload_screen();
  while (1) {
    wait_vblank();
    last_pad = pad; pad = read_pad();
    update_game();
    if (junction) draw_junction();
    else if (pressed_placeholder) { draw_turnaround(); }
    else draw_cave();
    upload_screen();
  }
}
