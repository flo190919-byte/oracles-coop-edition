// The start hub, the setup of the randomizer and of a lobby, and the pages where a code, a name or a seed is typed: a
// framed board before the games' title screens, what can be chosen on the left, and on the right what it means and who is there.
#include "gui/widgets.h"
#include "gui/look.h"
#include <math.h>
#include <string.h>

const char gui_keys[KEYS + 1] = "1234567890ABCDEFGHIJKLMNOPQRSTUVWXYZ-.:<";

static const UiColor player_color[3] = {{0x3f, 0xc4, 0x6a}, {0xe8, 0x4a, 0x48}, {0x5b, 0x7d, 0xf5}};       // as their tunics
static const UiColor AGES = {0x8f, 0xcc, 0xff}, SEASONS = {0xff, 0xa9, 0x5e}, WHITE = {255, 244, 214}, STONE = {0x55, 0x4c, 0x3c}, LEAF = {0x2f, 0x7a, 0x3e}, RED = {0xa8, 0x38, 0x28};
static GuiTheme theme;
static const GuiTheme *const t = &theme;

static void text(const char *s, float points, int font, UiColor c) {
  CLAY_TEXT(gui_str("%s", s), CLAY_TEXT_CONFIG({.textColor = gui_rgb(c), .fontId = (uint16_t)font, .fontSize = gui_px(points), .wrapMode = CLAY_TEXT_WRAP_NONE}));
}
static void words(const char *s, float points, UiColor c) {
  CLAY_TEXT(gui_str("%s", s), CLAY_TEXT_CONFIG({.textColor = gui_rgb(c), .fontId = FONT_TEXT, .fontSize = gui_px(points), .lineHeight = gui_px(points * 1.4f), .wrapMode = CLAY_TEXT_WRAP_WORDS}));
}
static Clay_CornerRadius corner(float points) { return CLAY_CORNER_RADIUS(gui_px(points)); }
static Clay_BorderElementConfig edge(UiColor c, uint8_t alpha, float points) { return (Clay_BorderElementConfig){.color = gui_rgba(c, alpha), .width = CLAY_BORDER_OUTSIDE(gui_px(points))}; }

// The golden pointer beside what is chosen.
static void cursor(float points, bool on_gold) {
  CLAY({.layout = {.sizing = {CLAY_SIZING_FIXED(gui_px(points)), CLAY_SIZING_FIXED(gui_px(points))}}, .backgroundColor = gui_rgb(GOLD), .userData = gui_look(LOOK_CURSOR, GOLD, !on_gold)}) {}
}

static void dot(UiColor c, float points, bool full) {
  CLAY({.layout = {.sizing = {CLAY_SIZING_FIXED(gui_px(points)), CLAY_SIZING_FIXED(gui_px(points))}},
        .backgroundColor = full ? gui_rgb(c) : gui_clear(), .cornerRadius = corner(points / 2), .border = edge(c, 255, full ? 0.1f : 1.5f)}) {}
}

static void chip(const char *s, UiColor c, bool full) {
  CLAY({.layout = {.sizing = {.height = CLAY_SIZING_FIXED(gui_px(26))}, .padding = {gui_px(9), gui_px(10), 0, 0}, .childGap = gui_px(6), .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}},
        .backgroundColor = gui_rgb(OAK), .userData = gui_look(LOOK_WOOD, GOLD_DARK, false)}) {
    dot(c, 8, full);
    text(s, 12.5f, FONT_TEXT, t->paper);
  }
}

// DE | EN, always at the top right.
static int language_switch(const MultiplayerMenu *m) {
  int tapped = GUI_NONE;
  CLAY({.id = CLAY_ID("Language"), .layout = {.sizing = {.height = CLAY_SIZING_FIXED(gui_px(28))}, .padding = CLAY_PADDING_ALL(gui_px(2)), .childGap = gui_px(2), .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}},
        .backgroundColor = gui_rgb(OAK), .userData = gui_look(LOOK_WOOD, GOLD, m->on_language)}) {
    for (int i = 0; i < 2; i++) {
      Clay_ElementId id = CLAY_IDI("Tongue", i);
      bool on = menu_english == (i == 1);
      if (gui_tapped(id)) tapped = GUI_LANGUAGE + i;
      CLAY({.id = id, .layout = {.sizing = {CLAY_SIZING_FIXED(gui_px(34)), CLAY_SIZING_GROW(0)}, .childAlignment = {.x = CLAY_ALIGN_X_CENTER, .y = CLAY_ALIGN_Y_CENTER}},
            .backgroundColor = on ? gui_rgb(t->hi) : gui_rgba(WHITE, Clay_PointerOver(id) && gui_mouse_hovering() ? 40 : 0), .cornerRadius = corner(2)})
        text(i ? "EN" : "DE", 13, FONT_BOLD, on ? t->on_hi : t->soft);
    }
  }
  return tapped;
}

