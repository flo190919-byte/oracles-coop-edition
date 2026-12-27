#include "game/heroes.h"
#include "game/game.h"
#include "game/loadout.h"
#include "game/pictures.h"
#include "hooks/hooks.h"
#include "hw/render.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { HALF = HERO_BOX / 2, P_SHADOW = HERO_COLOURS, P_ONOX, P_GOLD, WALK = 0x54, WALK_ON = 0x80, SPLASH = 0x0b, SPLASH_END = 0x0c };
enum { FIRST_BOSS = 0x70, LAST_BOSS = 0x7f, SMOG = 0x7c, ENEMY_GANON = 0x04 };

typedef struct { bool there; uint8_t px[4][2][HERO_BOX][HERO_BOX]; } Looks;
static Looks looks[HEROES];

// b: 5 bits each, the lowest is red
static const uint16_t own[][4] = {{0x7fff, 0x0000, 0x2483, 0x51ad},          // a shadow: black, night blue, grey violet
                                   {0x7fff, 0x0000, 0x0174, 0x3b9f},          // Onox' armour: paletteData48c8
                                   {0x7fff, 0x0000, 0x0174, 0x169b},          // between its two
                                   {0x7fff, 0x0000, 0x7e8c, 0x7fff}, {0x7fff, 0x0000, 0x0d54, 0x2b7f}, {0x7fff, 0x0000, 0x6086, 0x7f35},      // what the hero fights with (rival.h)
                                   // the tunics: Link's own palette with another second colour, his face as it is
                                   {0x7fff, 0x0000, 0x0aff, 0x475f}, {0x7fff, 0x0000, 0x2108, 0x475f}, {0x7fff, 0x0000, 0x6050, 0x475f}, {0x7fff, 0x0000, 0x77bd, 0x475f}, {0x7fff, 0x0000, 0x599f, 0x475f}, {0x7fff, 0x0000, 0x5ec4, 0x475f}};
int hero_colour(int palette, int colour) { return palette >= HERO_COLOURS && palette < HERO_TUNICS + 6 ? own[palette - HERO_COLOURS][colour & 3] : 0; }

static size_t at_bank(int bank, int address) { return (size_t)(bank & 0x3f) * 0x4000 + (size_t)(address & 0x3fff); }
static uint8_t rd(const GB *gb, size_t at) { return at < gb->rom_size ? gb->rom[at] : 0; }
static int word(const GB *gb, size_t at) { return rd(gb, at) | rd(gb, at + 1) << 8; }

static void sprite(uint8_t px[HERO_BOX][HERO_BOX], const uint8_t *tiles, int top, int left, int attr, int palette) {
  for (int y = 0; y < 16; y++) for (int x = 0; x < 8; x++) {
    const uint8_t *row = tiles + (attr & 0x40 ? 15 - y : y) * 2;
    int bit = attr & 0x20 ? x : 7 - x, c = (row[0] >> bit & 1) | (row[1] >> bit & 1) << 1, py = top + y, qx = left + x;
    if (c && py >= 0 && py < HERO_BOX && qx >= 0 && qx < HERO_BOX) px[py][qx] = (uint8_t)(palette << 2 | c);
  }
}

// Where each stands in a game: an interaction or an enemy, with the pictures, the first tile and the palette it has there, and which of
// its animations look up, right, down and left. Two frames of each are the steps.
typedef struct { uint8_t hero, seasons, enemy, id, gfx, base, palette, animation[4]; } Source;
static const Source sources[] = {
  {HERO_NAYRU, 0, 0, 0x36, 0x26, 0, 1, {0, 1, 2, 3}},
  {HERO_DIN, 1, 0, 0xa5, 0x13, 0, 0, {0, 1, 2, 3}},
  {HERO_FARORE, 1, 0, 0x10, 0x4b, 0, 0, {0, 1, 2, 3}},
  {HERO_ZELDA, 0, 0, 0xad, 0x11, 0, 0, {0, 1, 2, 3}}, {HERO_ZELDA, 1, 0, 0x44, 0x11, 0, 0, {0, 1, 2, 3}},
  {HERO_IMPA, 0, 0, 0x4f, 0x0f, 0, 2, {0, 1, 2, 3}}, {HERO_IMPA, 1, 0, 0x9d, 0x0f, 0, 2, {0, 1, 2, 3}},
  {HERO_VERAN, 0, 1, 0x06, 0xd4, 0, 1, {0, 1, 2, 3}},
  {HERO_ONOX, 1, 1, 0x02, 0xbd, 0, 6, {0, 0, 0, 0}},
  {HERO_TWINROVA, 0, 1, 0x03, 0x33, 0, 2, {0, 1, 2, 3}}, {HERO_TWINROVA, 1, 1, 0x03, 0x24, 0, 2, {0, 1, 2, 3}},
};

