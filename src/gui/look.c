// The menus' ornaments, see look.h.
#include "gui/look.h"
#include <math.h>

const UiColor GOLD = {0xe3, 0xb4, 0x4a}, GOLD_DARK = {0x8d, 0x60, 0x20}, GOLD_LIGHT = {0xff, 0xe7, 0x9c}, CREAM = {0xfb, 0xf1, 0xd4}, INK = {0x33, 0x1e, 0x0e},
              BARK = {0x1a, 0x10, 0x08}, OAK = {0x46, 0x2d, 0x19}, PAPER = {0xec, 0xda, 0xa8}, FOREST = {0x20, 0x3d, 0x29};

#define LOOKS 1024
static GuiLook looks[LOOKS];
static int n_looks;
void gui_look_begin(void) { n_looks = 0; }
void *gui_look(GuiLookKind kind, UiColor edge, bool lit) {
  GuiLook *l = &looks[n_looks < LOOKS - 1 ? n_looks++ : n_looks];
  *l = (GuiLook){kind, edge, lit};
  return l;
}

int gui_look_pixel(void) { return (int)fmaxf(1, roundf(gui_scale() * 1.4f)); }

typedef struct { int x, y, w, h; } Box;
static Box box(Clay_BoundingBox b) {
  int x = (int)roundf(b.x), y = (int)roundf(b.y);
  return (Box){x, y, (int)roundf(b.x + b.width) - x, (int)roundf(b.y + b.height) - y};
}
static Box in(Box b, int by) { return (Box){b.x + by, b.y + by, b.w - 2 * by, b.h - 2 * by}; }

static void rect(int x, int y, int w, int h, UiColor c, int alpha) {
  if (w <= 0 || h <= 0 || alpha <= 0) return;
  SDL_Renderer *r = gui_renderer();
  SDL_SetRenderDrawColor(r, c.r, c.g, c.b, (Uint8)alpha);
  SDL_RenderFillRect(r, &(SDL_FRect){(float)x, (float)y, (float)w, (float)h});
}

static UiColor blend(UiColor a, UiColor b, float part) {
  return (UiColor){(uint8_t)((float)a.r + (float)(b.r - a.r) * part), (uint8_t)((float)a.g + (float)(b.g - a.g) * part), (uint8_t)((float)a.b + (float)(b.b - a.b) * part)};
}

// ---- grounds: small patterns that repeat, in whole ornament pixels ----

enum { TILE = 32 };
typedef enum { LEAVES, GRAIN, FIBRES, PATTERNS } Pattern;
static SDL_Texture *patterns[PATTERNS];
static SDL_Renderer *patterns_of;

static uint32_t noise(uint32_t x, uint32_t y) { uint32_t h = x * 374761393u + y * 668265263u; h = (h ^ (h >> 13)) * 1274126177u; return h ^ (h >> 16); }

static SDL_Texture *pattern(Pattern p) {
  SDL_Renderer *r = gui_renderer();
  if (patterns_of != r) { for (int i = 0; i < PATTERNS; i++) patterns[i] = NULL; patterns_of = r; }
  if (patterns[p]) return patterns[p];
  static const char *const leaf[8] = {"...##...", "..#++#..", ".#++++#.", "#++#+++#", ".#+#++#.", "..###...", "...#....", "..#....."};
  SDL_Surface *s = SDL_CreateSurface(TILE, TILE, SDL_PIXELFORMAT_RGBA32);
  if (!s) return NULL;
  for (int y = 0; y < TILE; y++) for (int x = 0; x < TILE; x++) {
    int light = 0;              // above 0 the ground gets lighter, below it darker
    if (p == LEAVES) {
      for (int k = 0; k < 2; k++) {
        int lx = x - (k ? 20 : 4), ly = y - (k ? 20 : 4);
        if (lx >= 0 && lx < 8 && ly >= 0 && ly < 8) { char c = leaf[ly][k ? 7 - lx : lx]; light = c == '#' ? -26 : c == '+' ? 11 : 0; }
      }
    } else if (p == GRAIN) {
      int row = y / 2, from = (int)(noise(1, (uint32_t)row) % TILE), run = 8 + (int)(noise(2, (uint32_t)row) % 18);
      if (y % 2 == 0 && (x - from + TILE) % TILE < run) light = row % 3 == 0 ? -34 : row % 3 == 1 ? 9 : -14;
    } else {
      uint32_t n = noise((uint32_t)x, (uint32_t)y) % 100;
      light = n < 5 ? -20 : n > 94 ? 40 : 0;
    }
    uint8_t *q = (uint8_t *)s->pixels + (size_t)y * s->pitch + x * 4;
    q[0] = q[1] = q[2] = light > 0 ? 255 : 0;
    if (light > 0) q[2] = 190;
    q[3] = (uint8_t)abs(light);
  }
  patterns[p] = SDL_CreateTextureFromSurface(r, s);
  SDL_DestroySurface(s);
  if (patterns[p]) { SDL_SetTextureScaleMode(patterns[p], SDL_SCALEMODE_NEAREST); SDL_SetTextureBlendMode(patterns[p], SDL_BLENDMODE_BLEND); }
  return patterns[p];
}

