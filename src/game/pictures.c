#include "game/pictures.h"
#include "game/game.h"
#include <string.h>

enum { HARP = 0x68, TREASURE = 0x60, SHOP = 0x47, SHEET = PICTURE_SHEET, SHEET_TILES = SHEET / 16 };
static Picture pictures[2][PICTURES];
enum { HAND_THINGS = 0x20 };
static Picture in_hand[2][HAND_THINGS][2];
enum { SEED_KINDS = 5, SHOOTER = 0x0f, SLINGSHOT = 0x13 };
static struct { bool there; uint8_t palette[2], tiles[PICTURE_BYTES]; } with_seeds[2][2][SEED_KINDS];         // by game, level and seed
// standardSpritePaletteData, the same in both games, without the first colour, which is not drawn
const uint8_t sprite_colours[8][3][3] = {{{0, 0, 0}, {0x10, 0xad, 0x42}, {0xff, 0xd6, 0x8c}}, {{0, 0, 0}, {0x18, 0x84, 0xff}, {0xff, 0xd6, 0x8c}}, {{0, 0, 0}, {0xff, 0x08, 0x29}, {0xff, 0xd6, 0x8c}},
  {{0, 0, 0}, {0xff, 0x7b, 0x08}, {0xff, 0xd6, 0x8c}}, {{0x73, 0xad, 0xff}, {0, 0, 0xff}, {0, 0, 0}}, {{0xff, 0xb5, 0x31}, {0xde, 0, 0}, {0, 0, 0}},
  {{0xf8, 0xf8, 0xf8}, {0xa0, 0xa0, 0xa0}, {0, 0, 0}}, {{0xf8, 0xf8, 0xf8}, {0xa0, 0xa0, 0xa0}, {0, 0, 0}}};
static struct { bool there; uint8_t rgba[64][PICTURE_RGBA]; } ring_art;

const Picture *picture_of(bool seasons, int subid) {
  return subid >= 0 && subid < PICTURES && pictures[seasons][subid].there ? &pictures[seasons][subid] : NULL;
}

// An address in a bank as a place in the ROM. The engine reads graphics on into the next bank, which is just the next place.
static size_t at_bank(int bank, int address) { return (size_t)(bank & 0x3f) * 0x4000 + (size_t)(address & 0x3fff); }
static uint8_t rd(const GB *gb, size_t at) { return at < gb->rom_size ? gb->rom[at] : 0; }
static int word(const GB *gb, size_t at) { return rd(gb, at) | rd(gb, at + 1) << 8; }

// decompressGraphics
static void unpack(const GB *gb, int mode, size_t in, uint8_t *out, size_t size) {
  size_t n = 0;
  if (mode == 0) { for (; n < size; n++) out[n] = rd(gb, in++); return; }
  if (mode == 2) {                      // for each tile the bytes that are the same common one
    while (n < size) {
      int same = rd(gb, in) << 8 | rd(gb, in + 1);
      in += 2;
      uint8_t common = same ? rd(gb, in++) : 0;
      for (int i = 15; i >= 0; i--) out[n++] = same >> i & 1 ? common : rd(gb, in++);
    }
    return;
  }
  while (n < size) {                   // copies of what came before
    uint8_t kinds = rd(gb, in++);
    for (int i = 7; i >= 0 && n < size; i--) {
      if (!(kinds >> i & 1)) { out[n++] = rd(gb, in++); continue; }
      int back, count;
      if (mode == 1) {
        uint8_t b = rd(gb, in++);
        back = (b & 0x1f) + 1;
        count = b >> 5 ? (b >> 5) + 1 : 0;
      } else {
        back = rd(gb, in++);
        uint8_t b = rd(gb, in++);
        back = (back | (b & 7) << 8) + 1;
        count = b >> 3 ? (b >> 3) + 2 : 0;
      }
      if (!count) { count = rd(gb, in++); if (!count) count = 256; }
      for (; count && n < size; count--, n++) out[n] = (size_t)back <= n ? out[n - (size_t)back] : 0;
    }
  }
}

void picture_sheet(const GB *gb, int sheet, uint8_t out[SHEET]) {
  size_t h = at_bank(SYMBANK(objectGfxHeaderTable), SYM(objectGfxHeaderTable)) + (size_t)sheet * 3;
  unpack(gb, rd(gb, h) >> 6, at_bank(rd(gb, h), (rd(gb, h + 1) & 0x7f) << 8 | rd(gb, h + 2)), out, SHEET);
}