// room: its width. When it is short, first the lights alone say whether the games are there, then the controller's name goes.
static int head(const MultiplayerMenu *m, float room) {
  const char *pad = m->pad[0] ? m->pad : "Controller", *ready[2] = {m->rom[0] ? TR("Bereit", "Ready") : TR("Fehlt", "Missing"), m->rom[1] ? TR("Bereit", "Ready") : TR("Fehlt", "Missing")};
  float needs = (m->home ? gui_width("Oracle of Ages + Seasons", FONT_TITLE, 23) + gui_width(m->version ? m->version : "", FONT_TEXT, 12) : gui_width(m->title, FONT_TITLE, 22) + gui_width("< Zurück", FONT_BOLD, 13)) + gui_px(44 + 72 + 60 + 4 * 25 + 20)
              + gui_width("AgesSeasons: : ", FONT_TEXT, 12.5f) + gui_width(ready[0], FONT_TEXT, 12.5f) + gui_width(ready[1], FONT_TEXT, 12.5f) + gui_width(m->name, FONT_TEXT, 12.5f) + gui_width(pad, FONT_TEXT, 12.5f);
  bool narrow = needs > room, tight = false;
  if (narrow) {
    needs -= (float)(gui_width(": : ", FONT_TEXT, 12.5f) + gui_width(ready[0], FONT_TEXT, 12.5f) + gui_width(ready[1], FONT_TEXT, 12.5f));
    if (needs > room) tight = true;
  }
  int tapped = GUI_NONE;
  CLAY({.layout = {.sizing = {CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(gui_px(44))}, .childGap = gui_px(6), .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}}}) {
    if (m->home) {
      text("Oracle of", 23, FONT_TITLE, t->paper);
      text("Ages", 23, FONT_TITLE, AGES);
      text("+", 23, FONT_TITLE, t->muted);
      text("Seasons", 23, FONT_TITLE, SEASONS);
      if (m->version) CLAY({.layout = {.padding = {gui_px(6), 0, gui_px(6), 0}}}) text(m->version, 12, FONT_TEXT, t->muted);
    } else {
      Clay_ElementId back = CLAY_ID("Back");
      if (gui_tapped(back)) tapped = GUI_BACK;
      CLAY({.id = back, .layout = {.sizing = {.height = CLAY_SIZING_FIXED(gui_px(32))}, .padding = {gui_px(12), gui_px(14), 0, 0}, .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}},
            .backgroundColor = gui_rgb(STONE), .userData = gui_look(LOOK_PLAQUE, GOLD, Clay_PointerOver(back) && gui_mouse_hovering())}) text(TR("< Zurück", "< Back"), 13, FONT_BOLD, t->paper);
      CLAY({.layout = {.sizing = {CLAY_SIZING_FIXED(gui_px(4)), CLAY_SIZING_FIXED(1)}}}) {}
      text(m->title, 22, FONT_TITLE, t->hi);
    }
    spacer();
    for (int i = 0; i < 2; i++) chip(narrow ? i ? "Seasons" : "Ages" : gui_str("%s: %s", i ? "Seasons" : "Ages", m->rom[i] ? TR("Bereit", "Ready") : TR("Fehlt", "Missing")).chars, m->rom[i] ? t->accent : t->error, m->rom[i]);
    chip(m->name, t->hi, true);
    if (!tight) chip(pad, m->pad[0] ? t->accent : t->muted, m->pad[0] != 0);
    int tongue = language_switch(m);
    if (tongue != GUI_NONE) tapped = tongue;
  }
  CLAY({.layout = {.sizing = {CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(gui_px(2))}}, .backgroundColor = gui_rgb(GOLD_DARK)}) {}
  return tapped;
}

