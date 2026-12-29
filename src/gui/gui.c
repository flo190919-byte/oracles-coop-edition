#include "gui/gui.h"
#include "gui/look.h"
#include "stb_truetype.h"
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern const unsigned char gui_vt323[];
extern const unsigned int gui_vt323_size;
extern const unsigned char gui_font_text[], gui_font_bold[], gui_font_title[];

// One look for all pages: cream on forest green and dark wood, gold for what is chosen. In a game the ground is that world's: the
// deep green of Labrynna's past, or the autumn brown of Holodrum.
void gui_theme_hub(GuiTheme *t) {
  *t = (GuiTheme){.ink = FOREST, .paper = CREAM, .muted = {0xc9, 0xb8, 0x8a}, .soft = {0xe8, 0xd9, 0xb0}, .line = {0x5c, 0x48, 0x28}, .line_strong = {0xa5, 0x83, 0x48},
                  .hi = GOLD, .on_hi = INK, .hi_dim = GOLD_DARK, .accent = {0x8e, 0xe0, 0x78}, .error = {0xff, 0x9a, 0x7c}};
}

void gui_theme(GuiTheme *t, bool ages) {
  gui_theme_hub(t);
  t->ink = ages ? (UiColor){0x1b, 0x3a, 0x35} : (UiColor){0x3f, 0x28, 0x16};
  t->accent = ages ? (UiColor){0x8f, 0xdc, 0xf0} : (UiColor){0xff, 0xc4, 0x5e};
}

static bool hub;
void gui_set_hub(bool on) { hub = on; }
bool gui_hub(void) { return hub; }

// ---- the face: one atlas of printable ASCII and a few more letters per pixel size ----

#define EXTRA_GLYPHS 30
#define GLYPHS (95 + EXTRA_GLYPHS)      // ' '..'~', then U+00B7 and the letters of the five languages
static int extra_glyphs[EXTRA_GLYPHS] = {0xb7, 0xa1, 0xbb, 0xbf, 0xc4, 0xc9, 0xd1, 0xd6, 0xdc, 0xdf, 0xe0, 0xe1, 0xe2, 0xe4, 0xe7, 0xe8, 0xe9, 0xea, 0xec, 0xed, 0xee, 0xf1, 0xf2, 0xf3, 0xf4, 0xf6, 0xf9, 0xfa, 0xfb, 0xfc};      // all below U+0100
#define ATLAS_SIZES 24
#define ATLAS_W 1024

typedef struct {
  int size, font;                       // em size in pixels; 0 when unused
  int atlas_h;
  float ascent, line;
  stbtt_packedchar chars[GLYPHS];
  uint8_t *alpha;
  SDL_Texture *tex, *companion_tex;
  uint64_t used;
} Face;

static stbtt_fontinfo fonts[FONTS];
static const unsigned char *const font_data[FONTS] = {gui_vt323, gui_font_text, gui_font_bold, gui_font_title};
static Face faces[ATLAS_SIZES];
static uint64_t face_clock;
static SDL_Renderer *ren;

static Face *face(int which, int size) {
  if (which < 0 || which >= FONTS) which = 0;
  if (which == FONT_TEXT || which == FONT_BOLD) size = (int)roundf((float)size * 1.17f);        // a face with small letters
  if (which == FONT_TITLE) size = (int)roundf((float)size * 1.12f);
  if (size < 4) size = 4;
  Face *f = NULL, *oldest = &faces[0];
  for (int i = 0; i < ATLAS_SIZES && !f; i++) {
    if (faces[i].size == size && faces[i].font == which) f = &faces[i];
    else if (faces[i].used < oldest->used) oldest = &faces[i];
  }
  if (!f) {
    f = oldest;
    if (f->tex) SDL_DestroyTexture(f->tex);
    if (f->companion_tex) SDL_DestroyTexture(f->companion_tex);
    free(f->alpha);
    memset(f, 0, sizeof *f);
    f->size = size;
    f->font = which;
    for (f->atlas_h = 256;; f->atlas_h *= 2) {
      f->alpha = calloc((size_t)ATLAS_W * f->atlas_h, 1);
      stbtt_pack_context pc;
      stbtt_PackBegin(&pc, f->alpha, ATLAS_W, f->atlas_h, 0, 1, NULL);
      if (which) stbtt_PackSetOversampling(&pc, 2, 1);          // spaced to the half pixel; VT323 is made of whole ones
      stbtt_pack_range ranges[2] = {
        {STBTT_POINT_SIZE((float)size), 32, NULL, GLYPHS - EXTRA_GLYPHS, f->chars, 0, 0},
        {STBTT_POINT_SIZE((float)size), 0, extra_glyphs, EXTRA_GLYPHS, f->chars + GLYPHS - EXTRA_GLYPHS, 0, 0},
      };
      bool ok = stbtt_PackFontRanges(&pc, font_data[which], 0, ranges, 2) != 0;
      // the headings' own figures are hard to read: they take those of the bold face
      if (which == FONT_TITLE && ok) ok = stbtt_PackFontRange(&pc, font_data[FONT_BOLD], 0, STBTT_POINT_SIZE((float)size * 1.04f), '0', 10, f->chars + '0' - 32) != 0;
      stbtt_PackEnd(&pc);
      if (ok || f->atlas_h >= 8192) break;
      free(f->alpha);
    }
    int ascent, descent, gap;
    stbtt_GetFontVMetrics(&fonts[which], &ascent, &descent, &gap);
    float s = stbtt_ScaleForMappingEmToPixels(&fonts[which], (float)size);
    f->ascent = ascent * s;
    f->line = (ascent - descent) * s;
    if (which == FONT_TEXT || which == FONT_BOLD) f->chars[0].xadvance += (float)size * 0.05f;          // its spaces are narrow
  }
  f->used = ++face_clock;
  return f;
}