// Entries first to end of an object's list become the pictures from `to` on.
static void read_object(GB *gb, int object, int first, int end, int to) {
  uint8_t sheet[SHEET];
  int loaded = -1, g = game_seasons ? 1 : 0;
  size_t data = at_bank(SYMBANK(interactionData), SYM(interactionData));
  int animations = GV(0x16, 0x14);
  if (!(rd(gb, data + object * 3 + 1) & 0x80)) return;
  size_t entry = at_bank(SYMBANK(interactionData), rd(gb, data + object * 3) | rd(gb, data + object * 3 + 2) << 8);
  int list = word(gb, at_bank(animations, interactionAnimationTable_bank16 + object * 2)), frames = word(gb, at_bank(animations, interactionAnimationFrameTable_bank16 + object * 2));
  bool last = false;
  for (int s = 0; s < end && !last; s++, entry += 3) {
    last = rd(gb, entry + 1) & 0x80;                            // the list ends with this one
    if (s < first) continue;
    Picture *p = &pictures[g][s - first + to];
    int gfx = rd(gb, entry), base = rd(gb, entry + 1) & 0x7f, look = rd(gb, entry + 2);
    size_t animation = at_bank(animations, word(gb, at_bank(animations, list + (look & 15) * 2)));
    int oam = word(gb, at_bank(animations, frames + rd(gb, animation + 1)));
    size_t sprites = at_bank((g ? 0x12 : 0x13) + 1, oam);              // the engine sets these two bits itself
    int count = rd(gb, sprites++);
    for (int k = 0; k < count && k < 4; k++, sprites += 4) {
      int y = (int8_t)rd(gb, sprites) - 8, x = (int8_t)rd(gb, sprites + 1), tile = base + (rd(gb, sprites + 2) & 0xfe), attr = (look >> 4) ^ rd(gb, sprites + 3);
      if (count == 1) x = 4;            // in the middle
      if (!k) p->palette = attr & 7;
      int want = gfx + tile / SHEET_TILES;
      if (want != loaded) {
        picture_sheet(gb, want, sheet);
        loaded = want;
      }
      const uint8_t *from = sheet + tile % SHEET_TILES * 16;
      for (int row = 0; row < 16; row++) for (int col = 0; col < 8; col++) {
        int fy = attr & 0x40 ? 15 - row : row, fx = attr & 0x20 ? col : 7 - col, ty = y + row, tx = x + col;
        int color = (from[fy * 2] >> fx & 1) | (from[fy * 2 + 1] >> fx & 1) << 1;
        if (!color || ty < 0 || ty > 15 || tx < 0 || tx > 15) continue;
        uint8_t *to = p->tiles + tx / 8 * 32 + ty * 2, bit = (uint8_t)(0x80 >> tx % 8);
        to[0] = (uint8_t)((to[0] & ~bit) | (color & 1 ? bit : 0));
        to[1] = (uint8_t)((to[1] & ~bit) | (color & 2 ? bit : 0));
        p->there = true;
      }
    }
  }
}

const Picture *picture_in_hand(bool seasons, int item, int level) {
  return item > 0 && item < HAND_THINGS && in_hand[seasons][item][level > 1].there ? &in_hand[seasons][item][level > 1] : NULL;
}

bool picture_with_seeds(bool seasons, int item, int level, int kind, uint8_t tiles[PICTURE_BYTES], uint8_t palette[2]) {
  if (item != (seasons ? SLINGSHOT : SHOOTER) || kind < 0 || kind >= SEED_KINDS || !with_seeds[seasons][level > 1][kind].there) return false;
  memcpy(tiles, with_seeds[seasons][level > 1][kind].tiles, PICTURE_BYTES);
  memcpy(palette, with_seeds[seasons][level > 1][kind].palette, 2);
  return true;
}