static void toggle(bool on, bool enabled) {
  uint8_t a = enabled ? 255 : 90;
  CLAY({.layout = {.sizing = {CLAY_SIZING_FIXED(gui_px(34)), CLAY_SIZING_FIXED(gui_px(18))}, .padding = CLAY_PADDING_ALL(gui_px(2)),
                   .childAlignment = {.x = on ? CLAY_ALIGN_X_RIGHT : CLAY_ALIGN_X_LEFT, .y = CLAY_ALIGN_Y_CENTER}},
        .backgroundColor = on ? gui_rgba(LEAF, a) : gui_rgba(BARK, a), .userData = gui_look(LOOK_WOOD, on ? GOLD : GOLD_DARK, false)}) {
    CLAY({.layout = {.sizing = {CLAY_SIZING_FIXED(gui_px(14)), CLAY_SIZING_FIXED(gui_px(14))}}, .backgroundColor = gui_rgba(on ? GOLD : (UiColor){0xb0, 0xa2, 0x86}, a), .userData = gui_look(LOOK_PLAQUE, on ? GOLD_LIGHT : t->muted, false)}) {}
  }
}

#define CHOICE_SIZE 12.5f
// What a row of choices takes beside their words.
static float choices_frame(const MultiplayerRow *r) {
  bool presets = r->kind == ROW_PRESETS;
  return (float)(r->choices * 2 * gui_px(presets ? 13 : 7) + (r->choices - 1) * gui_px(presets ? 8 : 2) + 2 * gui_px(presets ? 0 : 2));
}
static int choices(const MultiplayerRow *r, int i, bool selected, float size) {
  int tapped = GUI_NONE;
  bool presets = r->kind == ROW_PRESETS;
  CLAY({.layout = {.childGap = gui_px(presets ? 8 : 2), .padding = CLAY_PADDING_ALL(gui_px(presets ? 0 : 2)), .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}},
        .backgroundColor = presets ? gui_clear() : gui_rgba(BARK, 130), .cornerRadius = corner(3)}) {
    for (int k = 0; k < r->choices; k++) {
      Clay_ElementId id = CLAY_IDI("Choice", i * MULTI_CHOICES + k);
      bool on = k == r->at, over = r->enabled && gui_mouse_hovering() && Clay_PointerOver(id), mark = presets && selected && k == r->marked;
      if (r->enabled && gui_tapped(id)) tapped = GUI_CHOICE + i * MULTI_CHOICES + k;
      CLAY({.id = id, .layout = {.sizing = {.height = CLAY_SIZING_FIXED(gui_px(presets ? 28 : 22))}, .padding = {gui_px(presets ? 13 : 7), gui_px(presets ? 13 : 7), 0, 0}, .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}},
            .backgroundColor = on ? gui_rgba(t->hi, r->enabled ? 255 : 90) : presets ? gui_rgb(STONE) : over ? gui_rgba(WHITE, 34) : gui_clear(), .cornerRadius = corner(3),
            .userData = presets || (on && r->enabled) ? gui_look(LOOK_PLAQUE, on ? GOLD_LIGHT : GOLD_DARK, mark || (presets && over)) : NULL}) {
        text(r->choice[k], size, on ? FONT_BOLD : FONT_TEXT, on ? t->on_hi : r->enabled ? t->paper : t->muted);
      }
    }
  }
  return tapped;
}

// The three parts of the setup. Those that count for nothing in this mode are grey and say so.
static int tabs(const MultiplayerRow *r, int i, bool selected) {
  int tapped = GUI_NONE;
  CLAY({.id = CLAY_IDI("Multi", i), .layout = {.sizing = {CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(gui_px(38))}, .padding = {0, 0, 0, gui_px(5)}, .childGap = gui_px(6)}}) {
    for (int k = 0; k < r->choices; k++) {
      Clay_ElementId id = CLAY_IDI("Choice", i * MULTI_CHOICES + k);
      bool on = k == r->at, dim = r->dim >> k & 1;
      if (gui_tapped(id)) tapped = GUI_CHOICE + i * MULTI_CHOICES + k;
      CLAY({.id = id, .layout = {.sizing = {CLAY_SIZING_PERCENT(1.0f / (float)r->choices), CLAY_SIZING_GROW(0)}, .childGap = gui_px(7), .childAlignment = {.x = CLAY_ALIGN_X_CENTER, .y = CLAY_ALIGN_Y_CENTER}},
            .backgroundColor = on ? dim ? gui_rgb((UiColor){0x86, 0x76, 0x54}) : gui_rgb(t->hi) : gui_rgb(STONE), .userData = gui_look(on ? LOOK_MARK : LOOK_PLAQUE, on ? GOLD_LIGHT : GOLD_DARK, (on && selected) || (Clay_PointerOver(id) && gui_mouse_hovering()))}) {
        if (on && selected) cursor(14, true);
        Clay_ElementData last = Clay_GetElementData(id);
        float room = last.found ? last.boundingBox.width - gui_px(on && selected ? 40 : 18) : 0, needs = gui_width(r->choice[k], FONT_TITLE, 15);
        text(r->choice[k], room > 0 && needs > room ? 15 * fmaxf(room / needs, 0.7f) : 15, FONT_TITLE, on ? dim ? t->paper : t->on_hi : dim ? t->muted : t->paper);
      }
    }
  }
  return tapped;
}