static SDL_Texture *face_texture(Face *f, SDL_Renderer *target) {
  SDL_Texture **texture = target == ren ? &f->tex : &f->companion_tex;
  if (*texture || !target) return *texture;
  SDL_Surface *s = SDL_CreateSurface(ATLAS_W, f->atlas_h, SDL_PIXELFORMAT_RGBA32);
  if (!s) return NULL;
  for (int y = 0; y < f->atlas_h; y++) {
    uint8_t *row = (uint8_t *)s->pixels + (size_t)y * s->pitch;
    for (int x = 0; x < ATLAS_W; x++) {
      row[x * 4] = row[x * 4 + 1] = row[x * 4 + 2] = 255;
      row[x * 4 + 3] = f->alpha[(size_t)y * ATLAS_W + x];
    }
  }
  *texture = SDL_CreateTextureFromSurface(target, s);
  SDL_DestroySurface(s);
  if (*texture) SDL_SetTextureBlendMode(*texture, SDL_BLENDMODE_BLEND);
  return *texture;
}

// The glyph for the next character of s (UTF-8), and how many bytes it used.
static int glyph(const char *s, int32_t left, int *bytes) {
  unsigned char c = (unsigned char)s[0];
  *bytes = 1;
  if (c >= 32 && c < 127) return c - 32;
  if ((c == 0xc2 || c == 0xc3) && left > 1) {
    int code = (c & 3) << 6 | ((unsigned char)s[1] & 0x3f);
    for (int i = 0; i < EXTRA_GLYPHS; i++) if (extra_glyphs[i] == code) { *bytes = 2; return GLYPHS - EXTRA_GLYPHS + i; }
  }
  if (c >= 0xc0) while (*bytes < left && ((unsigned char)s[*bytes] & 0xc0) == 0x80) (*bytes)++;
  return '?' - 32;
}

static Clay_Dimensions measure(Clay_StringSlice text, Clay_TextElementConfig *config, void *user) {
  (void)user;
  Face *f = face(config->fontId, config->fontSize);
  float w = 0;
  for (int32_t i = 0; i < text.length;) {
    int n, g = glyph(text.chars + i, text.length - i, &n);
    w += f->chars[g].xadvance + config->letterSpacing;
    i += n;
  }
  return (Clay_Dimensions){w, config->lineHeight ? config->lineHeight : f->line};
}

