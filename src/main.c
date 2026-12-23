#include <stdint.h>
#include "cave_chr.h"

#define PPU_CTRL (*(volatile uint8_t*)0x2000)
#define PPU_MASK (*(volatile uint8_t*)0x2001)
#define PPU_STATUS (*(volatile uint8_t*)0x2002)
#define PPU_ADDR (*(volatile uint8_t*)0x2006)
#define PPU_DATA (*(volatile uint8_t*)0x2007)
#define JOY1 (*(volatile uint8_t*)0x4016)

#define A 0x01
#define B 0x02
#define START 0x08
#define UP 0x10
#define DOWN 0x20
#define LEFT 0x40
#define RIGHT 0x80
#define NT 0x2000
#define W 32
#define H 30
#define FPS_DIV 6

static uint8_t screen[W * H];
static uint8_t pad, old_pad, frame_tick, anim, oxygen = 99;
static uint8_t junction, choice, facing_back, moving = 1;
static uint8_t travel, node, branch_count;
static uint8_t path[32], path_side[32], path_len;
static uint8_t turn_anim;

static const uint8_t palette[32] = {
  0x0f,0x00,0x10,0x20, 0x0f,0x06,0x16,0x26,
  0x0f,0x0c,0x1c,0x2c, 0x0f,0x02,0x12,0x22,
  0x0f,0x00,0x10,0x20, 0x0f,0x06,0x16,0x26,
  0x0f,0x0c,0x1c,0x2c
};

static void addr(uint16_t a) { PPU_ADDR=(uint8_t)(a>>8); PPU_ADDR=(uint8_t)a; }
static void vblank(void) { while (!(PPU_STATUS & 0x80)) {} }
static uint8_t read_pad(void) {
  uint8_t i, v=0;
  JOY1=1; JOY1=0;
  for(i=0;i<8;i++){ v >>= 1; if(JOY1&1) v |= 0x80; }
  return v;
}
static void upload_chr(void) {
  uint16_t i;
  addr(0x0000);
  for(i=0;i<8192;i++) PPU_DATA = cave_chr[i];
}
static void upload(void) {
  uint16_t i;
  PPU_MASK=0;
  addr(NT);
  for(i=0;i<960;i++) PPU_DATA=screen[i];
  addr(0x23c0);
  /* Each attribute byte assigns four 2x2-tile quadrants. */
  for(i=0;i<64;i++) {
    uint8_t row=(uint8_t)(i>>3);
    PPU_DATA = row<3 ? 0x55 : (row<6 ? 0xaa : 0xff);
  }
  addr(0x3f00);
  for(i=0;i<32;i++) PPU_DATA=palette[i];
  PPU_MASK=0x1e;
}
static uint8_t hash8(uint8_t x,uint8_t y,uint8_t z) {
  uint8_t v=(uint8_t)(x*37u+y*19u+z*53u);
  v ^= (uint8_t)(v>>3);
  v = (uint8_t)(v*29u);
  return (uint8_t)(v^(v>>5));
}

/* Projection is built row-by-row. The passage narrows toward the horizon;
   the walls bend slightly, while a light cone reveals mineral detail. */
