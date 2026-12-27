#include "wide/partner.h"
#include "wide/wide.h"
#include "game/heroes.h"
#include "game/syms.h"
#include "hw/render.h"
#include <string.h>

enum { BOX = HERO_ROOM, HALF = BOX / 2, PLAY_TOP = 16, SPECIAL_OBJECTS = 0x14 };

// A special object's picture around its position (HALF, HALF): 0 clear, else palette << 2 | colour
typedef struct { uint8_t px[BOX][BOX]; bool under_bg[BOX][BOX]; } Picture;

static uint8_t at(const uint8_t *rom, size_t size, int bank, unsigned a) {
  size_t o = (size_t)bank * 0x4000 + (a & 0x3fff);
  return o < size ? rom[o] : 0;
}
static unsigned word(const uint8_t *rom, size_t size, int bank, unsigned a) { return at(rom, size, bank, a) | at(rom, size, bank, a + 1) << 8; }

// As getSpecialObjectGraphicsFrame and drawObject: the frame names a sprite layout and its tiles.
static bool picture_of(const PlayerSprite *sp, bool seasons, const uint8_t *rom, size_t size, int palette, Picture *p) {
  memset(p, 0, sizeof *p);
  if (!sp->visible || sp->id >= SPECIAL_OBJECTS) return false;
  bool eu = size > 0x142 && rom[0x142] == 'P';
  int tables = SYMBANK(specialObjectGraphicsTable);
  unsigned gfx = word(rom, size, tables, SYM(specialObjectGraphicsTable) + sp->id * 2u) + sp->frame * 3u;
  unsigned oam = word(rom, size, tables, word(rom, size, tables, SYM(specialObjectOamDataTable) + sp->id * 2u) + at(rom, size, tables, gfx) * 2u);
  unsigned src = word(rom, size, tables, gfx + 1);
  if (!src) return false;
  int tiles = (eu ? 0x1c : 0x1a) + (int)(src & 1), layout = (seasons ? 0x12 : 0x13);
  unsigned base = src & 0x3fe0;
  int n = at(rom, size, layout, oam);
  if (n > 16) return false;
  for (int i = n - 1; i >= 0; i--) {                    // the first sprite is on top
    unsigned e = oam + 1 + (unsigned)i * 4;
    int top = (int8_t)at(rom, size, layout, e) - 16 + HALF, left = (int8_t)at(rom, size, layout, e + 1) - 8 + HALF;
    unsigned tile = at(rom, size, layout, e + 2) & 0xfe;
    uint8_t attr = at(rom, size, layout, e + 3) ^ sp->oam_flags;
    for (int y = 0; y < 16; y++) {
      unsigned row = base + tile * 16 + (unsigned)(attr & 0x40 ? 15 - y : y) * 2;
      uint8_t lo = at(rom, size, tiles, row), hi = at(rom, size, tiles, row + 1);
      for (int x = 0; x < 8; x++) {
        int bit = attr & 0x20 ? x : 7 - x, c = (hi >> bit & 1) << 1 | (lo >> bit & 1), py = top + y, px = left + x;
        if (!c || py < 0 || py >= BOX || px < 0 || px >= BOX) continue;
        p->px[py][px] = (uint8_t)((palette >= 0 && !(attr & 7) ? palette : attr & 7) << 2 | c);
        p->under_bg[py][px] = (attr & 0x80) != 0;
      }
    }
  }
  return true;
}

// A colour of our own, as far faded to white or black as the game's are now: its first palette is 0x7fff, 0, 0x22a2, 0x475f.
static uint16_t faded(const uint8_t *pal, int c) {
  static const int usual = 0x475f;
  int black = pal[2] | pal[3] << 8, skin = pal[6] | pal[7] << 8, out = 0;
  for (int k = 0; k < 15; k += 5) {
    int v = (c >> k & 31) + (black >> k & 31), down = black ? 0 : (usual >> k & 31) - (skin >> k & 31);
    v -= down > 0 ? down : 0;
    out |= (v < 0 ? 0 : v > 31 ? 31 : v) << k;
  }
  return (uint16_t)out;
}