static int colour_of(int v) {
  static const uint16_t usual[6][4] = {{0x7fff, 0, 0x22a2, 0x475f}, {0x7fff, 0, 0x7e03, 0x475f}, {0x7fff, 0, 0x143f, 0x475f}, {0x7fff, 0, 0x05ff, 0x475f}, {0x7fff, 0x7eae, 0x7c00, 0}, {0x7fff, 0x1adf, 0x001b, 0}};     // standardSpritePaletteData
  return v >> 2 >= HERO_COLOURS ? hero_colour(v >> 2, v & 3) : usual[v >> 2 < 6 ? v >> 2 : 0][v & 3];
}

// Who is far bigger than Link, made as big as he is: 14 pixels at most and an outline, feet and middle where Link's are. A face
// gets more of the room than it has, as with everybody else that small. Rows end at top, head and bottom, columns at left, face_l, face_r and right; rows, head_rows, cols and
// face_cols: how many pixels these get; mix: the colours there are to choose from.
typedef struct { uint8_t hero, top, head, bottom, left, face_l, face_r, right, rows, head_rows, cols, face_cols, mix[4]; } Shrink;
static const Shrink shrinks[] = {
  {HERO_ONOX, 0, 20, 40, 8, 17, 31, 40, 14, 7, 14, 8, {P_ONOX << 2 | 2, P_GOLD << 2 | 3, P_ONOX << 2 | 3}}};

static void shrink(const Shrink *s, uint8_t px[HERO_BOX][HERO_BOX]) {
  enum { SIZE = 16, FINE = 8 };         // eighths of a pixel
  uint8_t small[SIZE][SIZE] = {{0}};
  int side = (s->cols - s->face_cols) / 2, from_y = SIZE - 1 - s->rows, from_x = (SIZE - s->cols) / 2, y[SIZE + 1], x[SIZE + 1];
  for (int i = 0; i <= s->rows; i++) y[i] = FINE * (i <= s->head_rows ? s->top + (float)(s->head - s->top) * i / s->head_rows : s->head + (float)(s->bottom - s->head) * (i - s->head_rows) / (s->rows - s->head_rows)) + 0.5f;
  for (int i = 0; i <= s->cols; i++) x[i] = FINE * (i <= side ? s->left + (float)(s->face_l - s->left) * i / side : i <= side + s->face_cols ? s->face_l + (float)(s->face_r - s->face_l) * (i - side) / s->face_cols
                                                    : s->face_r + (float)(s->right - s->face_r) * (i - side - s->face_cols) / side) + 0.5f;
  for (int r = 0; r < s->rows; r++) for (int c = 0; c < s->cols; c++) {
    int all = 0, black = 0, coloured = 0, sum[3] = {0};
    for (int fy = y[r]; fy < y[r + 1]; fy++) for (int fx = x[c]; fx < x[c + 1]; fx++, all++) {
      int v = px[fy / FINE][fx / FINE];
      if ((v & 3) == 1) black++;
      if ((v & 3) < 2) continue;
      coloured++;
      for (int k = 0; k < 3; k++) sum[k] += colour_of(v) >> k * 5 & 31;
    }
    if ((black + coloured) * 10 < all * 7) continue;
    if (black * 10 > (black + coloured) * 6) { small[from_y + r][from_x + c] = s->mix[0] - 1; continue; }
    float best = 1e9f;
    for (int m = 0; m < 4 && s->mix[m]; m++) {
      static const float eye[3] = {0.3f, 0.59f, 0.11f};
      float off = 0;
      for (int k = 0; k < 3; k++) { float d = (float)sum[k] / (float)coloured - (float)(colour_of(s->mix[m]) >> k * 5 & 31); off += eye[k] * d * d; }
      if (off < best) { best = off; small[from_y + r][from_x + c] = s->mix[m]; }
    }
  }
  memset(px, 0, HERO_BOX * HERO_BOX);
  for (int r = 0; r < SIZE; r++) for (int c = 0; c < SIZE; c++) {
    bool rim = !small[r][c] && ((r && small[r - 1][c]) || (r < SIZE - 1 && small[r + 1][c]) || (c && small[r][c - 1]) || (c < SIZE - 1 && small[r][c + 1]));
    px[HALF - SIZE / 2 + r][HALF - SIZE / 2 + c] = rim ? s->mix[0] - 1 : small[r][c];
  }
}