static void draw_text(const Clay_RenderCommand *cmd) {
  const Clay_TextRenderData *t = &cmd->renderData.text;
  Face *f = face(t->fontId, t->fontSize);
  SDL_Texture *tex = face_texture(f, ren);
  if (!tex) return;
  SDL_SetTextureColorMod(tex, (Uint8)t->textColor.r, (Uint8)t->textColor.g, (Uint8)t->textColor.b);
  SDL_SetTextureAlphaMod(tex, (Uint8)t->textColor.a);
  float x = roundf(cmd->boundingBox.x), y = roundf(cmd->boundingBox.y + f->ascent);
  if (t->lineHeight) y += roundf((t->lineHeight - f->line) / 2);
  for (int32_t i = 0; i < t->stringContents.length;) {
    int n, g = glyph(t->stringContents.chars + i, t->stringContents.length - i, &n);
    stbtt_aligned_quad q;
    stbtt_GetPackedQuad(f->chars, ATLAS_W, f->atlas_h, g, &x, &y, &q, !f->font);
    SDL_FRect src = {q.s0 * ATLAS_W, q.t0 * f->atlas_h, (q.s1 - q.s0) * ATLAS_W, (q.t1 - q.t0) * f->atlas_h};
    SDL_FRect dst = {q.x0, q.y0, q.x1 - q.x0, q.y1 - q.y0};
    if (dst.w > 0) SDL_RenderTexture(ren, tex, &src, &dst);
    x += t->letterSpacing;
    i += n;
  }
}

static void draw_label(SDL_Renderer *target, bool centered, const char *s, float cx, float cy, float size, UiColor c, uint8_t alpha) {
  Face *f = face(FONT_VT323, (int)roundf(size));
  SDL_Texture *tex = face_texture(f, target);
  if (!tex) return;
  int32_t len = (int32_t)strlen(s);
  Clay_Dimensions d = measure((Clay_StringSlice){.length = len, .chars = s}, &(Clay_TextElementConfig){.fontSize = (uint16_t)f->size}, NULL);
  SDL_SetTextureColorMod(tex, c.r, c.g, c.b);
  SDL_SetTextureAlphaMod(tex, alpha);
  // the capitals, not the line, are centred: half the height of H below cy is the baseline
  int x0, y0, x1, y1;
  stbtt_GetCodepointBox(&fonts[0], 'H', &x0, &y0, &x1, &y1);
  float cap = (y1 - y0) * stbtt_ScaleForMappingEmToPixels(&fonts[0], (float)f->size);
  float x = roundf(centered ? cx - d.width / 2 : cx), y = roundf(cy + cap / 2);
  for (int32_t i = 0; i < len;) {
    int n, g = glyph(s + i, len - i, &n);
    stbtt_aligned_quad q;
    stbtt_GetPackedQuad(f->chars, ATLAS_W, f->atlas_h, g, &x, &y, &q, 1);
    SDL_FRect src = {q.s0 * ATLAS_W, q.t0 * f->atlas_h, (q.s1 - q.s0) * ATLAS_W, (q.t1 - q.t0) * f->atlas_h};
    SDL_FRect dst = {q.x0, q.y0, q.x1 - q.x0, q.y1 - q.y0};
    if (dst.w > 0) SDL_RenderTexture(target, tex, &src, &dst);
    i += n;
  }
}

void gui_label(const char *s, float cx, float cy, float size, UiColor c, uint8_t alpha) {
  draw_label(ren, true, s, cx, cy, size, c, alpha);
}

void gui_companion_label(SDL_Renderer *target, const char *s, float x, float cy, int size, int rgb, bool centered) {
  UiColor c = {rgb >> 16, (rgb >> 8) & 255, rgb & 255};
  draw_label(target, centered, s, x, cy, size, c, 255);
}

void gui_companion_close(void) {
  for (int i = 0; i < ATLAS_SIZES; i++) {
    SDL_DestroyTexture(faces[i].companion_tex);
    faces[i].companion_tex = NULL;
  }
}

SDL_Renderer *gui_renderer(void) { return ren; }

// ---- Clay ----

static void on_error(Clay_ErrorData e) { fprintf(stderr, "gui: %.*s\n", (int)e.errorText.length, e.errorText.chars); }

bool gui_init(SDL_Renderer *r) {
  static bool done;
  if (r) ren = r;
  if (done) return true;
  for (int i = 0; i < FONTS; i++) if (!stbtt_InitFont(&fonts[i], font_data[i], stbtt_GetFontOffsetForIndex(font_data[i], 0))) return false;
  uint32_t size = Clay_MinMemorySize();
  void *mem = malloc(size);
  if (!mem) return false;
  Clay_Initialize(Clay_CreateArenaWithCapacityAndMemory(size, mem), (Clay_Dimensions){640, 480}, (Clay_ErrorHandler){on_error, NULL});
  Clay_SetMeasureTextFunction(measure, NULL);
  done = true;
  return true;
}

// ---- pointer input: the mouse, and the first finger of a direct touch screen ----

// what the screens offered for tapping, this frame and the last drawn one
#define TAPPABLE 128
static uint32_t tappable[2][TAPPABLE];
static int n_tappable[2];