static void put(uint8_t *out, const uint8_t *pal, uint8_t v) {
  uint16_t c = v >> 2 >= HERO_COLOURS ? faded(pal, hero_colour(v >> 2, v & 3)) : (uint16_t)(pal[(v >> 2) * 8 + (v & 3) * 2] | pal[(v >> 2) * 8 + (v & 3) * 2 + 1] << 8);
  uint8_t r = c & 31, g = c >> 5 & 31, b = c >> 10 & 31;
  out[0] = (uint8_t)(r << 3 | r >> 2); out[1] = (uint8_t)(g << 3 | g >> 2); out[2] = (uint8_t)(b << 3 | b >> 2);
}

static bool as_link(uint8_t id) { return !id || id == 8 || id == 9; }              // and no Octorok, or whatever a ring makes of him
static void wear(Picture *p, const PlayerSprite *sp, int hero, int direction) {
  bool under = false;
  if (!hero || !as_link(sp->id)) return;
  for (int y = 0; y < BOX; y++) for (int x = 0; x < BOX; x++) under |= p->under_bg[y][x];
  hero_wear(hero, sp->id, sp->frame, direction, (sp->oam_flags & 7) > 2, p->px);
  memset(p->under_bg, under, sizeof p->under_bg);
}

enum { POSES = 3 };
static struct { PlayerSprite sprite; int direction; } link_now[POSES];        // the last is of now; the picture on the screen is of the frame before
static Picture me;

// Is this the pose that the sprites from this one on show? Two steps of a walk have the same tiles, turned round or with others' pixels in them, and with the
// wrong one he would stand beside his place. Then *cy, *cx: his place on the screen.
static bool pose_on_screen(const GBSample *s, bool seasons, const uint8_t *rom, size_t size, const PlayerSprite *sp, int first, int *cy, int *cx) {
  if (!sp->visible || sp->id >= SPECIAL_OBJECTS) return false;
  int tables = SYMBANK(specialObjectGraphicsTable), layout = seasons ? 0x12 : 0x13, d = s->line_drawn[FB_H / 2] & 1, shown = 0;
  unsigned gfx = word(rom, size, tables, SYM(specialObjectGraphicsTable) + sp->id * 2u) + sp->frame * 3u, src = word(rom, size, tables, gfx + 1);
  unsigned oam_at = word(rom, size, tables, word(rom, size, tables, SYM(specialObjectOamDataTable) + sp->id * 2u) + at(rom, size, tables, gfx) * 2u);
  int bank = (size > 0x142 && rom[0x142] == 'P' ? 0x1c : 0x1a) + (int)(src & 1), n = at(rom, size, layout, oam_at);
  const uint8_t *oam = s->drawn_oam[d];
  if (!src || n > 16) return false;
  for (int i = first; i < 40; i++) {
    const uint8_t *e = oam + i * 4;
    if (!e[0] || e[0] >= 160 || !link_tile(e[2], e[3])) continue;
    bool fits = false;
    for (int k = 0; k < n && !fits; k++) {
      unsigned l = oam_at + 1 + (unsigned)k * 4, tile = at(rom, size, layout, l + 2) & 0xfe;
      int y = e[0] - (int8_t)at(rom, size, layout, l), x = (e[1] > 200 ? e[1] - 256 : e[1]) - (int8_t)at(rom, size, layout, l + 1);
      if (0x70 + tile != (e[2] & 0xfe) || ((at(rom, size, layout, l + 3) ^ sp->oam_flags ^ e[3]) & 0x60) || (shown && (y != *cy || x != *cx))) continue;
      fits = true;
      for (unsigned b = 0; b < 32 && fits; b++) fits = s->drawn_vram[d][1][(e[2] & 0xfe) * 16 + b] == at(rom, size, bank, (src & 0x3fe0) + tile * 16 + b);
      if (fits) { *cy = y; *cx = x; }
    }
    if (!fits) return false;
    shown++;
  }
  return shown > 0;
}