static void read_source(GB *gb, const Source *s) {
  Looks *l = &looks[s->hero];
  int bank = s->enemy ? SYMBANK(enemyAnimationTable) : GV(0x16, 0x14), layouts = (game_seasons ? 0x12 : 0x13) + !s->enemy;
  int list = word(gb, at_bank(bank, (s->enemy ? SYM(enemyAnimationTable) : interactionAnimationTable_bank16) + s->id * 2));
  int frames = word(gb, at_bank(bank, (s->enemy ? SYM(enemyOamDataTable) : interactionAnimationFrameTable_bank16) + s->id * 2));
  memset(l, 0, sizeof *l);
  for (int d = 0; d < 4; d++) {
    size_t animation = at_bank(bank, word(gb, at_bank(bank, list + s->animation[d] * 2)));
    for (int step = 0; step < 2; step++, animation += 3) {
      if (rd(gb, animation) == 0xff) { memcpy(l->px[d][step], l->px[d][0], sizeof l->px[d][0]); break; }
      size_t layout = at_bank(layouts, word(gb, at_bank(bank, frames + rd(gb, animation + 1))));
      int n = rd(gb, layout++), loaded = -1;
      uint8_t sheet[PICTURE_SHEET];
      if (n > 24) return;
      for (int i = n - 1; i >= 0; i--) {                        // the first sprite is on top
        size_t e = layout + (size_t)i * 4;
        int tile = s->base + (rd(gb, e + 2) & 0xfe), attr = s->palette ^ rd(gb, e + 3), want = s->gfx + tile / (PICTURE_SHEET / 16), palette = attr & 7;
        if (want != loaded) picture_sheet(gb, loaded = want, sheet);
        if (s->hero == HERO_ONOX && palette == 6) palette = P_ONOX;
        sprite(l->px[d][step], sheet + tile % (PICTURE_SHEET / 16) * 16, (int8_t)rd(gb, e) - 16 + HALF, (int8_t)rd(gb, e + 1) - 8 + HALF, attr, palette);
      }
    }
  }
  for (size_t i = 0; i < sizeof shrinks / sizeof *shrinks; i++) if (shrinks[i].hero == s->hero) for (int k = 0; k < 8; k++) shrink(&shrinks[i], l->px[k / 2][k % 2]);
  l->there = true;
}