static void ground(Box b, Pattern p, int px) {
  SDL_Texture *t = b.w > 0 && b.h > 0 ? pattern(p) : NULL;
  if (t) SDL_RenderTextureTiled(gui_renderer(), t, NULL, (float)px, &(SDL_FRect){(float)b.x, (float)b.y, (float)b.w, (float)b.h});
}

static void shadow(Box b, UiColor c, float from, float to) {
  if (b.w <= 0 || b.h <= 0) return;
  SDL_FColor a = {c.r / 255.0f, c.g / 255.0f, c.b / 255.0f, from}, z = a;
  z.a = to;
  float x0 = (float)b.x, y0 = (float)b.y, x1 = (float)(b.x + b.w), y1 = (float)(b.y + b.h);
  SDL_Vertex v[4] = {{{x0, y0}, a, {0}}, {{x1, y0}, a, {0}}, {{x1, y1}, z, {0}}, {{x0, y1}, z, {0}}};
  SDL_RenderGeometry(gui_renderer(), NULL, v, 4, (const int[]){0, 1, 2, 0, 2, 3}, 6);
}

// ---- boxes whose corners are cut out by a square n wide ----

static void notched(Box b, int n, UiColor c, int alpha) {
  if (2 * n >= b.w || 2 * n >= b.h) n = 0;
  rect(b.x + n, b.y, b.w - 2 * n, b.h, c, alpha);
  if (n) { rect(b.x, b.y + n, n, b.h - 2 * n, c, alpha); rect(b.x + b.w - n, b.y + n, n, b.h - 2 * n, c, alpha); }
}
static void notched_ground(Box b, int n, Pattern p, int px) {
  if (2 * n >= b.w || 2 * n >= b.h) n = 0;
  ground((Box){b.x + n, b.y, b.w - 2 * n, b.h}, p, px);
  if (n) { ground((Box){b.x, b.y + n, n, b.h - 2 * n}, p, px); ground((Box){b.x + b.w - n, b.y + n, n, b.h - 2 * n}, p, px); }
}

// ---- small ornaments: G gold, L light, D dark gold, O outline, E emerald, M mint, W white ----

static bool green;              // the pointer on gold is an emerald one
static void stamp(const char *const *rows, int w, int h, int x, int y, int px, bool flip_x, bool flip_y) {
  for (int j = 0; j < h; j++) for (int i = 0; i < w;) {
    char c = rows[flip_y ? h - 1 - j : j][flip_x ? w - 1 - i : i];
    int run = 1;
    while (i + run < w && rows[flip_y ? h - 1 - j : j][flip_x ? w - 1 - i - run : i + run] == c) run++;
    if (green) c = c == 'G' ? 'E' : c == 'L' ? 'M' : c == 'D' ? 'E' : c;
    UiColor k = c == 'G' ? GOLD : c == 'L' ? GOLD_LIGHT : c == 'D' ? GOLD_DARK : c == 'O' ? BARK : c == 'E' ? (UiColor){0x2f, 0xa0, 0x57} : c == 'M' ? (UiColor){0x8c, 0xe8, 0x8e} : (UiColor){255, 255, 255};
    if (c != '.') rect(x + i * px, y + j * px, run * px, px, k, 255);
    i += run;
  }
}

// A leaf that curls out of the corner, with a berry where the frame is cut.
static const char *const corner[15] = {
  ".OOOO..........",
  "OGLLGO.........",
  "OLWEEGO.OOOO...",
  "OLEEEDOOGLLGO..",
  "OGEEEDOGLGGGGO.",
  ".OGDDOOGGDDDGDO",
  "..OOOOGGDOOODDO",
  "...OGGGDO...OO.",
  "..OGLGDO.......",
  "..OLGDO........",
  "..OLGDO........",
  "..OGGDO........",
  "...OGGDO.......",
  "....ODDO.......",
  ".....OO........"};