// Where the game would have put Link's sprites tells where he is, also while the screen scrolls, and what is in front of him.
void hero_draw(const GBSample *s, bool seasons, const uint8_t *rom, size_t rom_size, int hero, uint8_t *pic, int pic_w) {
  const uint8_t *o = s->wram[1];
  enum { NOW = POSES - 1 };
  if (link_now[NOW].sprite.id != o[1] || link_now[NOW].sprite.frame != o[0x32] || link_now[NOW].direction != (o[8] & 3) || link_now[NOW].sprite.oam_flags != o[0x1c]) {
    memmove(link_now, link_now + 1, sizeof link_now - sizeof *link_now);
    link_now[NOW].sprite = (PlayerSprite){.id = o[1], .frame = o[0x32], .oam_flags = o[0x1c], .visible = true};
    link_now[NOW].direction = o[8] & 3;
  }
  if (!hero_is_drawn() || !hero) return;
  int d = s->line_drawn[FB_H / 2] & 1, first = -1;
  const uint8_t *oam = s->drawn_oam[d];
  for (int i = 0; i < 40 && first < 0; i++) if (oam[i * 4] && oam[i * 4] < 160 && link_tile(oam[i * 4 + 2], oam[i * 4 + 3])) first = i;
  if (first < 0) return;                // not to be seen at the moment
  const uint8_t *e = oam + first * 4;
  int seen = -1, seen_y = 0, seen_x = 0;
  for (int k = NOW; k >= 0 && seen < 0; k--) if (pose_on_screen(s, seasons, rom, rom_size, &link_now[k].sprite, first, &seen_y, &seen_x)) seen = k;
  for (int k = NOW; k >= 0; k--) {
    if (seen >= 0) k = seen;            // else the one that comes nearest
    const PlayerSprite *sp = &link_now[k].sprite;
    if (sp->id >= SPECIAL_OBJECTS) continue;
    int tables = SYMBANK(specialObjectGraphicsTable), layout = seasons ? 0x12 : 0x13, found = -1;
    unsigned gfx = word(rom, rom_size, tables, SYM(specialObjectGraphicsTable) + sp->id * 2u) + sp->frame * 3u;
    unsigned at_ = word(rom, rom_size, tables, word(rom, rom_size, tables, SYM(specialObjectOamDataTable) + sp->id * 2u) + at(rom, rom_size, tables, gfx) * 2u);
    int n = at(rom, rom_size, layout, at_);
    for (int i = 0; i < n && n <= 16 && found < 0; i++) if ((0x70 + (at(rom, rom_size, layout, at_ + 3 + (unsigned)i * 4) & 0xfe)) == (e[2] & 0xfe)) found = i;
    PlayerSprite as = *sp;
    as.oam_flags = (uint8_t)((as.oam_flags & ~7) | (e[3] & 7));
    if (found < 0 || !picture_of(&as, seasons, rom, rom_size, -1, &me)) { if (seen >= 0) return; continue; }
    int x = e[1] > 200 ? e[1] - 256 : e[1];
    int cy = e[0] - (int8_t)at(rom, rom_size, layout, at_ + 1 + (unsigned)found * 4), cx = x - (int8_t)at(rom, rom_size, layout, at_ + 2 + (unsigned)found * 4);
    if (seen >= 0) { cy = seen_y; cx = seen_x; }
    wear(&me, &as, hero, link_now[k].direction);
    int side = (pic_w - FB_W) / 2;
    bool before[BOX][BOX] = {{false}};  // something of the game's is in front of him
    for (int i = 0; i < first; i++) {
      const uint8_t *q = oam + i * 4;
      if (link_tile(q[2], q[3])) continue;
      for (int y = 0; y < 16; y++) for (int px = 0; px < 8; px++) {
        const uint8_t *row = &s->drawn_vram[d][q[3] >> 3 & 1][(q[2] & 0xfe) * 16 + (q[3] & 0x40 ? 15 - y : y) * 2];
        int bit = q[3] & 0x20 ? px : 7 - px, by = q[0] - 16 + y - cy + HALF, bx = q[1] - 8 + px - cx + HALF;
        if ((row[0] >> bit & 1 || row[1] >> bit & 1) && by >= 0 && by < BOX && bx >= 0 && bx < BOX) before[by][bx] = true;
      }
    }
    for (int y = 0; y < BOX; y++) for (int px = 0; px < BOX; px++) {
      uint8_t v = me.px[y][px];
      int sy = cy + y - HALF, sx = cx + px - HALF, out = sx + side;
      if (!v || before[y][px] || sy < PLAY_TOP || sy >= FB_H || out < 0 || out >= pic_w || wide_window_at(s, sx, sy)) continue;
      uint8_t cover = wide_bg_cover(s, sx, sy);
      if (cover & 0x80 || (cover && (e[3] & 0x80))) continue;
      put(pic + ((size_t)sy * pic_w + out) * 3, s->ob_pal, v);
    }
    return;
  }
}