// A row, or two beside each other. Returns what was tapped.
static int one_row(MultiplayerMenu *m, int i, float height, bool marked) {
  MultiplayerRow *r = &m->row[i];
  Clay_ElementId id = CLAY_IDI("Multi", i);
  int tapped = GUI_NONE;
  if (r->kind == ROW_TABS) { if ((tapped = tabs(r, i, marked && m->sel == i)) != GUI_NONE) m->sel = i; return tapped; }
  bool own_choices = r->kind == ROW_CHOICE || r->kind == ROW_PRESETS;
  if (r->enabled && gui_hovered(id)) { m->sel = i; m->on_language = false; m->key = m->entering ? -1 : m->key; marked = true; }
  bool selected = marked && m->sel == i;
  if (own_choices) { if (r->enabled && gui_tapped(id)) m->sel = i; }        // beside the choices: only marks it
  else if (r->enabled && gui_tapped(id)) { m->sel = i; tapped = i; }
  UiColor fg = r->enabled ? t->paper : t->muted;
  bool solid = r->danger || r->strong, framed = solid || selected || m->home || r->side || m->entering || r->kind == ROW_CODE || r->kind == ROW_BUTTON;
  Clay_Color back = r->danger ? gui_rgb(RED) : r->strong ? gui_rgba(LEAF, r->enabled ? 255 : 90) : selected ? gui_rgb((UiColor){0x6b, 0x47, 0x22}) : framed ? gui_rgb(OAK) : gui_clear();
  // a name and a value that do not fit beside each other are set smaller (the width is that of the last frame)
  int name_face = r->strong ? FONT_TITLE : m->home || r->sub[0] ? FONT_BOLD : FONT_TEXT, value_face = r->done || (r->kind == ROW_CODE && r->enabled) ? FONT_BOLD : FONT_TEXT;
  float size = r->strong ? 17 : m->home || r->sub[0] ? 15 : 14, small = own_choices ? CHOICE_SIZE : r->kind == ROW_TOGGLE ? 12 : 13;
  Clay_ElementData last = Clay_GetElementData(CLAY_IDI("Cell", i));
  if (last.found) {
    float fixed = gui_px(selected ? 6 : 12) + gui_px(9) + (selected ? fminf(gui_px(16), gui_px(height - 12)) + gui_px(5) : 0) + gui_px(2) + (r->sub[0] ? 0 : gui_px(selected ? 5 : 8)), needs = gui_width(r->label, name_face, size);
    if (own_choices || r->value[0] || r->kind == ROW_TOGGLE) fixed += gui_px(8 + 6);
    if (own_choices) { fixed += choices_frame(r); for (int k = 0; k < r->choices; k++) needs += gui_width(r->choice[k], k == r->at ? FONT_BOLD : FONT_TEXT, small); }
    else if (r->value[0]) needs += gui_width(r->value, value_face, small);
    if (r->kind == ROW_TOGGLE) fixed += gui_px(34 + 8);
    if (r->kind == ROW_CODE && r->enabled) fixed += gui_px(16 + 8) + gui_width(TR("Kopieren", "Copy"), FONT_BOLD, 12);
    float room = last.boundingBox.width - fixed;
    if (needs > room && room > 0) { float part = fmaxf(room / needs * 0.98f, 0.58f); size *= part; small *= part; }
  }
  CLAY({.id = id, .layout = {.sizing = {CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(gui_px(height))}, .padding = {gui_px(selected ? 6 : 12), gui_px(9), 0, 0}, .childGap = gui_px(selected ? 5 : 8), .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}},
        .backgroundColor = back, .userData = framed ? gui_look(solid ? LOOK_PLAQUE : LOOK_WOOD, solid ? GOLD : GOLD_DARK, selected) : NULL}) {
    if (selected) cursor(fminf(16, height - 12), false);
    if (r->strong && !r->value[0]) spacer();
    if (r->sub[0]) CLAY({.layout = {.sizing = {CLAY_SIZING_GROW(0)}, .layoutDirection = CLAY_TOP_TO_BOTTOM, .childGap = gui_px(3)}}) {
      CLAY({.layout = {.sizing = {CLAY_SIZING_GROW(0)}, .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}}}) {
        text(r->label, size, name_face, fg);
        spacer();
        text(r->value, small, value_face, r->done ? t->accent : t->hi);
      }
      text(r->sub, 12.5f, FONT_TEXT, t->soft);
    }
    else text(r->label, size, name_face, fg);
    if (!r->sub[0]) spacer();
    if (own_choices) { int c = choices(r, i, selected, small); if (c != GUI_NONE) { m->sel = i; tapped = c; } }
    else if (r->kind == ROW_TOGGLE) { if (r->value[0]) text(r->value, small, FONT_TEXT, t->muted); toggle(r->on, r->enabled); }
    else if (r->kind == ROW_CODE) {
      text(r->value, small, value_face, r->enabled ? t->hi : t->muted);
      if (r->enabled) CLAY({.layout = {.padding = {gui_px(8), gui_px(8), gui_px(2), gui_px(2)}}, .backgroundColor = gui_rgb(LEAF), .userData = gui_look(LOOK_PLAQUE, GOLD_DARK, false)}) text(TR("Kopieren", "Copy"), 12, FONT_BOLD, t->paper);
    } else if (r->value[0] && !r->sub[0]) text(r->value, small, value_face, r->strong ? t->paper : r->done ? t->accent : t->muted);
  }
  return tapped;
}