// the middle of a page's upper edge: a seedling
static const char *const seedling[9] = {
  "..OOOO.....OOOO..",
  ".OEMMEO...OEMMEO.",
  "OEMMEEEO.OEEEMMEO",
  "OEEEEEEEOEEEEEEEO",
  ".OOEEEEEOEEEEEOO.",
  "...OOOEEEEEOOO...",
  ".OOOOOOGEGOOOOOO.",
  "OGLLLGGGLGGGLLLGO",
  ".OOOODDDDDDDOOOO."};
static const char *const gem[11] = {
  "...OOO...",
  "..OGLGO..",
  ".OGMMEGO.",
  "OGMWMEEGO",
  "OLMWMEEDO",
  "OLMMMEEDO",
  "OLMMEEEDO",
  "OGMEEEEDO",
  ".OGEEEDO.",
  "..OGDDO..",
  "...OOO..."};
static const char *const pointer[9] = {
  "OOO......",
  "OLGOO....",
  "OGLGGOO..",
  ".OGLGGGO.",
  "..OGLGGGO",
  ".OGGGGDO.",
  "OGGGDOO..",
  "OGDOO....",
  "OOO......"};

static void panel(Box b, Clay_Color c, int px) {
  UiColor field = {(uint8_t)c.r, (uint8_t)c.g, (uint8_t)c.b};
  int n = 4 * px;
  rect(b.x + 3 * px, b.y + b.h, b.w - 6 * px, 2 * px, BARK, 110);       // it stands off what is behind
  notched(b, n, BARK, 255);
  notched(in(b, px), n, GOLD, 255);
  rect(b.x + px + n, b.y + px, b.w - 2 * (px + n), px, GOLD_LIGHT, 255);
  notched(in(b, 2 * px), n, GOLD_DARK, 255);
  notched(in(b, 3 * px), n, BARK, 255);
  notched(in(b, 5 * px), n, blend(GOLD, GOLD_DARK, 0.35f), 255);
  Box f = in(b, 6 * px);
  notched(f, n, field, 255);
  notched_ground(f, n, LEAVES, px);
  Box top = {f.x + n, f.y, f.w - 2 * n, f.h / 5}, low = {f.x + n, f.y + f.h - f.h / 4, f.w - 2 * n, f.h / 4};
  shadow(top, (UiColor){255, 236, 170}, 0.07f, 0);
  shadow(low, BARK, 0, 0.28f);
  for (int i = 0; i < 4; i++) {
    bool right = i & 1, under = i & 2;
    stamp(corner, 15, 15, right ? b.x + b.w - 14 * px : b.x - px, under ? b.y + b.h - 14 * px : b.y - px, px, right, under);
  }
  stamp(seedling, 17, 9, b.x + b.w / 2 - 17 * px / 2, b.y - 5 * px, px, false, false);
}

static void board(Box b, Clay_Color c, const GuiLook *l, int px) {
  UiColor field = {(uint8_t)c.r, (uint8_t)c.g, (uint8_t)c.b};
  bool paper = l->kind == LOOK_PAPER;
  int n = b.h >= 14 * px ? 2 * px : px, wide = l->lit ? 2 * px : px;
  notched(b, n, BARK, (int)c.a);
  notched(in(b, px), n, l->lit ? GOLD_LIGHT : l->edge, (int)c.a);
  if (l->lit) notched(in(b, 2 * px), n, GOLD_DARK, (int)c.a);
  Box f = in(b, px + wide);
  notched(f, n, field, (int)c.a);
  if (c.a > 200) notched_ground(f, n, paper ? FIBRES : GRAIN, px);
  // let in: the upper edge throws a shadow, the lower one catches the light
  rect(f.x + n, f.y, f.w - 2 * n, px, BARK, paper ? 70 : 120);
  rect(f.x + n, f.y + f.h - px, f.w - 2 * n, px, paper ? (UiColor){255, 250, 225} : (UiColor){255, 226, 160}, paper ? 120 : 34);
}