void partner_draw(const GBSample *s, bool seasons, const uint8_t *rom, size_t rom_size, const PlayerState *local,
                  const PlayerState *remote, int palette, int y, int x, uint8_t *pic, int pic_w) {
  int rx, ry;
  if (!wide_play_origin(s, seasons, &rx, &ry)) return;
  static Picture theirs[2], ours;
  bool shown[2] = {remote->riding && picture_of(&remote->mount, seasons, rom, rom_size, -1, &theirs[1]),
                   picture_of(&remote->link, seasons, rom, rom_size, palette, &theirs[0])};
  if (shown[1]) wear(&theirs[0], &remote->link, remote->hero, remote->direction);
  // Whoever stands further down the screen is in front. But when both stand on one spot, as after a trip to the other world, it is
  // ours: or he would cover ours whole, and it would look as if we had turned into him.
  int below = (y >> 8) - local->link.y, beside = (x >> 8) - local->link.x;
  bool ours_in_front = (below <= 0 || (below < 10 && beside > -12 && beside < 12)) && picture_of(&local->link, seasons, rom, rom_size, -1, &ours);
  if (ours_in_front) wear(&ours, &local->link, local->hero, local->direction);
  int side = (pic_w - FB_W) / 2, link_y = y >> 8, link_x = x >> 8;
  int room_w = s->wram[0][0xd0a] * 8;
  // one pixel of his at a place in the room, unless something is in front of it there
#define PLOT(room_y, room_x, v, low) do { \
    int sy = (room_y) - ry + PLAY_TOP, sx = (room_x) - rx, px = sx + side; \
    if (!(v) || sy < PLAY_TOP || sy >= FB_H || px < 0 || px >= pic_w || (room_x) < 0 || (room_x) >= room_w) break; \
    if (wide_window_at(s, sx, sy)) break;               /* a text box */ \
    uint8_t cover = wide_bg_cover(s, sx, sy); \
    if (cover & 0x80 || (cover && (low))) break; \
    if (ours_in_front) { \
      int ly = (room_y) - local->link.y - local->link.z + HALF, lx = (room_x) - local->link.x + HALF; \
      if (ly >= 0 && ly < BOX && lx >= 0 && lx < BOX && ours.px[ly][lx]) break; \
    } \
    put(pic + ((size_t)sy * pic_w + px) * 3, s->ob_pal, (v)); \
  } while (0)
  for (int layer = 0; layer < 4; layer++) {             // items behind him, the mount, Link, items in front
    if (layer == 0 || layer == 3) {
      for (int i = remote->items - 1; i >= 0; i--) {
        const ItemSprite *it = &remote->item[i];
        if (!(it->attr & 0x08) != (layer == 3)) continue;
        int top = it->y + link_y - remote->link.y, left = it->x + link_x - remote->link.x;     // moving as smoothly as he does
        for (int by = 0; by < 16; by++)
          for (int bx = 0; bx < 8; bx++) {
            const uint8_t *row = &it->tile[(it->attr & 0x40 ? 15 - by : by) * 2];
            int bit = it->attr & 0x20 ? bx : 7 - bx, c = (row[1] >> bit & 1) << 1 | (row[0] >> bit & 1);
            uint8_t v = (uint8_t)(c ? (it->attr & 7) << 2 | c : 0);
            PLOT(top + by, left + bx, v, it->attr & 0x80);
          }
      }
      continue;
    }
    const PlayerSprite *sp = layer == 2 ? &remote->link : &remote->mount;
    const Picture *p = &theirs[layer == 2 ? 0 : 1];
    if (!shown[layer == 2]) continue;
    int top = link_y + (sp->y - remote->link.y) + sp->z - HALF, left = link_x + (sp->x - remote->link.x) - HALF;
    for (int by = 0; by < BOX; by++)
      for (int bx = 0; bx < BOX; bx++) PLOT(top + by, left + bx, p->px[by][bx], p->under_bg[by][bx]);
  }