void gui_none(void) { n_tappable[0] = n_tappable[1] = 0; }

bool gui_tappable(Clay_ElementId id) {
  for (int i = 0; i < n_tappable[1]; i++) if (tappable[1][i] == id.id) return true;
  return false;
}


#define TAP_SLOP 12.0f                  // points a press may move and still be a tap
#define PRESS_IDS 16

static struct {
  float x, y, down_x, down_y;
  bool down, pressed, released, moved, dragged, mouse, scrolled, resting;
  float rest_x, rest_y;         // where the mouse was when keys took over
  SDL_FingerID finger;
  bool finger_down;
  uint32_t press_ids[PRESS_IDS];
  int n_press;
  float wheel;
} ptr;

static float scale = 1;

static void pointer(float x, float y, int phase) {     // phase: -1 up, 0 move, 1 down
  ptr.x = x;
  ptr.y = y;
  if (phase == 1) {
    ptr.down = ptr.pressed = true;
    ptr.dragged = false;
    ptr.down_x = x;
    ptr.down_y = y;
    Clay_SetPointerState((Clay_Vector2){x, y}, true);
    Clay_ElementIdArray ids = Clay_GetPointerOverIds();
    ptr.n_press = 0;
    for (int i = 0; i < ids.length && ptr.n_press < PRESS_IDS; i++) ptr.press_ids[ptr.n_press++] = ids.internalArray[i].id;
    return;
  }
  if (ptr.down && fabsf(x - ptr.down_x) + fabsf(y - ptr.down_y) > TAP_SLOP * scale) {
    ptr.dragged = true;
    ptr.scrolled = true;
  }
  if (phase == -1) { ptr.down = false; ptr.released = true; }
  Clay_SetPointerState((Clay_Vector2){x, y}, ptr.down);
}

// The press just made landed on something the last frame offered for tapping.
static bool press_on_tappable(void) {
  for (int i = 0; i < ptr.n_press; i++)
    for (int k = 0; k < n_tappable[1]; k++) if (ptr.press_ids[i] == tappable[1][k]) return true;
  return false;
}

bool gui_event(const SDL_Event *ev, bool mouse_is_finger) {
  SDL_Renderer *r = ren;
  if (!r || !gui_init(NULL)) return false;
  switch (ev->type) {
  case SDL_EVENT_MOUSE_MOTION:
  case SDL_EVENT_MOUSE_BUTTON_DOWN:
  case SDL_EVENT_MOUSE_BUTTON_UP: {
    if (ev->motion.which == SDL_TOUCH_MOUSEID) return false;
    if (ev->type != SDL_EVENT_MOUSE_MOTION && (mouse_is_finger || ev->button.button != SDL_BUTTON_LEFT)) return false;
    float x = ev->motion.x, y = ev->motion.y;
    if (ev->type != SDL_EVENT_MOUSE_MOTION) { x = ev->button.x; y = ev->button.y; }
    SDL_RenderCoordinatesFromWindow(r, x, y, &x, &y);
    ptr.mouse = true;
    if (ev->type == SDL_EVENT_MOUSE_MOTION) {
      if (mouse_is_finger) break;
      if (ptr.resting && fabsf(x - ptr.rest_x) + fabsf(y - ptr.rest_y) > TAP_SLOP * scale) ptr.resting = false;
      ptr.moved = !ptr.resting;
      pointer(x, y, 0);
    }
    else pointer(x, y, ev->type == SDL_EVENT_MOUSE_BUTTON_DOWN ? 1 : -1);
    break;
  }
  case SDL_EVENT_MOUSE_WHEEL:
    ptr.wheel += ev->wheel.y;
    if (ev->wheel.y) ptr.scrolled = true;
    break;
  case SDL_EVENT_FINGER_DOWN:
  case SDL_EVENT_FINGER_MOTION:
  case SDL_EVENT_FINGER_UP:
  case SDL_EVENT_FINGER_CANCELED: {
    bool down = ev->type == SDL_EVENT_FINGER_DOWN;
    if (down && ptr.finger_down) return false;          // one finger drives the menus
    if (!down && (!ptr.finger_down || ev->tfinger.fingerID != ptr.finger)) return false;
    int w = 0, h = 0;
    SDL_GetCurrentRenderOutputSize(r, &w, &h);
    ptr.mouse = false;
    ptr.finger = ev->tfinger.fingerID;
    ptr.finger_down = down || ev->type == SDL_EVENT_FINGER_MOTION;
    if (ev->type == SDL_EVENT_FINGER_CANCELED) { ptr.down = false; ptr.n_press = 0; break; }
    pointer(ev->tfinger.x * w, ev->tfinger.y * h, down ? 1 : ev->type == SDL_EVENT_FINGER_UP ? -1 : 0);
    return down && press_on_tappable();
  }
  default: break;
  }
  return false;
}