static void plaque(Box b, Clay_Color c, const GuiLook *l, int px) {
  UiColor field = {(uint8_t)c.r, (uint8_t)c.g, (uint8_t)c.b};
  int a = (int)c.a, n = b.h >= 12 * px ? 2 * px : px;
  if (l->kind == LOOK_MARK) for (int i = 0; i < 4; i++) {
    int half = (4 - i) * px, x = b.x + b.w / 2, y = b.y + b.h + (i - 1) * px;
    rect(x - half - px, y, 2 * half + 2 * px, px, BARK, a);
    if (i < 3) rect(x - half, y, 2 * half, px, i ? GOLD_DARK : l->edge, a);
  }
  notched(b, n, BARK, a);
  notched(in(b, px), n, l->lit ? GOLD_LIGHT : l->edge, a);
  if (l->lit) notched(in(b, 2 * px), n, GOLD_DARK, a);
  Box f = in(b, l->lit ? 3 * px : 2 * px);
  notched(f, n, field, a);
  // raised: light from above
  rect(f.x + n, f.y, f.w - 2 * n, px, blend(field, (UiColor){255, 255, 255}, 0.35f), a);
  rect(f.x + n, f.y + f.h - px, f.w - 2 * n, px, blend(field, BARK, 0.4f), a);
}

void gui_look_draw(Clay_BoundingBox at, Clay_Color c, const GuiLook *l) {
  Box b = box(at);
  int px = gui_look_pixel();
  switch (l->kind) {
  case LOOK_GROUND:
    rect(b.x, b.y, b.w, b.h, (UiColor){(uint8_t)c.r, (uint8_t)c.g, (uint8_t)c.b}, (int)c.a);
    ground(b, LEAVES, 2 * px);
    shadow((Box){b.x, b.y, b.w, b.h / 3}, BARK, 0.45f, 0);
    shadow((Box){b.x, b.y + b.h - b.h / 3, b.w, b.h / 3}, BARK, 0, 0.55f);
    break;
  case LOOK_PANEL: panel(b, c, px); break;
  case LOOK_WOOD:
  case LOOK_PAPER: board(b, c, l, px); break;
  case LOOK_PLAQUE:
  case LOOK_MARK: plaque(b, c, l, px); break;
  case LOOK_BAR: {
    notched(b, px, BARK, 255);
    notched(in(b, px), px, GOLD, 255);
    rect(b.x + 2 * px, b.y + b.h - 2 * px, b.w - 4 * px, px, GOLD_DARK, 255);
    rect(b.x + 2 * px, b.y + 2 * px, b.w - 4 * px, b.h - 4 * px, BARK, 255);
    if (!l->lit) break;
    for (int i = 0; i < 2; i++) stamp(gem, 9, 11, i ? b.x + b.w - 8 * px : b.x - px, b.y + (b.h - 11 * px) / 2, px, false, false);
    break;
  }
  case LOOK_FILL: {
    UiColor k = {(uint8_t)c.r, (uint8_t)c.g, (uint8_t)c.b};
    rect(b.x, b.y, b.w, b.h, k, (int)c.a);
    rect(b.x, b.y, b.w, px, blend(k, (UiColor){255, 255, 255}, 0.55f), (int)c.a);
    rect(b.x, b.y + b.h - px, b.w, px, blend(k, BARK, 0.4f), (int)c.a);
    break;
  }
  case LOOK_CURSOR: {
    // it nudges towards what it points at
    int p = (int)fmaxf(1, floorf(fminf((float)b.w / 9, (float)b.h / 9)));
    green = !l->lit;
    stamp(pointer, 9, 9, b.x + (b.w - 9 * p) / 2 + (SDL_GetTicks() / 400 & 1 ? px / 2 : 0), b.y + (b.h - 9 * p) / 2, p, false, false);
    green = false;
    break;
  }
  }
}

void gui_look_steps(Clay_BoundingBox at, Clay_Color c, float radius, int ring) {
  Box b = box(at);
  int px = gui_look_pixel(), n = radius >= 5.0f * (float)px ? 2 * px : px;
  UiColor k = {(uint8_t)c.r, (uint8_t)c.g, (uint8_t)c.b};
  if (2 * n >= b.w || 2 * n >= b.h) n = 0;
  if (!ring) { notched(b, n, k, (int)c.a); return; }
  int a = (int)c.a, w = ring;
  rect(b.x + n, b.y, b.w - 2 * n, w, k, a);
  rect(b.x + n, b.y + b.h - w, b.w - 2 * n, w, k, a);
  rect(b.x, b.y + n, w, b.h - 2 * n, k, a);
  rect(b.x + b.w - w, b.y + n, w, b.h - 2 * n, k, a);
  if (n) for (int i = 0; i < 4; i++) {          // round the cuts
    int x = i & 1 ? b.x + b.w - n - w : b.x + w, y = i & 2 ? b.y + b.h - n - w : b.y + n;
    rect(x, y, n, w, k, a);
    rect(i & 1 ? b.x + b.w - n - w : b.x + n, i & 2 ? b.y + b.h - n : b.y + w, w, n - w > 0 ? n - w : 0, k, a);
  }
}