#undef PLOT
}

// What the hero fights with, drawn for this: pointing up, and to the upper right. k: the outline, 2 and 3: the palette's colours, b and g: brown and gold.
static const char *const sword_up[] = {"..k..", ".k3k.", ".k3k.", ".k3k.", ".k32k", ".k32k", ".k32k", ".k32k", ".k32k", "kkkkk", "kgggk", ".kbk.", ".kbk.", "..k..", NULL};
static const char *const sword_slant[] = {"........kkk", ".......k33k", "......k332k", ".....k332k.", "....k332k..", "kk.k332k...", "kgk332k....", ".kg32k.....", "..kgk......", ".kbkgk.....", "kbk.kk.....", ".k.........", NULL};
static const char *const bow[] = {"....kkkkk....", "..kkbbgbbkk..", ".kbbkkkkkbbk.", "kbkk.....kkbk", "kk.........kk", ".3333333333..", NULL};
static const char *const arrow[] = {"..k..", ".k3k.", "k323k", "kk2kk", "..b..", "..b..", "..b..", "..b..", "..b..", ".gbg.", "ggbgg", "g.b.g", NULL};
static const char *const bomb[] = {"......g..", ".....bg..", "...kkbk..", "..k222kk.", ".k33222k.", "k2332222k", "k2322222k", "k2222222k", ".k22222k.", "..kkkkk..", NULL};
static const char *const shade[] = {"..k.k.k..", ".k.k.k.k.", "..k.k.k..", NULL};

static uint8_t art_colour(char c, int palette) {
  switch (c) {
    case 'k': return (uint8_t)(palette << 2 | 1);
    case '2': return (uint8_t)(palette << 2 | 2);
    case '3': return (uint8_t)(palette << 2 | 3);
    case 'b': return HERO_WOOD << 2 | 2;
    case 'g': return HERO_WOOD << 2 | 3;
    default: return 0;
  }
}

void rival_draw(const GBSample *s, bool seasons, const uint8_t *rom, size_t rom_size, const RivalLook *look, uint8_t *pic, int pic_w) {
  int rx, ry;
  if (!look->on || !wide_play_origin(s, seasons, &rx, &ry)) return;
  int side = (pic_w - FB_W) / 2;
#define DOT(room_y, room_x, v) do { \
    int sy = (room_y) - ry + PLAY_TOP, sx = (room_x) - rx, px_ = sx + side; \
    uint8_t v_ = (v); \
    if (!v_ || sy < PLAY_TOP || sy >= FB_H || px_ < 0 || px_ >= pic_w || wide_window_at(s, sx, sy) || wide_bg_cover(s, sx, sy) & 0x80) break; \
    put(pic + ((size_t)sy * pic_w + px_) * 3, s->ob_pal, v_); \
  } while (0)
  for (int layer = 0; layer < 3; layer++) {             // what is behind him, he, what is before him
    if (layer == 1) {
      static Picture him;
      PlayerSprite sp = {.id = 0, .frame = look->frame, .visible = true};
      if (!look->link || !picture_of(&sp, seasons, rom, rom_size, look->flashes ? 5 : 0, &him)) continue;
      for (int y = 0; y < BOX; y++) for (int x = 0; x < BOX; x++) DOT(look->y + y - HALF, look->x + x - HALF, him.px[y][x]);
      continue;
    }
    for (int i = 0; i < look->things; i++) {
      if (look->thing[i].behind != (layer == 0)) continue;
      int what = look->thing[i].what, turn = look->thing[i].turn, palette = what == RIVAL_BOMB ? HERO_BOMB : HERO_STEEL, h = 0;
      const char *const *art = what == RIVAL_SHADOW ? shade : what == RIVAL_SWORD ? (turn & 1 ? sword_slant : sword_up) : what == RIVAL_BOW ? bow : what == RIVAL_ARROW ? arrow : bomb;
      while (art[h]) h++;
      int w = (int)strlen(art[0]);
      for (int y = 0; y < h; y++) for (int x = 0; x < w && art[y][x]; x++) {
        int dy = y - h / 2, dx = x - w / 2;
        for (int k = turn / 2; k > 0; k--) { int was = dy; dy = dx; dx = -was; }        // a quarter to the right
        DOT(look->thing[i].y + dy, look->thing[i].x + dx, what == RIVAL_BLAZING && art[y][x] == '2' ? (uint8_t)(2 << 2 | 2) : art_colour(art[y][x], palette));
      }
    }
  }