// Link himself, for his picture in the menu (getSpecialObjectGraphicsFrame).
static void read_link(GB *gb) {
  bool eu = gb->rom[0x142] == 'P';
  int tables = SYMBANK(specialObjectGraphicsTable), layouts = game_seasons ? 0x12 : 0x13;
  memset(&looks[HERO_LINK], 0, sizeof looks[HERO_LINK]);
  for (int d = 0; d < 4; d++) for (int step = 0; step < 2; step++) {
    size_t gfx = at_bank(tables, word(gb, at_bank(tables, SYM(specialObjectGraphicsTable))) + ((step ? WALK_ON : WALK) + d) * 3);
    int from = word(gb, gfx + 1);
    size_t layout = at_bank(layouts, word(gb, at_bank(tables, word(gb, at_bank(tables, SYM(specialObjectOamDataTable))) + rd(gb, gfx) * 2)));
    size_t tiles = at_bank((eu ? 0x1c : 0x1a) + (from & 1), from & 0x3fe0);
    int n = rd(gb, layout++);
    for (int i = n - 1; i >= 0 && n <= 8; i--) {
      size_t e = layout + (size_t)i * 4, t = tiles + (size_t)(rd(gb, e + 2) & 0xfe) * 16;
      if (t + 32 <= gb->rom_size) sprite(looks[HERO_LINK].px[d][step], gb->rom + t, (int8_t)rd(gb, e) - 16 + HALF, (int8_t)rd(gb, e + 1) - 8 + HALF, rd(gb, e + 3), rd(gb, e + 3) & 7);
    }
  }
  looks[HERO_SHADOW] = looks[HERO_LINK];
  uint8_t *p = &looks[HERO_SHADOW].px[0][0][0][0];
  for (size_t i = 0; i < sizeof looks[HERO_SHADOW].px; i++) if (p[i]) p[i] = (uint8_t)(P_SHADOW << 2 | (p[i] & 3));
  for (int h = HERO_GOLD; h < HEROES; h++) {
    looks[h] = looks[HERO_LINK];
    p = &looks[h].px[0][0][0][0];
    for (size_t i = 0; i < sizeof looks[h].px; i++) if (p[i] && !(p[i] >> 2)) p[i] = (uint8_t)((HERO_TUNICS + h - HERO_GOLD) << 2 | (p[i] & 3));
    looks[h].there = true;
  }
  looks[HERO_LINK].there = looks[HERO_SHADOW].there = true;
}

void heroes_read(GB *gb) {
  if (!looks[HERO_LINK].there) read_link(gb);
  for (size_t i = 0; i < sizeof sources / sizeof *sources; i++) if (sources[i].seasons == (game_seasons != 0) && !looks[sources[i].hero].there) read_source(gb, &sources[i]);
}

bool heroes_from_rom(const uint8_t *rom, size_t size) {
  if (size < 0x8000 || rom[0x104] != 0xce || rom[0x105] != 0xed) return false;
  GB *gb = calloc(1, sizeof *gb);
  bool ok = false;
  if (gb) {
    gb_init(gb);
    ok = gb_load_rom(gb, rom, size);
    if (ok) {
      gb_reset(gb);
      hooks_activate(gb);
      heroes_read(gb);
    }
    free(gb->samples);
  }
  free(gb);
  return ok;
}

bool hero_there(int hero) { return hero >= 0 && hero < HEROES && looks[hero].there; }
const uint8_t (*hero_frame(int hero, int direction, int step))[HERO_BOX] { return hero_there(hero) ? looks[hero].px[direction & 3][step & 1] : NULL; }

void hero_image(int hero, int direction, int step, bool shape, int tunic, uint8_t rgba[HERO_BOX * HERO_BOX * 4]) {
  const uint8_t (*px)[HERO_BOX] = hero_frame(hero, direction, step);
  memset(rgba, 0, HERO_BOX * HERO_BOX * 4);
  for (int i = 0; px && i < HERO_BOX * HERO_BOX; i++) {
    int v = px[i / HERO_BOX][i % HERO_BOX], palette = hero == HERO_LINK && !(v >> 2) ? tunic : v >> 2;
    if (!v) continue;
    int c = shape ? 0 : colour_of(palette << 2 | (v & 3));
    for (int k = 0; k < 3; k++) rgba[i * 4 + k] = (uint8_t)((c >> k * 5 & 31) << 3 | (c >> k * 5 & 31) >> 2);
    rgba[i * 4 + 3] = 255;
  }
}

typedef struct { int top, bottom, left, right; } Extent;
static bool extent(const uint8_t *px, int box, Extent *e) {
  *e = (Extent){box, -1, box, -1};
  for (int y = 0; y < box; y++) for (int x = 0; x < box; x++) if (px[y * box + x]) {
    if (y < e->top) e->top = y;
    e->bottom = y;
    if (x < e->left) e->left = x;
    if (x > e->right) e->right = x;
  }
  return e->bottom >= 0;
}

