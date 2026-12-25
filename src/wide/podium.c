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
    int top = p->y - 22 - bob;
    uint8_t own[PICTURE_RGBA];
    const uint8_t *art = p->ring >= 0 ? picture_ring(p->ring) : own;
    if (p->tunic) {
      memset(own, 0, sizeof own);
      for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++) if (tunic[y][x] != '.') { memcpy(own + (y * 16 + x) * 4, sprite_colours[p->tunic][tunic[y][x] - '1'], 3); own[(y * 16 + x) * 4 + 3] = 255; }
    } else if (p->ring < 0) picture_paint(p->in_hand ? picture_in_hand(p->seasons, p->picture, p->level) : picture_of(p->seasons, p->picture), own);
    if (!art) continue;
#define THERE(y, x) ((y) >= 0 && (x) >= 0 && (y) < 16 && (x) < 16 && art[((y) * 16 + (x)) * 4 + 3])
    static const uint8_t rim[3] = {255, 255, 255};
    for (int y = -1; y < 17; y++) for (int x = -1; x < 17; x++) {
      if (THERE(y, x)) SPOT(top + y, p->x - 8 + x, art + (y * 16 + x) * 4);
      else if (THERE(y - 1, x) || THERE(y + 1, x) || THERE(y, x - 1) || THERE(y, x + 1)) SPOT(top + y, p->x - 8 + x, rim);
    }
#undef THERE
  }
#undef SPOT
}