#undef DOT
}

static Picture front;
static bool front_there;
void own_link_read(bool seasons, const uint8_t *rom, size_t rom_size, const PlayerState *local) {
  front_there = local->link.visible && picture_of(&local->link, seasons, rom, rom_size, -1, &front);
  if (front_there) wear(&front, &local->link, local->hero, local->direction);
}
bool own_link_at(const PlayerState *local, int y, int x) {
  int ly = y - local->link.y - local->link.z + HALF, lx = x - local->link.x + HALF;
  return front_there && ly >= 0 && ly < BOX && lx >= 0 && lx < BOX && front.px[ly][lx];
}

void ping_draw(const GBSample *s, bool seasons, int palette, int y, int x, int ms, uint8_t *pic, int pic_w) {
  static const uint8_t bright[3][3] = {{0x58, 0xf0, 0x70}, {0x80, 0x98, 0xff}, {0xff, 0x60, 0x58}};
  static const uint16_t arrow[8] = {0x3c, 0x24, 0x24, 0xe7, 0x81, 0x42, 0x24, 0x18}, inside[8] = {0, 0x18, 0x18, 0x18, 0x7e, 0x3c, 0x18, 0};
  int rx, ry;
  if (!wide_play_origin(s, seasons, &rx, &ry)) return;
  int cy = y - ry + PLAY_TOP, cx = x - rx + (pic_w - FB_W) / 2, bob = ms / 150 % 4;
  for (int k = 0; k < 2; k++) {
    int age = ms % 1000 - k * 220, r = 4 + age / 28;
    if (age < 0 || r > 26) continue;
    for (int dy = -r - 1; dy <= r + 1; dy++) for (int dx = -r - 1; dx <= r + 1; dx++) {
      int d = dy * dy + dx * dx, py = cy + dy, px = cx + dx;
      if (d > (r + 1) * (r + 1) || d < (r - 2) * (r - 2) || px < 0 || px >= pic_w || py < PLAY_TOP || py >= FB_H) continue;
      bool rim = d >= r * r + r || d <= (r - 1) * (r - 1);
      for (int c = 0; c < 3; c++) pic[((size_t)py * pic_w + px) * 3 + c] = rim ? 0 : bright[palette % 3][c];
    }
  }
  for (int ay = 0; ay < 8; ay++) for (int ax = 0; ax < 8; ax++) {
    bool in = inside[ay] >> (7 - ax) & 1;
    int py = cy - 24 + ay + (bob == 3 ? 1 : bob), px = cx - 4 + ax;
    if ((!in && !(arrow[ay] >> (7 - ax) & 1)) || px < 0 || px >= pic_w || py < PLAY_TOP || py >= FB_H) continue;
    for (int c = 0; c < 3; c++) pic[((size_t)py * pic_w + px) * 3 + c] = in ? bright[palette % 3][c] : 0;
  }
}