// treasureDisplayData: seven bytes for each, among them the two halves' places in spr_item_icons and their palettes
static void read_hands(GB *gb) {
  static const struct { uint8_t seasons, item, table, row, better_table, better_row; bool half; } from[] = {
    {0, 0x04, 0, 0x04, 0, 0x04, false}, {0, 0x0a, 10, 1, 10, 2, false}, {0, 0x0f, 7, 0, 7, 0, true}, {0, 0x15, 0, 0x15, 0, 0x15, false}, {0, 0x16, 4, 1, 4, 2, false}, {0, 0x17, 0, 0x17, 0, 0x17, false},
    {1, 0x06, 7, 1, 7, 2, false}, {1, 0x07, 0, 0x07, 0, 0x07, false}, {1, 0x08, 10, 0, 10, 0, false}, {1, 0x13, 2, 0, 3, 0, true},
    {1, 0x15, 0, 0x15, 0, 0x15, false}, {1, 0x16, 0, 0x16, 0, 0x16, false}, {1, 0x17, 6, 1, 6, 2, false}};
  int g = game_seasons ? 1 : 0, bank = SYMBANK(treasureDisplayData2);
  size_t icons = at_bank(SYMBANK(spr_item_icons_1), SYM(spr_item_icons_1));
  memset(in_hand[g], 0, sizeof in_hand[g]);
  for (size_t i = 0; i < sizeof from / sizeof *from; i++) for (int better = 0; better < 2 && from[i].seasons == g; better++) {
    int table = better ? from[i].better_table : from[i].table, row = better ? from[i].better_row : from[i].row;
    size_t at = at_bank(bank, word(gb, at_bank(bank, SYM(treasureDisplayData2) + table * 2)) + row * 7);
    Picture *p = &in_hand[g][from[i].item][better];
    uint8_t place[2] = {rd(gb, at + 1), from[i].half ? 0 : rd(gb, at + 3)}, look[2] = {rd(gb, at + 2), rd(gb, at + 4)};
    if (place[0] < 0x80) continue;
    // those before the sword stand on colour 3 instead of 0, and the smallest have their palette moved (loadEquippedItemSpriteData)
    p->paper = place[0] < 0x90;
    p->palette = (uint8_t)((place[0] < (g ? 0x86 : 0x84) ? (look[0] - 3) | 1 : look[0]) & 7);
    p->there = true;
    int right = place[1] >= 0x80 ? 0 : 4;               // a narrow one in the middle
    for (int half = 0; half < (right ? 1 : 2); half++) for (int row_ = 0; row_ < 16; row_++) for (int col = 0; col < 8; col++) {
      size_t t = icons + (size_t)(place[half] - 0x80) * 32 + (size_t)row_ * 2;
      int fx = look[half] & 0x20 ? col : 7 - col, x = half * 8 + col + right;
      uint8_t *to = p->tiles + x / 8 * 32 + row_ * 2, bit = (uint8_t)(0x80 >> x % 8);
      int color = (rd(gb, t) >> fx & 1) | (rd(gb, t + 1) >> fx & 1) << 1;
      if (p->paper && (color == 0 || color == 3)) color = 3 - color;
      if (color & 1) to[0] |= bit;
      if (color & 2) to[1] |= bit;
    }
  }
}

static void read_hands_with_seeds(GB *gb) {
  int g = game_seasons ? 1 : 0, bank = SYMBANK(treasureDisplayData2);
  size_t icons = at_bank(SYMBANK(spr_item_icons_1), SYM(spr_item_icons_1));
  memset(with_seeds[g], 0, sizeof with_seeds[g]);
  for (int better = 0; better < 2; better++) for (int kind = 0; kind < SEED_KINDS; kind++) {
    size_t at = at_bank(bank, word(gb, at_bank(bank, SYM(treasureDisplayData2) + (g ? 2 + better : 7) * 2)) + kind * 7);
    uint8_t place[2] = {rd(gb, at + 1), rd(gb, at + 3)}, look[2] = {rd(gb, at + 2), rd(gb, at + 4)};
    if (place[0] < 0x80 || place[1] < 0x80) continue;
    with_seeds[g][better][kind].there = true;
    for (int half = 0; half < 2; half++) {
      // as the engine puts them on the bar (loadEquippedItemSpriteData), which moves the palette of the left one only
      with_seeds[g][better][kind].palette[half] = (uint8_t)(half || place[0] >= (g ? 0x86 : 0x84) ? look[half] : (look[half] - 3) | 1);
      for (int i = 0; i < 32; i++) with_seeds[g][better][kind].tiles[half * 32 + i] = rd(gb, icons + (size_t)(place[half] - 0x80) * 32 + (size_t)i);
    }
  }
}