static int rows(MultiplayerMenu *m, bool side, float height) {
  int tapped = GUI_NONE;
  bool marked = !(m->entering && m->key >= 0) && !m->on_language;
  for (int i = 0; i < m->rows;) {
    int n = 1;
    while (i + n < m->rows && m->row[i + n].line == m->row[i].line) n++;
    if (m->row[i].side == side) {
      if (m->row[i].section) CLAY({.layout = {.sizing = {CLAY_SIZING_GROW(0)}, .padding = {gui_px(12), 0, gui_px(i ? 9 : 2), gui_px(3)}}})
        CLAY_TEXT(gui_str("%s", m->row[i].section), CLAY_TEXT_CONFIG({.textColor = gui_rgb(t->hi), .fontId = FONT_BOLD, .fontSize = gui_px(12), .letterSpacing = gui_px(0.6f), .wrapMode = CLAY_TEXT_WRAP_NONE}));
      CLAY({.layout = {.sizing = {CLAY_SIZING_GROW(0)}, .childGap = gui_px(8)}}) {
        for (int k = 0; k < n; k++) {
          // halves of the same width, whatever is in them
          CLAY({.id = CLAY_IDI("Cell", i + k), .layout = {.sizing = {n > 1 ? CLAY_SIZING_PERCENT(m->row[i].sub[0] ? k ? 0.17f : 0.815f : n < 4 ? 1.0f / n : k ? 0.21f : 0.37f) : CLAY_SIZING_GROW(0)}}}) { int c = one_row(m, i + k, m->row[i].sub[0] ? 54 : height, marked); if (c != GUI_NONE) tapped = c; }
        }
      }
    }
    i += n;
  }
  return tapped;
}

static Clay_ElementDeclaration card(void) {
  return (Clay_ElementDeclaration){.layout = {.sizing = {CLAY_SIZING_GROW(0)}, .padding = CLAY_PADDING_ALL(gui_px(14)), .childGap = gui_px(8), .layoutDirection = CLAY_TOP_TO_BOTTOM},
                                   .backgroundColor = gui_rgb(OAK), .userData = gui_look(LOOK_WOOD, GOLD_DARK, false)};
}

