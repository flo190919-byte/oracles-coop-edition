#include "platform/world_page.h"
#include "game/texts.h"
#include "ui/ui.h"
#include <string.h>

// standardSpritePaletteData, the same in both games, without the first colour, which is not drawn
const uint8_t sprite_colours[8][3][3] = {{{0, 0, 0}, {0x10, 0xad, 0x42}, {0xff, 0xd6, 0x8c}}, {{0, 0, 0}, {0x18, 0x84, 0xff}, {0xff, 0xd6, 0x8c}}, {{0, 0, 0}, {0xff, 0x08, 0x29}, {0xff, 0xd6, 0x8c}},
  {{0, 0, 0}, {0xff, 0x7b, 0x08}, {0xff, 0xd6, 0x8c}}, {{0x73, 0xad, 0xff}, {0, 0, 0xff}, {0, 0, 0}}, {{0xff, 0xb5, 0x31}, {0xde, 0, 0}, {0, 0, 0}},
  {{0xf8, 0xf8, 0xf8}, {0xa0, 0xa0, 0xa0}, {0, 0, 0}}, {{0xf8, 0xf8, 0xf8}, {0xa0, 0xa0, 0xa0}, {0, 0, 0}}};

enum { LEFT = 24, TOP = 24, ACROSS = 32, DOWN = 24 };           // where the bag's slots are
enum { BAG_X0 = 8, BAG_X1 = 152, BAG_Y0 = 24, BAG_Y1 = 112, LINE_Y0 = 120, LINE_Y1 = 136, LINE_W = BAG_X1 - BAG_X0 };

static const uint8_t ink[3] = {0x20, 0x20, 0x20}, blue[3] = {0x30, 0x50, 0x98};
static int across, from = BAG_X0, until = BAG_X1;     // pixels in a row of the picture, and where in it something may be painted
static void dot(uint8_t *rgb, int x, int y, const uint8_t c[3]) { if (x >= from && x < until && y >= 0 && y < UI_H) memcpy(rgb + (y * across + x) * 3, c, 3); }
static void blank(uint8_t *rgb, int y0, int y1) {
  uint8_t c[3];
  memcpy(c, rgb + ((BAG_Y1 - 4) * across + BAG_X0 + 4) * 3, 3);     // the paper, at the edge where nothing ever stands
  for (int y = y0; y < y1; y++) for (int x = BAG_X0; x < BAG_X1; x++) dot(rgb, x, y, c);
}

static int width_of(const char *s) { int n = 0; while (*s) { texts_letter(&s); n++; } return n * UI_GLYPH_W; }
static void line(uint8_t *rgb, const char *s, int x, int y, const uint8_t *rom, size_t rom_size) {
  for (; *s; x += UI_GLYPH_W) {
    const uint8_t *g = ui_font_letter(rom, rom_size, texts_letter(&s));
    if (!g || x <= -UI_GLYPH_W || x >= UI_W) continue;
    for (int r = 0; r < UI_GLYPH_H; r++) for (int c = 0; c < UI_GLYPH_W; c++) if (!(g[r] >> (7 - c) & 1)) dot(rgb, x + c, y + r, blue);
  }
}

static void small(uint8_t *rgb, char ch, int x, int y) {        // 5 by 7
  static const struct { char ch; uint8_t rows[7]; } letters[] = {{'L', {16, 16, 16, 16, 16, 16, 31}}, {'-', {0, 0, 0, 14, 0, 0, 0}}, {'1', {4, 12, 4, 4, 4, 4, 14}}, {'2', {14, 17, 1, 6, 8, 16, 31}},
                                                                 {'A', {14, 17, 17, 31, 17, 17, 17}}, {'B', {30, 17, 17, 30, 17, 17, 30}}};
  for (size_t i = 0; i < sizeof letters / sizeof *letters; i++) if (letters[i].ch == ch)
    for (int r = 0; r < 7; r++) for (int c = 0; c < 5; c++) if (letters[i].rows[r] >> (4 - c) & 1) { dot(rgb, x + c, y + r, ink); dot(rgb, x + c + 1, y + r, ink); }
}