bool gui_pointer_scrolled(void) { return ptr.scrolled; }
// Keys or a pad move the selection: the mouse takes it back only when it is really moved, not when the table shakes.
void gui_follow_selection(void) { ptr.scrolled = false; ptr.rest_x = ptr.x; ptr.rest_y = ptr.y; ptr.resting = true; }

bool gui_mouse_hovering(void) { return ptr.mouse; }

static bool tap_landed;

bool gui_tapped(Clay_ElementId id) {
  if (n_tappable[0] < TAPPABLE) tappable[0][n_tappable[0]++] = id.id;
  if (!ptr.released || ptr.dragged || !Clay_PointerOver(id)) return false;
  for (int i = 0; i < ptr.n_press; i++)
    if (ptr.press_ids[i] == id.id) return tap_landed = true;
  return false;
}

bool gui_take_tap(void) {
  bool t = tap_landed;
  if (t) gui_follow_selection();
  tap_landed = false;
  return t;
}

bool gui_hovered(Clay_ElementId id) { return ptr.mouse && ptr.moved && Clay_PointerOver(id); }

// Drag and wheel scrolling for Clay's clip containers, once a frame before the layout.
static void gui_update_scroll(float dt) {
  Clay_UpdateScrollContainers(true, (Clay_Vector2){0, ptr.wheel * 3}, dt);
  ptr.wheel = 0;
}

// ---- frames ----

static char strings[32768];
static size_t strings_used;

Clay_String gui_str(const char *fmt, ...) {
  if (strings_used >= sizeof strings) return (Clay_String){.length = 0, .chars = ""};
  va_list ap;
  va_start(ap, fmt);
  char *p = strings + strings_used;
  size_t room = sizeof strings - strings_used;
  int n = vsnprintf(p, room, fmt, ap);
  va_end(ap);
  if (n < 0) n = 0;
  if ((size_t)n >= room) n = (int)room - 1;
  p[n] = 0;
  strings_used += (size_t)n + 1;
  return (Clay_String){.length = n, .chars = p};
}

Clay_Color gui_rgb(UiColor c) { return (Clay_Color){c.r, c.g, c.b, 255}; }
Clay_Color gui_rgba(UiColor c, uint8_t alpha) { return (Clay_Color){c.r, c.g, c.b, alpha}; }

uint16_t gui_page_font(void) { return FONT_TEXT; }
float gui_page_font_size(void) { return 0.74f; }

Clay_TextElementConfig *gui_text(float points, UiColor c) {
  return CLAY_TEXT_CONFIG({.textColor = gui_rgb(c), .fontId = gui_page_font(), .fontSize = gui_px(points * gui_page_font_size()), .wrapMode = CLAY_TEXT_WRAP_WORDS});
}

uint16_t gui_text_width(const char *s, float points) {
  Clay_Dimensions d = measure((Clay_StringSlice){.length = (int32_t)strlen(s), .chars = s}, &(Clay_TextElementConfig){.fontId = gui_page_font(), .fontSize = gui_px(points * gui_page_font_size())}, NULL);
  return (uint16_t)ceilf(d.width);
}

uint16_t gui_width(const char *s, int font, float points) {
  Clay_Dimensions d = measure((Clay_StringSlice){.length = (int32_t)strlen(s), .chars = s}, &(Clay_TextElementConfig){.fontId = (uint16_t)font, .fontSize = gui_px(points)}, NULL);
  return (uint16_t)ceilf(d.width);
}

float gui_scale(void) { return scale; }
uint16_t gui_px(float points) { float v = roundf(points * scale); return (uint16_t)(v < 1 ? 1 : v); }

float gui_display_scale(void) {
  SDL_Window *w = ren ? SDL_GetRenderWindow(ren) : NULL;
  float s = w ? SDL_GetWindowDisplayScale(w) : 1;
  return s > 0.5f ? s : 1;
}

// ---- the hub's picture ----