static void info(const MultiplayerMenu *m) {
  if (!m->note[0] && !m->places[0]) return;
  // a long text is set smaller and takes the place of the two facts, the lobby below needs its own
  size_t long_ = m->dashboard ? strlen(m->note) : 0;
  CLAY(card()) {
    if (m->note_title) CLAY_TEXT(gui_str("%s", m->note_title), CLAY_TEXT_CONFIG({.textColor = gui_rgb(t->hi), .fontId = FONT_TITLE, .fontSize = gui_px(17)}));
    if (m->note[0]) words(m->note, long_ > 170 ? 12 : 13, t->soft);
    const char *const facts[2][2] = {{m->fact ? m->fact : TR("Gemischte Fundorte", "Mixed places"), m->places}, {TR("Geschätzte Dauer", "Estimated time"), m->length}};
    for (int i = 0; i < 2 && long_ <= 260; i++) if (facts[i][1][0]) CLAY({.layout = {.sizing = {CLAY_SIZING_GROW(0)}, .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}}}) {
      text(facts[i][0], 13, FONT_TEXT, t->muted);
      spacer();
      text(facts[i][1], 14, FONT_BOLD, t->paper);
    }
  }
}

// The character that is looked at, on a stage of his own.
static void stage(const MultiplayerMenu *m) {
  if (!m->hero) return;
  CLAY(card()) {
    CLAY({.layout = {.sizing = {CLAY_SIZING_GROW(0)}, .childGap = gui_px(14), .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}}}) {
      CLAY({.layout = {.sizing = {CLAY_SIZING_FIXED(gui_px(112)), CLAY_SIZING_FIXED(gui_px(112))}, .childAlignment = {.x = CLAY_ALIGN_X_CENTER, .y = CLAY_ALIGN_Y_CENTER}},
            .backgroundColor = m->hero_locked ? gui_rgb((UiColor){0x9a, 0x8c, 0x70}) : gui_rgb(PAPER), .userData = gui_look(LOOK_PAPER, m->hero_locked ? t->line_strong : GOLD, false)})
        CLAY({.layout = {.sizing = {CLAY_SIZING_FIXED(gui_px(96)), CLAY_SIZING_FIXED(gui_px(96))}}, .image = {.imageData = m->hero}}) {}
      CLAY({.layout = {.sizing = {CLAY_SIZING_GROW(0)}, .layoutDirection = CLAY_TOP_TO_BOTTOM, .childGap = gui_px(6)}}) {
        text(m->hero_name, 19, FONT_TITLE, m->hero_locked ? t->muted : t->paper);
        words(m->hero_says, 13, m->hero_locked ? t->hi : t->soft);
      }
    }
  }
}

static void lobby(const MultiplayerMenu *m) {
  if (!m->lobby) return;
  const UiColor colors[] = {t->muted, t->hi, t->accent, t->error};
  CLAY(card()) {
    CLAY({.layout = {.sizing = {CLAY_SIZING_GROW(0)}, .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}}}) {
      text("Lobby", 17, FONT_TITLE, t->hi);
      spacer();
      if (m->badge_text) CLAY({.layout = {.padding = {gui_px(8), gui_px(9), gui_px(3), gui_px(3)}, .childGap = gui_px(6), .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}}, .backgroundColor = gui_rgba(colors[m->badge], 40), .cornerRadius = corner(10)}) {
        dot(colors[m->badge], 7, m->badge != BADGE_OFF);
        text(m->badge_text, 12, FONT_TEXT, colors[m->badge]);
      }
    }
    if (m->status[0]) words(m->status, 13, t->soft);
    for (int p = 0; p < 3; p++) {
      const HubPlayer *q = &m->player[p];
      if (!q->shown) continue;
      UiColor c = player_color[p];
      CLAY({.layout = {.sizing = {CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(gui_px(m->dashboard ? 34 : 40))}, .padding = {gui_px(8), gui_px(10), 0, 0}, .childGap = gui_px(10), .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}},
            .backgroundColor = gui_rgba(c, q->there ? 60 : 22), .cornerRadius = corner(6)}) {
        CLAY({.layout = {.sizing = {CLAY_SIZING_FIXED(gui_px(26)), CLAY_SIZING_FIXED(gui_px(26))}, .childAlignment = {.x = CLAY_ALIGN_X_CENTER, .y = CLAY_ALIGN_Y_CENTER}},
              .backgroundColor = gui_rgba(c, q->there ? 255 : 0), .cornerRadius = corner(13), .border = edge(c, 255, 1.5f)}) text(gui_str("%d", p + 1).chars, 14, FONT_BOLD, q->there ? WHITE : c);
        if (q->face) CLAY({.layout = {.sizing = {CLAY_SIZING_FIXED(gui_px(36)), CLAY_SIZING_FIXED(gui_px(36))}}, .image = {.imageData = q->face}}) {}
        CLAY({.layout = {.layoutDirection = CLAY_TOP_TO_BOTTOM}}) {
          text(q->name, 14, q->there ? FONT_BOLD : FONT_TEXT, q->there ? t->paper : t->muted);
          if (q->doing[0]) text(q->doing, 11, FONT_TEXT, t->muted);
        }
        spacer();
        if (q->there) {
          text(q->ready ? TR("Bereit", "Ready") : TR("Nicht bereit", "Not ready"), 12, FONT_TEXT, q->ready ? t->accent : t->hi);
          dot(q->ready ? t->accent : t->hi, 11, q->ready);
        }
      }
    }
  }
}