static void thing(uint8_t *rgb, const WorldItem *q, int x0, int y0, bool marked, const uint8_t *palettes) {
  for (int y = 0; q->picture && y < 16; y++) for (int x = 0; x < 16; x++) {
    const uint8_t *row = q->picture->tiles + x / 8 * 32 + y * 2;
    int c = (row[0] >> (7 - x % 8) & 1) | (row[1] >> (7 - x % 8) & 1) << 1;
    if (!c) continue;
    // with the palettes on the screen now, which the game loads for its own things
    int at = (q->picture->palette & 7) * 8 + (c == 3 && q->picture->paper ? 0 : c) * 2, v = palettes[at] | palettes[at + 1] << 8;
    dot(rgb, x0 + x - 2, y0 + y, (uint8_t[3]){(uint8_t)((v & 31) << 3 | (v & 31) >> 2), (uint8_t)((v >> 5 & 31) << 3 | (v >> 5 & 31) >> 2), (uint8_t)((v >> 10 & 31) << 3 | (v >> 10 & 31) >> 2)});
  }
  if (q->in_a || q->in_b) small(rgb, q->in_a ? 'A' : 'B', x0 + 18, y0);       // on this button
  if (q->levels) { small(rgb, 'L', x0 + 13, y0 + 9); small(rgb, q->level > 1 ? '2' : '1', x0 + 20, y0 + 9); }
  if (!marked) return;
  for (int y = 0; y < 16; y++) for (int s = 0; s < 2; s++) for (int t = 0; t < (y == 0 || y == 15 ? 4 : 1); t++) dot(rgb, s ? x0 + 27 - t : x0 - 5 + t, y0 + y, ink);
}

static void words(uint8_t *rgb, const WorldPage *w, const char *none, const uint8_t *rom, size_t rom_size, int tick) {
  const char *say = w->n ? w->item[w->sel].name : none;
  enum { STILL = 120, GAP = 40 };
  if (!w->n) { line(rgb, say, UI_W / 2 - width_of(say) / 2, LINE_Y0, rom, rom_size); return; }
  // the name in the middle for a while, then what it does runs through, and again
  int about = width_of(w->item[w->sel].about), run = (about + LINE_W + GAP), t = tick % (STILL + run);
  if (t < STILL) line(rgb, say, UI_W / 2 - width_of(say) / 2, LINE_Y0, rom, rom_size);
  else line(rgb, w->item[w->sel].about, BAG_X1 - (t - STILL), LINE_Y0, rom, rom_size);
}

void world_page_paint(uint8_t *rgb, int wide, const WorldPage *w, const char *none, const uint8_t *rom, size_t rom_size, const uint8_t *palettes, int tick) {
  across = wide;
  blank(rgb, BAG_Y0, BAG_Y1);
  blank(rgb, LINE_Y0, LINE_Y1);
  for (int i = 0; i < w->n; i++) {
    const WorldItem *q = &w->item[i];
    int x0 = LEFT + i % WORLD_COLUMNS * ACROSS, y0 = TOP + i / WORLD_COLUMNS * DOWN;
    thing(rgb, q, x0, y0, i == w->sel, palettes);
  }
  words(rgb, w, none, rom, rom_size, tick);
}

// The menu goes on to the right of the game's picture: its frame is drawn on with its own tiles, and in it, one below the other, are the things.
void world_panel_paint(uint8_t *rgb, int wide, const WorldPage *w, bool inside, const uint8_t *rom, size_t rom_size, const uint8_t *palettes, int tick) {
  enum { TILE = 8, FRAME_Y0 = 16, FRAME_Y1 = 144, ROOM = FRAME_Y1 - FRAME_Y0 - 2 * TILE, STEP_MAX = 24, NARROW = 44 };
  int side = (wide - UI_W) / 2, right = UI_W + side, inner = side >= NARROW ? right - TILE : right, step = w->n ? ROOM / w->n : 0;
  if (step > STEP_MAX) step = STEP_MAX;
  across = wide;
  uint8_t paper[3];
  memcpy(paper, rgb + ((BAG_Y1 - 4) * across + BAG_X0 + 4) * 3, 3);
  for (int y = FRAME_Y0; y < FRAME_Y1; y++) for (int x = UI_W; x < right; x++) {
    bool edge = y < FRAME_Y0 + TILE || y >= FRAME_Y1 - TILE;
    const uint8_t *c = x >= inner ? rgb + (y * across + UI_W - TILE + x - inner) * 3 : edge ? rgb + (y * across + TILE + x % TILE) * 3 : paper;
    memcpy(rgb + (y * across + x) * 3, c, 3);
  }
  from = UI_W;
  until = inner;
  int x0 = UI_W + (inner - UI_W - 32) / 2 + 5;
  for (int i = 0; i < w->n; i++) thing(rgb, &w->item[i], x0, FRAME_Y0 + TILE + i * step + (step - 16) / 2, inside && i == w->sel, palettes);
  from = BAG_X0;
  until = BAG_X1;
  if (!inside) return;
  blank(rgb, LINE_Y0, LINE_Y1);
  words(rgb, w, "", rom, rom_size, tick);
}
