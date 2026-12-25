#include "game/pictures.h"
#include "game/game.h"
#include <string.h>

enum { HARP = 0x68, TREASURE = 0x60, SHOP = 0x47, SHEET = PICTURE_SHEET, SHEET_TILES = SHEET / 16 };
static Picture pictures[2][PICTURES];
enum { HAND_THINGS = 0x20 };
static Picture in_hand[2][HAND_THINGS][2];

const Picture *picture_of(bool seasons, int subid) {
  return subid >= 0 && subid < PICTURES && pictures[seasons][subid].there ? &pictures[seasons][subid] : NULL;
}

// An address in a bank as a place in the ROM. The engine reads graphics on into the next bank, which is just the next place.
static size_t at_bank(int bank, int address) { return (size_t)(bank & 0x3f) * 0x4000 + (size_t)(address & 0x3fff); }
static uint8_t rd(const GB *gb, size_t at) { return at < gb->rom_size ? gb->rom[at] : 0; }
static int word(const GB *gb, size_t at) { return rd(gb, at) | rd(gb, at + 1) << 8; }

// decompressGraphics, for one sheet
static void unpack(const GB *gb, int mode, size_t in, uint8_t out[SHEET]) {
  size_t n = 0;
  if (mode == 0) { for (; n < SHEET; n++) out[n] = rd(gb, in++); return; }
  if (mode == 2) {                      // for each tile the bytes that are the same common one
    while (n < SHEET) {
      int same = rd(gb, in) << 8 | rd(gb, in + 1);
      in += 2;
      uint8_t common = same ? rd(gb, in++) : 0;
      for (int i = 15; i >= 0; i--) out[n++] = same >> i & 1 ? common : rd(gb, in++);
    }
    return;
  }
  while (n < SHEET) {                   // copies of what came before
    uint8_t kinds = rd(gb, in++);
    for (int i = 7; i >= 0 && n < SHEET; i--) {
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
      for (; count && n < SHEET; count--, n++) out[n] = (size_t)back <= n ? out[n - (size_t)back] : 0;
    }
  }
}

void picture_sheet(const GB *gb, int sheet, uint8_t out[SHEET]) {
  size_t h = at_bank(SYMBANK(objectGfxHeaderTable), SYM(objectGfxHeaderTable)) + (size_t)sheet * 3;
  unpack(gb, rd(gb, h) >> 6, at_bank(rd(gb, h), (rd(gb, h + 1) & 0x7f) << 8 | rd(gb, h + 2)), out);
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

void pictures_read(GB *gb) {
  read_hands(gb);
  memset(pictures[game_seasons ? 1 : 0], 0, sizeof pictures[0]);
  read_object(gb, TREASURE, 0, SHOP_PICTURES, 0);
  read_object(gb, SHOP, 0, TRADE_PICTURES - SHOP_PICTURES, SHOP_PICTURES);
  read_object(gb, TREASURE, 0x70, 0x7c, TRADE_PICTURES);
  // Labrynna's bag shows the sign of the song for the harp. Here it is the harp itself, in the blue of the Tune of Ages.
  if (!game_seasons && pictures[0][HARP].there) for (int i = 0; i < 2; i++) { in_hand[0][0x11][i] = pictures[0][HARP]; in_hand[0][0x11][i].palette = 1; }
}