static int keyboard(const MultiplayerMenu *m) {
  int tapped = GUI_NONE;
  CLAY({.layout = {.sizing = {CLAY_SIZING_GROW(0)}, .layoutDirection = CLAY_TOP_TO_BOTTOM, .childGap = gui_px(5)}}) {
    for (int y = 0; y < KEYS / KEY_COLUMNS; y++) CLAY({.layout = {.sizing = {CLAY_SIZING_GROW(0)}, .childGap = gui_px(5)}}) {
      for (int x = 0; x < KEY_COLUMNS; x++) {
        int i = y * KEY_COLUMNS + x;
        Clay_ElementId id = CLAY_IDI("Key", i);
        bool on = i == m->key, over = gui_mouse_hovering() && Clay_PointerOver(id);
        if (gui_tapped(id)) tapped = GUI_KEY + i;
        CLAY({.layout = {.sizing = {CLAY_SIZING_PERCENT(1.0f / KEY_COLUMNS)}}})
          CLAY({.id = id, .layout = {.sizing = {CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(gui_px(36))}, .childAlignment = {.x = CLAY_ALIGN_X_CENTER, .y = CLAY_ALIGN_Y_CENTER}},
                .backgroundColor = on ? gui_rgb(t->hi) : gui_rgb(STONE), .userData = gui_look(LOOK_PLAQUE, on ? GOLD_LIGHT : GOLD_DARK, on || over)})
            text(i == KEYS - 1 ? TR("Entf", "Del") : gui_str("%c", gui_keys[i]).chars, i == KEYS - 1 ? 13 : 16, FONT_TEXT, on ? t->on_hi : t->paper);
      }
    }
  }
  return tapped;
}