static void render_cave(void) {
  uint8_t x,y;
  uint8_t phase=(uint8_t)(anim + (facing_back ? 9 : 0));
  for(y=0;y<H;y++) {
    for(x=0;x<W;x++) {
      uint8_t tile=0, depth=(uint8_t)(29-y);
      int8_t bend=(int8_t)((travel>>2)&7)-3;
      int8_t curve=(int8_t)((y*3+node*5+phase)&7)-3;
      int8_t center=(int8_t)(16+bend+curve/2);
      uint8_t half=(uint8_t)(3+(y*13)/30);
      int8_t left=(int8_t)(center-half);
      int8_t right=(int8_t)(center+half);
      uint8_t n=hash8(x,y,(uint8_t)(node+phase));
      uint8_t beam=(uint8_t)(x>=(uint8_t)(center-3) && x<=(uint8_t)(center+3));
      if(y<2) {
        tile=(uint8_t)(32+(n&7));             /* dark water above */
      } else if((int8_t)x<left) {
        uint8_t band=(uint8_t)((left-(int8_t)x)>>2);
        tile=(uint8_t)(48+((n+band+depth/3)&31)); /* limestone */
      } else if((int8_t)x>right) {
        uint8_t band=(uint8_t)(((int8_t)x-right)>>2);
        tile=(uint8_t)(48+((n+band+depth/3+11)&31));
      } else if(y<9) {
        tile=(uint8_t)(80+((n+depth/2)&15));  /* roof */
      } else if(y<20) {
        tile=(uint8_t)(96+((n+phase+(beam?0:8))&15)); /* suspended silt */
      } else {
        tile=(uint8_t)(112+((n+depth/2)&15)); /* gravel floor */
      }
      /* Rock silhouettes and hanging formations break the smooth outline. */
      if(y>5 && y<16 && (x==left || x==right) && (n&3)==0) tile=144+(n&7);
      if(y>3 && y<11 && (n&31)==0 && (x>10 && x<22)) tile=152+(n&3);
      /* The diver's torch is a soft widening cone, not a flat overlay. */
      if(beam && y>8 && y<25 && (n&3)!=0) tile=(uint8_t)(160+((n+phase)&15));
      screen[(uint16_t)y*W+x]=tile;
    }
  }
  /* Diver silhouette, oxygen gauge, and tiny bubble trail. */
  screen[23*W+14]=180; screen[23*W+15]=181; screen[23*W+16]=182; screen[23*W+17]=180;
  screen[24*W+15]=183; screen[24*W+16]=184;
  screen[4*W+2]=(uint8_t)(192+(oxygen/10));
  screen[4*W+3]=(uint8_t)(192+(oxygen%10));
  screen[5*W+2]=200; screen[6*W+3]=201;
}
static void render_branch(void) {
  uint8_t x,y;
  render_cave();
  /* Two diverging dark mouths cut into the rock ahead. */
  for(y=8;y<18;y++) {
    uint8_t spread=(uint8_t)(y-8);
    for(x=0;x<7+spread/2;x++) screen[(uint16_t)y*W+x]=208+(uint8_t)((x+y)&3);
    for(x=(uint8_t)(25-spread/2);x<32;x++) screen[(uint16_t)y*W+x]=208+(uint8_t)((x+y)&3);
  }
  screen[26*W+choice*16+7]=220;
  screen[27*W+choice*16+7]=221;
}
static void render_turn(void) {
  render_cave();
  /* Turn animation changes the light direction over three 10fps steps. */
  if(turn_anim==1) {
    screen[12*W+14]=224; screen[12*W+15]=225; screen[12*W+16]=226;
  } else if(turn_anim==2) {
    screen[10*W+13]=224; screen[10*W+14]=225; screen[10*W+15]=226;
  }
}
static void enter_branch(void) {
  junction=1; moving=0; choice=0; travel=0;
}
static void update(void) {
  uint8_t pressed=(uint8_t)(pad & (uint8_t)~old_pad);
  if(pressed&START) {
    node=0; travel=0; oxygen=99; junction=0; moving=1;
    facing_back=0; path_len=0; turn_anim=0;
  }
  if(pressed&B) {
    facing_back^=1; moving=0; turn_anim=1;
  }
  if(junction) {
    if(pressed&LEFT) choice=0;
    if(pressed&RIGHT) choice=1;
    if(pressed&A) {
      if(path_len<31) { path[path_len]=node; path_side[path_len]=choice; path_len++; }
      node=(uint8_t)((node*5+choice+3)&31);
      junction=0; moving=1; travel=0;
    }
  } else if(turn_anim) {
    if(++turn_anim>2) { turn_anim=0; moving=1; }
  } else if(moving) {
    travel++;
    if(travel>=24) {
      travel=0;
      if(!facing_back && ((node%4)==2 || (node%7)==5)) enter_branch();
      else if(facing_back && path_len) {
        path_len--;
        node=path[path_len];
      } else {
        node=(uint8_t)(node+(facing_back?31:1));
      }
    }
    if(oxygen) oxygen--;
  }
  anim++;
}
void main(void) {
  uint8_t i;
  PPU_CTRL=0; PPU_MASK=0;
  vblank(); vblank();
  upload_chr();
  for(i=0;i<960;i++) screen[i]=0;
  render_cave(); upload();
  while(1) {
    vblank();
    old_pad=pad;
    pad=read_pad();
    if(++frame_tick>=FPS_DIV) {
      frame_tick=0;
      update();
      if(junction) render_branch();
      else if(turn_anim) render_turn();
      else render_cave();
      upload();
    }
  }
}