// The rings as the ring menu has them: four tiles for each out of map_rings (a tile and its attributes; the palettes from 2 on are
// those of the sprites). There white is the paper, too: it is taken off around the ring and inside it, and stays where it shines.
static void read_rings(GB *gb) {
  enum { TILES = 0x40, BASE_TILE = 0xa0, HOLE = 12, MENU_MAP = 0x1b, MAP_AT = 0x57a0 };
  static uint8_t tiles[TILES * 16];
  if (ring_art.there) return;
  // Where they are is not the same in every version. It is said in the list of what the ring menu loads: packed in mode 3, 64 tiles to $8a00, and
  // after them something to $8e00.
  size_t h = 0;
  for (size_t at = 0; at + 12 < gb->rom_size && !h; at++) {
    const uint8_t *r = gb->rom + at;
    if (r[3] == 0x8a && !r[4] && r[5] == 0xbf && r[0] > 0xc0 && r[1] >= 0x40 && r[1] < 0x80 && r[9] == 0x8e && !r[10]) h = at;
  }
  if (!h) return;
  unpack(gb, rd(gb, h) >> 6, at_bank(rd(gb, h), (rd(gb, h + 1) & 0x7f) << 8 | rd(gb, h + 2)), tiles, sizeof tiles);
  for (int ring = 0; ring < 64; ring++) {
    uint8_t *out = ring_art.rgba[ring], kind[16][16], todo[256];
    bool seen[16][16] = {{0}};
    memset(out, 0, PICTURE_RGBA);
    for (int q = 0; q < 4; q++) {
      size_t at = at_bank(MENU_MAP, MAP_AT) + (size_t)(ring * 8 + q * 2);
      int tile = (rd(gb, at) - BASE_TILE) & (TILES - 1), attr = rd(gb, at + 1), palette = ((attr & 7) - 2) & 7;
      for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) {
        const uint8_t *row = tiles + tile * 16 + (attr & 0x40 ? 7 - y : y) * 2;
        int bit = attr & 0x20 ? x : 7 - x, c = (row[0] >> bit & 1) | (row[1] >> bit & 1) << 1, py = q / 2 * 8 + y, px = q % 2 * 8 + x;
        uint8_t *to = out + (py * 16 + px) * 4;
        kind[py][px] = (uint8_t)c;
        if (c) memcpy(to, sprite_colours[palette][c - 1], 3); else memset(to, 255, 3);
        to[3] = 255;
      }
    }
    for (int start = 0; start < 256; start++) {
      if (seen[start / 16][start % 16] || kind[start / 16][start % 16]) continue;
      int n = 0;
      bool out_side = false;
      todo[n++] = (uint8_t)start;
      seen[start / 16][start % 16] = true;
      for (int at = 0; at < n; at++) {
        int y = todo[at] / 16, x = todo[at] % 16;
        static const int8_t step[4][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}};
        out_side |= !y || !x || y == 15 || x == 15;
        for (int d = 0; d < 4; d++) {
          int ny = y + step[d][0], nx = x + step[d][1];
          if (ny < 0 || nx < 0 || ny > 15 || nx > 15 || seen[ny][nx] || kind[ny][nx]) continue;
          seen[ny][nx] = true;
          todo[n++] = (uint8_t)(ny * 16 + nx);
        }
      }
      if (out_side || n >= HOLE) for (int at = 0; at < n; at++) out[todo[at] * 4 + 3] = 0;
    }
  }
  ring_art.there = true;
}

const uint8_t *picture_ring(int ring) { return ring_art.there && ring >= 0 && ring < 64 ? ring_art.rgba[ring] : NULL; }
bool picture_paint(const Picture *p, uint8_t rgba[PICTURE_RGBA]) {
  memset(rgba, 0, PICTURE_RGBA);
  if (!p) return false;
  for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++) {
    const uint8_t *row = p->tiles + x / 8 * 32 + y * 2;
    int c = (row[0] >> (7 - x % 8) & 1) | (row[1] >> (7 - x % 8) & 1) << 1;
    if (!c) continue;
    if (c == 3 && p->paper) memset(rgba + (y * 16 + x) * 4, 255, 3); else memcpy(rgba + (y * 16 + x) * 4, sprite_colours[p->palette & 7][c - 1], 3);
    rgba[(y * 16 + x) * 4 + 3] = 255;
  }
  return true;
}

void pictures_read(GB *gb) {
  read_rings(gb);
  read_hands(gb);
  read_hands_with_seeds(gb);
  memset(pictures[game_seasons ? 1 : 0], 0, sizeof pictures[0]);
  read_object(gb, TREASURE, 0, SHOP_PICTURES, 0);
  read_object(gb, SHOP, 0, TRADE_PICTURES - SHOP_PICTURES, SHOP_PICTURES);
  read_object(gb, TREASURE, 0x70, 0x7c, TRADE_PICTURES);
  // Labrynna's bag shows the sign of the song for the harp. Here it is the harp itself, in the blue of the Tune of Ages.
  if (!game_seasons && pictures[0][HARP].there) for (int i = 0; i < 2; i++) { in_hand[0][0x11][i] = pictures[0][HARP]; in_hand[0][0x11][i].palette = 1; }
}