int gui_multiplayer(MultiplayerMenu *m, const GuiFrame *f) {
  gui_theme_hub(&theme);
  gui_set_hub(true);
  float room = m->entering ? 640 : m->dashboard ? 925 : 810, s = fminf(f->safe.w / room, f->safe.h / 640);
  gui_begin(s);
  int tapped = GUI_NONE;
  float w = fminf(f->safe.w - 2 * gui_px(18), gui_px(m->entering ? 600 : m->dashboard ? 1000 : 880)), h = fminf(f->safe.h - 2 * gui_px(16), gui_px(m->entering ? 470 : m->dashboard ? 740 : m->lobby ? 604 : 556));
  // the lines of the setup take the height there is, whatever part of it is open
  float line = m->dashboard ? fminf(44, fmaxf(24, (h / gui_px(1000) * 1000 - 208) / 10 - 5)) : 44;
  if (!m->dashboard && m->rows && !m->row[0].section) line = fminf(44, fmaxf(30, (h / gui_px(1000) * 1000 - 130) / (float)(m->row[m->rows - 1].line + 1) - 7));
  CLAY({.id = CLAY_ID("Page"), .layout = {.sizing = {CLAY_SIZING_FIXED(f->w), CLAY_SIZING_FIXED(f->h)}, .childAlignment = {.x = CLAY_ALIGN_X_CENTER, .y = CLAY_ALIGN_Y_CENTER}}}) {
    CLAY({.id = CLAY_ID("Glass"), .layout = {.sizing = {CLAY_SIZING_FIXED(w), CLAY_SIZING_FIXED(h)}, .padding = {gui_px(24), gui_px(24), gui_px(14), gui_px(16)}, .childGap = gui_px(9), .layoutDirection = CLAY_TOP_TO_BOTTOM},
          .backgroundColor = gui_rgb(t->ink), .userData = gui_look(LOOK_PANEL, GOLD, false)}) {
      if (m->entering) {
        CLAY({.layout = {.sizing = {CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(gui_px(44))}, .childGap = gui_px(12), .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}}}) {
          Clay_ElementId back = CLAY_ID("Back");
          if (gui_tapped(back)) tapped = GUI_BACK;
          CLAY({.id = back, .layout = {.sizing = {.height = CLAY_SIZING_FIXED(gui_px(32))}, .padding = {gui_px(12), gui_px(14), 0, 0}, .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}},
                .backgroundColor = gui_rgb(STONE), .userData = gui_look(LOOK_PLAQUE, GOLD, Clay_PointerOver(back) && gui_mouse_hovering())}) text(TR("< Zurück", "< Back"), 13, FONT_BOLD, t->paper);
          text(m->title, 22, FONT_TITLE, t->hi);
        }
        words(m->status, 14, t->paper);
        CLAY({.layout = {.sizing = {CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(gui_px(48))}, .padding = {gui_px(14), gui_px(14), 0, 0}, .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}},
              .backgroundColor = gui_rgb(PAPER), .userData = gui_look(LOOK_PAPER, GOLD, false)}) text(gui_str("%s_", m->text).chars, 22, FONT_BOLD, INK);
        int c = keyboard(m);
        if (c != GUI_NONE) tapped = c;
        CLAY({.layout = {.sizing = {CLAY_SIZING_GROW(0)}, .layoutDirection = CLAY_TOP_TO_BOTTOM}}) if ((c = rows(m, false, 38)) != GUI_NONE) tapped = c;
        if (m->note[0]) words(m->note, 12, t->muted);
      } else {
        tapped = head(m, w - gui_px(48));
        CLAY({.layout = {.sizing = {CLAY_SIZING_GROW(0), CLAY_SIZING_GROW(0)}, .childGap = gui_px(16)}}) {
          int c;
          CLAY({.id = CLAY_ID("MultiList"), .layout = {.sizing = {CLAY_SIZING_PERCENT(m->dashboard || (m->rows && m->row[0].sub[0]) ? 0.69f : 0.5f), CLAY_SIZING_GROW(0)}, .layoutDirection = CLAY_TOP_TO_BOTTOM, .childGap = gui_px(m->dashboard ? 5 : 7), .padding = CLAY_PADDING_ALL(gui_px(m->dashboard ? 10 : 0))}, .backgroundColor = m->dashboard ? gui_rgb((UiColor){0x2e, 0x1d, 0x10}) : gui_clear(), .userData = m->dashboard ? gui_look(LOOK_WOOD, GOLD_DARK, false) : NULL,
                .clip = {.vertical = true, .childOffset = Clay_GetScrollOffset()}}) if ((c = rows(m, false, line)) != GUI_NONE) tapped = c;
          CLAY({.layout = {.sizing = {CLAY_SIZING_GROW(0), CLAY_SIZING_GROW(0)}, .layoutDirection = CLAY_TOP_TO_BOTTOM, .childGap = gui_px(10)}}) {
            stage(m);
            info(m);
            lobby(m);
            CLAY({.layout = {.sizing = {CLAY_SIZING_GROW(0), CLAY_SIZING_GROW(0)}}}) {}
            CLAY({.layout = {.sizing = {CLAY_SIZING_GROW(0)}, .layoutDirection = CLAY_TOP_TO_BOTTOM, .childGap = gui_px(8)}}) if ((c = rows(m, true, 44)) != GUI_NONE) tapped = c;
          }
        }
        if (f->hints && m->hint) CLAY({.layout = {.sizing = {CLAY_SIZING_GROW(0)}, .childAlignment = {.x = CLAY_ALIGN_X_CENTER}}}) text(m->hint, 12, FONT_TEXT, t->muted);
      }
    }
  }
  if (m->rows && !m->entering) keep_visible(CLAY_ID("MultiList"), CLAY_IDI("Multi", m->sel));
  return tapped;
}