static SDL_Texture *titles[2];
void gui_hub_title(bool seasons, const uint8_t *rgb) {
  SDL_DestroyTexture(titles[seasons]);
  titles[seasons] = NULL;
  if (!rgb || !ren) return;
  SDL_Texture *t = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGB24, SDL_TEXTUREACCESS_STATIC, GUI_TITLE_W, GUI_TITLE_H);
  if (!t) return;
  SDL_UpdateTexture(t, NULL, rgb, GUI_TITLE_W * 3);
  SDL_SetTextureScaleMode(t, SDL_SCALEMODE_NEAREST);
  titles[seasons] = t;
}

// A rectangle between a colour on its left (or top) and one on its right (or bottom).
static void shade(SDL_FRect r, SDL_FColor a, SDL_FColor b, bool down) {
  SDL_Vertex v[4] = {{{r.x, r.y}, a, {0}}, {{r.x + r.w, r.y}, down ? a : b, {0}}, {{r.x + r.w, r.y + r.h}, b, {0}}, {{r.x, r.y + r.h}, down ? b : a, {0}}};
  static const int corners[6] = {0, 1, 2, 0, 2, 3};
  SDL_RenderGeometry(ren, NULL, v, 4, corners, 6);
}

// The window in two halves; a title screen is as wide as its half, and its edge rows run on where that is not high enough.
static void paint_picture(int w, int h) {
  float half = ceilf(w / 2.0f), s = half / GUI_TITLE_W, th = GUI_TITLE_H * s, y = floorf((h - th) / 2);
  SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
  for (int g = 0; g < 2; g++) {
    SDL_FRect side = {g ? half : 0, 0, half, (float)h};
    if (!titles[g]) { gui_look_draw((Clay_BoundingBox){side.x, side.y, side.w, side.h}, gui_rgb(g ? (UiColor){0x5a, 0x36, 0x1a} : (UiColor){0x1f, 0x48, 0x46}), &(GuiLook){LOOK_GROUND, GOLD, false}); continue; }
    SDL_Rect clip = {(int)side.x, 0, (int)half, h};
    SDL_SetRenderClipRect(ren, &clip);
    SDL_FRect at = {side.x, y, half, th}, first = {0, 0, GUI_TITLE_W, 1}, last = {0, GUI_TITLE_H - 1, GUI_TITLE_W, 1};
    SDL_RenderTexture(ren, titles[g], NULL, &at);
    if (y > 0) {
      static const SDL_FColor in = {0.06f, 0.04f, 0.02f, 0}, out = {0.06f, 0.04f, 0.02f, 0.75f};
      SDL_FRect over = {side.x, 0, half, y + 1}, under = {side.x, y + th - 1, half, h - y - th + 1};
      SDL_RenderTexture(ren, titles[g], &first, &over);
      SDL_RenderTexture(ren, titles[g], &last, &under);
      shade(over, out, in, true);
      shade(under, in, out, true);
    }
    SDL_SetRenderClipRect(ren, NULL);
    SDL_SetRenderDrawColor(ren, 24, 15, 6, 110);
    SDL_RenderFillRect(ren, &side);
  }
  // where they meet
  float soft = w * 0.09f;
  static const SDL_FColor clear = {0.06f, 0.04f, 0.02f, 0}, dark = {0.06f, 0.04f, 0.02f, 0.9f};
  shade((SDL_FRect){half - soft, 0, soft, (float)h}, clear, dark, false);
  shade((SDL_FRect){half, 0, soft, (float)h}, dark, clear, false);
}

void gui_begin(float s) {
  SDL_Renderer *r = ren;
  gui_init(NULL);
  scale = s > 0.25f ? s : 0.25f;
  strings_used = 0;
  gui_look_begin();
  int w = 0, h = 0;
  SDL_GetCurrentRenderOutputSize(r, &w, &h);
  Clay_SetLayoutDimensions((Clay_Dimensions){(float)w, (float)h});
  Clay_SetPointerState((Clay_Vector2){ptr.x, ptr.y}, ptr.down);
  static uint64_t last;
  uint64_t now = SDL_GetTicks();
  gui_update_scroll(last && now > last ? (now - last) / 1000.0f : 0.016f);
  last = now;
  if (hub) paint_picture(w, h);
  Clay_BeginLayout();
}

static SDL_FRect frect(Clay_BoundingBox b) { return (SDL_FRect){b.x, b.y, b.width, b.height}; }

