#include "wide/podium.h"
#include "game/pictures.h"
#include "wide/partner.h"
#include "wide/wide.h"
#include <string.h>

enum { PLAY_TOP = 16 };

// Sixteen by sixteen, drawn for this: a stone podium, and a tunic. 1 is black, 2 the colour, 3 the light one, 4 a shade.
static const char *const stone[16] = {
  ".11111111111111.", "1333333333333331", "1322222222222231", "1322222222222231", "1333333333333331", "1444444444444441", ".11111111111111.", "..122222222441..",
  "..122222222441..", "..122222222441..", "..122222222441..", "..122222222441..", ".11111111111111.", "1322222222222441", "1444444444444441", ".11111111111111."};
static const char *const tunic[16] = {
  "................", "....111..111....", "..112213312211..", ".12222233222221.", "1222222222222221", "1222122222212221", "1221122222211221", ".11.122222221.11",
  "...1222222221...", "...1333333331...", "...1331111331...", "...1222222221...", "..122222222221..", "..122222222221..", "..122122221221..", "...11.1111.11..."};
static const uint8_t bright[8][3][3] = {{{0, 0, 0}, {16, 168, 64}, {248, 184, 120}}, {{0, 0, 0}, {40, 80, 248}, {248, 208, 152}}, {{0, 0, 0}, {240, 24, 24}, {248, 208, 152}}, {{0, 0, 0}, {248, 128, 0}, {248, 240, 160}},
                                         {{0, 0, 0}, {80, 120, 248}, {255, 255, 255}}, {{0, 0, 0}, {248, 40, 40}, {248, 224, 80}}, {{0, 0, 0}, {160, 80, 20}, {248, 200, 120}}, {{0, 0, 0}, {90, 90, 90}, {220, 220, 220}}};
void podium_draw(const GBSample *s, bool seasons, const uint8_t *rom, size_t rom_size, const PlayerState *local, const PodiumLook look[3], uint8_t *pic, int pic_w) {
  static const uint8_t grey[5][3] = {{0}, {20, 18, 30}, {150, 146, 168}, {214, 212, 228}, {104, 98, 124}}, gold[5][3] = {{0}, {40, 24, 0}, {216, 160, 40}, {255, 232, 144}, {160, 104, 24}};
  static unsigned t;
  int rx, ry, side = (pic_w - FB_W) / 2, bob = (int)(t++ / 14 % 4);
  if (!wide_play_origin(s, seasons, &rx, &ry)) return;
  own_link_read(seasons, rom, rom_size, local);
  if (bob == 3) bob = 1;
#define SPOT(room_y, room_x, c) do { \
    int sy = (room_y) - ry + PLAY_TOP, sx = (room_x) - rx, px_ = sx + side; \
    if (sy < PLAY_TOP || sy >= FB_H || px_ < 0 || px_ >= pic_w || wide_window_at(s, sx, sy) || own_link_at(local, room_y, room_x)) break; \
    memcpy(pic + ((size_t)sy * pic_w + px_) * 3, c, 3); \
  } while (0)
  for (int i = 0; i < 3; i++) {
    const PodiumLook *p = &look[i];
    for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++) if (stone[y][x] != '.') SPOT(p->y - 8 + y, p->x - 8 + x, (p->near ? gold : grey)[stone[y][x] - '0']);
    const Picture *q = p->tunic ? NULL : picture_of(p->seasons, p->picture);
    int top = p->y - 22 - bob;
    uint8_t kind[18][18] = {{0}};
    for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++) {
      if (p->tunic) { char c = tunic[y][x]; kind[y + 1][x + 1] = c >= '1' && c <= '3' ? (uint8_t)(c - '0') : 0; continue; }
      if (!q) continue;
      const uint8_t *row = q->tiles + x / 8 * 32 + y * 2;
      kind[y + 1][x + 1] = (uint8_t)((row[0] >> (7 - x % 8) & 1) | (row[1] >> (7 - x % 8) & 1) << 1);
    }
    int palette = p->tunic ? p->tunic : p->palette >= 0 ? p->palette : q ? q->palette & 7 : 0;
    static const uint8_t rim[3] = {255, 255, 255};
    for (int y = 0; y < 18; y++) for (int x = 0; x < 18; x++) {
      int c = kind[y][x];
      bool edge = !c && ((y && kind[y - 1][x]) || (x && kind[y][x - 1]) || (y < 17 && kind[y + 1][x]) || (x < 17 && kind[y][x + 1]));
      if (c) SPOT(top - 1 + y, p->x - 9 + x, bright[palette][c - 1]);
      else if (edge) SPOT(top - 1 + y, p->x - 9 + x, rim);
    }
  }
#undef SPOT
}