void hero_wear(int hero, uint8_t id, uint8_t frame, int direction, bool flashes, uint8_t px[HERO_ROOM][HERO_ROOM]) {
  Extent link, his;
  if (hero <= HERO_LINK || !hero_there(hero) || !extent(px[0], HERO_ROOM, &link)) return;
  if (id == 0 && frame >= SPLASH && frame <= SPLASH_END) return;                // nobody to be seen in it
  int flash = 0;
  if (flashes) for (int i = 0; i < HERO_ROOM * HERO_ROOM && !flash; i++) flash = px[i / HERO_ROOM][i % HERO_ROOM] >> 2;
  if (hero == HERO_SHADOW || hero_is_tunic(hero)) {             // Link in every pose there is
    int as = hero == HERO_SHADOW ? P_SHADOW : HERO_TUNICS + hero - HERO_GOLD;
    if (!flash) for (int i = 0; i < HERO_ROOM * HERO_ROOM; i++) { uint8_t *p = &px[i / HERO_ROOM][i % HERO_ROOM]; if (*p) *p = (uint8_t)(as << 2 | (*p & 3)); }
    return;
  }
  bool ways = id == 0 && frame >= WALK;         // these come in fours, one for each side
  const uint8_t (*from)[HERO_BOX] = hero_frame(hero, ways ? frame & 3 : direction, ways ? (frame - WALK) >> 2 & 1 : 0);
  if (!extent(from[0], HERO_BOX, &his)) return;
  int high = link.bottom - link.top + 1, tall = his.bottom - his.top + 1, wide = his.right - his.left + 1, to_h = tall, to_w = wide, rows = tall, part = 1, whole = 1;
  if (id == 0 && frame >= 0x08 && frame <= 0x0a) { part = frame == 0x08 ? 3 : 1; whole = frame == 0x08 ? 4 : frame == 0x09 ? 3 : 8; }      // down a hole
  to_h = rows = (tall * part + whole - 1) / whole;
  to_w = (wide * part + whole - 1) / whole;
  if (id == 0 && frame == 0x33) { to_h = rows = (tall + 2) / 3; }               // flattened
  else if (id == 0 && frame == 0x32) to_w = (wide + 1) / 2;
  else if (part == whole && high <= 12) rows = (tall * high + 15) / 16;        // the rest of him is under water
  int bottom = part < whole ? (link.top + link.bottom + to_h) / 2 : link.bottom, middle = part < whole || to_w != wide ? HERO_ROOM / 2 - to_w / 2 : his.left + HERO_ROOM / 2 - HALF;
  memset(px, 0, HERO_ROOM * HERO_ROOM);
  for (int y = 0; y < rows; y++) for (int x = 0; x < to_w; x++) {
    int py = bottom - rows + 1 + y, qx = middle + x;
    uint8_t v = from[his.top + y * tall / to_h][his.left + x * wide / to_w];
    if (v && py >= 0 && py < HERO_ROOM && qx >= 0 && qx < HERO_ROOM) px[py][qx] = flash ? (uint8_t)(flash << 2 | (v & 3)) : v;
  }
}

// --- who is open ------------------------------------------------------------------------------------

static struct { char path[1300]; int chosen; uint32_t open, news; } book;
enum { FROM_THE_START = 1 << HERO_LINK | 1 << HERO_NAYRU | 1 << HERO_DIN | 1 << HERO_FARORE | 1 << HERO_ZELDA | 1 << HERO_IMPA };