// Round corners: a disc, or a ring for a border, drawn once for each radius and cut in four.
#define ROUNDS 32
static struct { int r, ring; SDL_Texture *tex; uint64_t used; } rounds[ROUNDS];
static SDL_Texture *round_texture(int r, int ring) {
  static uint64_t clock;
  int at = 0;
  for (int i = 0; i < ROUNDS; i++) {
    if (rounds[i].tex && rounds[i].r == r && rounds[i].ring == ring) { rounds[i].used = ++clock; return rounds[i].tex; }
    if (rounds[i].used < rounds[at].used) at = i;
  }
  SDL_Surface *s = SDL_CreateSurface(2 * r, 2 * r, SDL_PIXELFORMAT_RGBA32);
  if (!s) return NULL;
  for (int y = 0; y < 2 * r; y++) for (int x = 0; x < 2 * r; x++) {
    float d = hypotf(x + 0.5f - r, y + 0.5f - r), a = fminf(fmaxf(r - d + 0.5f, 0), 1);
    if (ring) a = fminf(a, fminf(fmaxf(d - (r - ring) + 0.5f, 0), 1));
    uint8_t *p = (uint8_t *)s->pixels + (size_t)y * s->pitch + x * 4;
    p[0] = p[1] = p[2] = 255;
    p[3] = (uint8_t)lroundf(a * 255);
  }
  SDL_DestroyTexture(rounds[at].tex);
  rounds[at].tex = SDL_CreateTextureFromSurface(ren, s);
  SDL_DestroySurface(s);
  if (rounds[at].tex) SDL_SetTextureScaleMode(rounds[at].tex, SDL_SCALEMODE_NEAREST);
  rounds[at].r = r;
  rounds[at].ring = ring;
  rounds[at].used = ++clock;
  return rounds[at].tex;
}
static void fill(Clay_BoundingBox b, Clay_Color c);
static void fill_round(Clay_BoundingBox b, Clay_Color c, float radius, int ring) {
  float x0 = roundf(b.x), y0 = roundf(b.y), x1 = roundf(b.x + b.width), y1 = roundf(b.y + b.height);
  int r = (int)fminf(roundf(radius), floorf(fminf(x1 - x0, y1 - y0) / 2));
  if (x1 - x0 > y1 - y0 + 1 || y1 - y0 > x1 - x0 + 1 || r * 2 < (int)(x1 - x0) - 1) { gui_look_steps(b, c, radius, ring); return; }        // only what is a disc stays round
  SDL_Texture *t = r > 0 && c.a > 0 ? round_texture(r, ring) : NULL;
  if (!t) { if (!ring) fill(b, c); return; }
  float f = (float)r;
  SDL_SetTextureColorMod(t, (Uint8)c.r, (Uint8)c.g, (Uint8)c.b);
  SDL_SetTextureAlphaMod(t, (Uint8)c.a);
  for (int i = 0; i < 4; i++) {
    SDL_FRect src = {i & 1 ? f : 0, i & 2 ? f : 0, f, f}, dst = {i & 1 ? x1 - f : x0, i & 2 ? y1 - f : y0, f, f};
    SDL_RenderTexture(ren, t, &src, &dst);
  }
  if (ring) {
    fill((Clay_BoundingBox){x0 + f, y0, x1 - x0 - 2 * f, (float)ring}, c);
    fill((Clay_BoundingBox){x0 + f, y1 - ring, x1 - x0 - 2 * f, (float)ring}, c);
    fill((Clay_BoundingBox){x0, y0 + f, (float)ring, y1 - y0 - 2 * f}, c);
    fill((Clay_BoundingBox){x1 - ring, y0 + f, (float)ring, y1 - y0 - 2 * f}, c);
    return;
  }
  fill((Clay_BoundingBox){x0 + f, y0, x1 - x0 - 2 * f, f}, c);
  fill((Clay_BoundingBox){x0, y0 + f, x1 - x0, y1 - y0 - 2 * f}, c);
  fill((Clay_BoundingBox){x0 + f, y1 - f, x1 - x0 - 2 * f, f}, c);
}

static void fill(Clay_BoundingBox b, Clay_Color c) {
  if (c.a <= 0) return;
  SDL_SetRenderDrawColor(ren, (Uint8)c.r, (Uint8)c.g, (Uint8)c.b, (Uint8)c.a);
  SDL_FRect f = frect(b);
  SDL_RenderFillRect(ren, &f);
}

