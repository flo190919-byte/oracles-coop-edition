#include "wide/mapmarks.h"
#include "game/game.h"

enum { MENU_MAP = 2, ON_DUNGEON = 2, SIZE = 9, FLOORS_X = 0x24, BLINK_MS = 640, SHOWN_MS = 460, SHOWN_ROWS = 18 };

static uint8_t at(const GBSample *s, uint16_t a) { return s->wram[0][a & 0xfff]; }         // $c000-$cfff

// A ring that runs outward, over and over.
static void ring(uint8_t *pic, int pic_w, int cy, int cx, int palette, int ms) {
  static const uint8_t bright[3][3] = {{0x58, 0xf0, 0x70}, {0x80, 0x98, 0xff}, {0xff, 0x60, 0x58}};
  int r = 3 + ms % 900 / 90;
  for (int y = -r - 1; y <= r + 1; y++) for (int x = -r - 1; x <= r + 1; x++) {
    int d = y * y + x * x, px = cx + x + (pic_w - FB_W) / 2, py = cy + y;
    if (d > (r + 1) * (r + 1) || d < (r - 2) * (r - 2) || px < 0 || px >= pic_w || py < 0 || py >= FB_H) continue;
    bool rim = d >= r * r + r || d <= (r - 1) * (r - 1);
    for (int c = 0; c < 3; c++) pic[((size_t)py * pic_w + px) * 3 + c] = rim ? 0 : bright[palette % 3][c];
  }
}

static void ball(uint8_t *pic, int pic_w, int left, int top, int player, int palette) {
  static const uint8_t body[3][3] = {{0x10, 0xa0, 0x38}, {0x38, 0x48, 0xf0}, {0xe8, 0x18, 0x20}};
  static const uint16_t round[SIZE] = {0x07c, 0x0fe, 0x1ff, 0x1ff, 0x1ff, 0x1ff, 0x1ff, 0x0fe, 0x07c}, inner[SIZE] = {0, 0x07c, 0x0fe, 0x0fe, 0x0fe, 0x0fe, 0x0fe, 0x07c, 0};
  static const uint8_t digit[NET_PLAYERS][5] = {{2, 6, 2, 2, 7}, {6, 1, 2, 4, 7}, {6, 1, 2, 1, 6}};
  for (int y = 0; y < SIZE; y++) for (int x = 0; x < SIZE; x++) {
    int px = left + x + (pic_w - FB_W) / 2, py = top + y;
    if (!(round[y] >> (SIZE - 1 - x) & 1) || px < 0 || px >= pic_w || py < 0 || py >= FB_H) continue;
    bool mark = y >= 2 && y < 7 && x >= 3 && x < 6 && digit[(player - 1) % NET_PLAYERS][y - 2] >> (5 - x) & 1;
    uint8_t *to = pic + ((size_t)py * pic_w + px) * 3;
    for (int c = 0; c < 3; c++) to[c] = mark ? 0xff : inner[y] >> (SIZE - 1 - x) & 1 ? body[palette % 3][c] : 0;
  }
}

int map_marks_draw(const GBSample *s, bool seasons, const uint8_t *rom, size_t rom_size, const PlayerState *ours,
                    const MapMark *marks, int n, uint64_t ms, uint8_t *pic, int pic_w) {
  // open, and not fading in or out
  if (at(s, wOpenedMenuType) != MENU_MAP || at(s, wMenuActiveState) != 1 || at(s, wPaletteThread_mode)) return -1;
  int mode = at(s, wMapMenu_mode), taken[NET_PLAYERS][2], drawn = 0, on = 0;
  for (int i = 0; i < n; i++) {
    const PlayerState *p = marks[i].state;
    if (!p->in_game || p->seasons != seasons) continue;
    int y, x, list_y = -1;
    if (mode != ON_DUNGEON) {
      if (!(p->map & MAP_LAND) || !(p->map & MAP_SECOND) != !mode) continue;
      // where each map begins, in tiles: OVERWORLD_MAP_START_X and so on
      int left = !seasons ? 3 : mode ? 4 : 2, top = !seasons ? 2 : mode ? 5 : 1;
      y = (top + (p->map_room >> 4)) * 8;
      x = (left + (p->map_room & 15)) * 8;
    } else {
      if (!(p->map & MAP_DUNGEON) || p->dungeon != ours->dungeon) continue;
      int below = at(s, wDungeonNumFloors) - 1 - p->map / MAP_FLOOR, row = below * 10 + 5 + (p->map_spot >> 3) - at(s, wMapMenu_dungeonScrollY);
      y = row >= 0 && row < SHOWN_ROWS ? row * 8 : -100;
      x = 0x50 + (p->map_spot & 7) * 8;
      size_t symbols = (size_t)SYMBANK(dungeonMapSymbolPositions) * 0x4000 + (SYM(dungeonMapSymbolPositions) & 0x3fff) + p->dungeon * 2u;
      if (symbols < rom_size) list_y = rom[symbols] + below * 8 - 8;
    }
    if (marks[i].ping_ms) {
      ring(pic, pic_w, y + SIZE / 2, x + SIZE / 2, marks[i].palette, marks[i].ping_ms);
      if (list_y >= 0) ring(pic, pic_w, list_y + SIZE / 2, FLOORS_X + 8 + SIZE / 2, marks[i].palette, marks[i].ping_ms);
      continue;
    }
    on |= 1 << marks[i].player;
    int beside = 0;                     // several at one place stand next to each other
    for (int k = 0; k < drawn; k++) beside += taken[k][0] == y && taken[k][1] == x;
    taken[drawn][0] = y;
    taken[drawn++][1] = x;
    if ((ms + (uint64_t)marks[i].player * (BLINK_MS / 4)) % BLINK_MS >= SHOWN_MS) continue;
    ball(pic, pic_w, x + beside * SIZE, y, marks[i].player, marks[i].palette);
    if (list_y >= 0) ball(pic, pic_w, FLOORS_X + 8 + (drawn - 1) * SIZE, list_y, marks[i].player, marks[i].palette);
  }
  return on;
}