static void store(void) {
  FILE *f = book.path[0] ? fopen(book.path, "w") : NULL;
  if (!f) { if (book.path[0]) fprintf(stderr, "could not write %s\n", book.path); return; }
  fprintf(f, "%d %u 2\n", book.chosen, (unsigned)book.open);
  fclose(f);
}
void heroes_load(const char *path) {
  book.chosen = 0;
  book.open = 0;
  book.news = 0;
  snprintf(book.path, sizeof book.path, "%s", path);
  FILE *f = fopen(path, "r");
  int chosen, version = 1;
  unsigned open;
  if (f && fscanf(f, "%d %u %d", &chosen, &open, &version) >= 2) {
    enum { WAS_GANON = 9, WAS_TWINROVA = 10 };  // up to 1.4.1 there was one more before her; the two were opened together
    if (version < 2 && open >> WAS_TWINROVA & 1) { chosen = chosen == WAS_TWINROVA ? HERO_TWINROVA : chosen == WAS_GANON ? HERO_LINK : chosen; open &= (1u << HERO_GOLD) - 1; }
    if (chosen < 0 || chosen >= HEROES) chosen = HERO_LINK;
    book.chosen = chosen;
    book.open = open;
  }
  if (f) fclose(f);
}
bool hero_open(int hero) { return hero >= 0 && hero < HEROES && ((uint32_t)FROM_THE_START | book.open) >> hero & 1; }
int hero_chosen(void) { return hero_open(book.chosen) && hero_there(book.chosen) ? book.chosen : HERO_LINK; }
void hero_choose(int hero) { if (hero_open(hero) && hero != book.chosen) { book.chosen = hero; store(); } }
int hero_news(void) {
  for (int h = 0; h < HEROES; h++) if (book.news >> h & 1) { book.news &= ~(1u << h); return h; }
  return -1;
}
void hero_unlock(int hero) { if (hero > HERO_LINK && hero < HEROES && !hero_open(hero)) { book.open |= 1u << hero; store(); } }
static void unlock(int hero) {
  if (hero_open(hero)) return;
  book.open |= 1u << hero;
  book.news |= 1u << hero;
  store();
  fprintf(stderr, "heroes: %d is open now\n", hero);
}
void heroes_won(bool seasons) { unlock(HERO_SHADOW); unlock(seasons ? HERO_ONOX : HERO_VERAN); }

void heroes_watch(GB *gb) {
  static uint8_t before[16];            // a boss' health in each enemy's place
  static uint16_t room;
  if (!threads_parked(gb)) return;      // the game is behind with this frame
  if (!loadout_file_running(gb) || mem_rd(gb, wThreadStateBuffer + 14) != 2) { memset(before, 0, sizeof before); return; }
  uint16_t here = (uint16_t)(W8(wActiveGroup) << 8 | W8(wActiveRoom));
  if (here != room) memset(before, 0, sizeof before);
  room = here;
  for (int i = 0; i < 16; i++) {
    const uint8_t *o = &gb->wram[1][i << 8 | 0x80];
    enum { VERAN_LAST = 0x02, DRAGON_ONOX = 0x05, VERAN_FALLS = 0x0a, ONOX_FALLS = 0x0e };
    if (o[0] && !game_seasons && o[1] == VERAN_LAST && !o[2] && o[4] == VERAN_FALLS) heroes_won(false);          // before the scenes that follow
    if (o[0] && game_seasons && o[1] == DRAGON_ONOX && o[2] == 1 && o[4] == ONOX_FALLS) heroes_won(true);
    bool boss = o[0] && ((o[1] >= FIRST_BOSS && o[1] <= LAST_BOSS && (game_seasons || o[1] != SMOG)) || o[1] == ENEMY_GANON);
    uint8_t now = boss && o[4] ? o[0x29] : 0;
    if (boss && before[i] && !now && !W8(wLinkDeathTrigger)) {
      unlock(HERO_SHADOW);
      if (o[1] == ENEMY_GANON) unlock(HERO_TWINROVA);         // the end of the true finale
    }
    before[i] = now == 0x7f ? 0 : now;
  }
}

// --- instead of Link --------------------------------------------------------------------------------

static const GB *shown;
static bool drawn, was_drawn;           // was_drawn: when the picture that is shown now was made
static bool hides(const GB *gb) { return drawn && gb == shown; }

void heroes_frame(GB *gb) {
  const uint8_t *link = &gb->wram[1][w1Link_enabled & 0xfff];
  was_drawn = drawn && gb == shown;
  // Behind with this frame (much to load), the game shows the last picture again, from which we left Link out: then we go on drawing the hero.
  if (gb == shown && drawn && !threads_parked(gb) && hero_chosen() != HERO_LINK && !W8(wOpenedMenuType) && link[0]) return;
  shown = gb;
  drawn = hero_chosen() != HERO_LINK && loadout_file_running(gb) && mem_rd(gb, wThreadStateBuffer + 14) == 2 && !W8(wOpenedMenuType) && link[0] && (!link[1] || link[1] == 8 || link[1] == 9);
  gb_hides_link = hides;
}
bool hero_is_drawn(void) { return drawn || was_drawn; }