void gui_end(void) {
  Clay_RenderCommandArray cmds = Clay_EndLayout();
  SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
  for (int32_t i = 0; i < cmds.length; i++) {
    Clay_RenderCommand *c = Clay_RenderCommandArray_Get(&cmds, i);
    Clay_BoundingBox b = c->boundingBox;
    switch (c->commandType) {
    case CLAY_RENDER_COMMAND_TYPE_RECTANGLE: {
      if (c->userData) { gui_look_draw(b, c->renderData.rectangle.backgroundColor, c->userData); break; }
      float r = c->renderData.rectangle.cornerRadius.topLeft;
      if (r > 0) fill_round(b, c->renderData.rectangle.backgroundColor, r, 0); else fill(b, c->renderData.rectangle.backgroundColor);
      break;
    }
    case CLAY_RENDER_COMMAND_TYPE_BORDER: {
      Clay_BorderRenderData *d = &c->renderData.border;
      if (d->cornerRadius.topLeft > 0) { if (d->width.top) fill_round(b, d->color, d->cornerRadius.topLeft, d->width.top); break; }
      fill((Clay_BoundingBox){b.x, b.y, b.width, d->width.top}, d->color);
      fill((Clay_BoundingBox){b.x, b.y + b.height - d->width.bottom, b.width, d->width.bottom}, d->color);
      fill((Clay_BoundingBox){b.x, b.y, d->width.left, b.height}, d->color);
      fill((Clay_BoundingBox){b.x + b.width - d->width.right, b.y, d->width.right, b.height}, d->color);
      break;
    }
    case CLAY_RENDER_COMMAND_TYPE_TEXT: draw_text(c); break;
    case CLAY_RENDER_COMMAND_TYPE_IMAGE: {
      if (c->userData) gui_look_draw(b, c->renderData.image.backgroundColor, c->userData); else fill(b, c->renderData.image.backgroundColor);
      SDL_FRect f = frect(b);
      if (c->renderData.image.imageData) SDL_RenderTexture(ren, c->renderData.image.imageData, NULL, &f);
      break;
    }
    case CLAY_RENDER_COMMAND_TYPE_SCISSOR_START: {
      SDL_Rect r = {(int)b.x, (int)b.y, (int)ceilf(b.width), (int)ceilf(b.height)};
      SDL_SetRenderClipRect(ren, &r);
      break;
    }
    case CLAY_RENDER_COMMAND_TYPE_SCISSOR_END: SDL_SetRenderClipRect(ren, NULL); break;
    default: break;
    }
  }
  memcpy(tappable[1], tappable[0], sizeof tappable[0]);
  n_tappable[1] = n_tappable[0];
  n_tappable[0] = 0;
  ptr.pressed = ptr.released = ptr.moved = false;
  if (!ptr.down) ptr.n_press = 0;
}

// ---- images ----

#define IMAGES 128
bool menu_english = true;
static struct { SDL_Texture *tex; uint32_t stamp; int w, h, bytes; SDL_Renderer *ren; } images[IMAGES];

static SDL_Texture *image(int key, const uint8_t *pixels, int bytes, int w, int h, uint32_t stamp) {
  if (key < 0 || key >= IMAGES || !ren) return NULL;
  if (images[key].tex && (images[key].w != w || images[key].h != h || images[key].ren != ren || images[key].bytes != bytes)) { SDL_DestroyTexture(images[key].tex); images[key].tex = NULL; }
  if (!images[key].tex) {
    images[key].tex = SDL_CreateTexture(ren, bytes == 4 ? SDL_PIXELFORMAT_RGBA32 : SDL_PIXELFORMAT_RGB24, SDL_TEXTUREACCESS_STATIC, w, h);
    if (!images[key].tex) return NULL;
    SDL_SetTextureScaleMode(images[key].tex, SDL_SCALEMODE_NEAREST);
    if (bytes == 4) SDL_SetTextureBlendMode(images[key].tex, SDL_BLENDMODE_BLEND);
    images[key].w = w;
    images[key].h = h;
    images[key].ren = ren;
    images[key].bytes = bytes;
    images[key].stamp = stamp + 1;
  }
  if (images[key].stamp != stamp) { SDL_UpdateTexture(images[key].tex, NULL, pixels, w * bytes); images[key].stamp = stamp; }
  return images[key].tex;
}
SDL_Texture *gui_image(int key, const uint8_t *rgb, int w, int h, uint32_t stamp) { return image(key, rgb, 3, w, h, stamp); }
SDL_Texture *gui_picture(int key, const uint8_t *rgba, int w, int h, uint32_t stamp) { return image(key, rgba, 4, w, h, stamp); }
