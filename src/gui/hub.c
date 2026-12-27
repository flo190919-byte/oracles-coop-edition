// The start hub, the setup of the randomizer and of a lobby, and the pages where a code, a name or a seed is typed: dark
// glass over the games' title screens, what can be chosen on the left, and on the right what it means and who is there.
#include "gui/widgets.h"
#include <math.h>
#include <string.h>

const char gui_keys[KEYS + 1] = "1234567890ABCDEFGHIJKLMNOPQRSTUVWXYZ-.:<";

static const UiColor player_color[3] = {{0x3f, 0xc4, 0x6a}, {0xe8, 0x4a, 0x48}, {0x5b, 0x7d, 0xf5}};       // as their tunics
static const UiColor AGES = {0x7f, 0xb6, 0xf0}, SEASONS = {0xf2, 0x95, 0x5a}, WHITE = {255, 255, 255};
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

static void dot(UiColor c, float points, bool full) {
  CLAY({.layout = {.sizing = {CLAY_SIZING_FIXED(gui_px(points)), CLAY_SIZING_FIXED(gui_px(points))}},
        .backgroundColor = full ? gui_rgb(c) : gui_clear(), .cornerRadius = corner(points / 2), .border = edge(c, 255, full ? 0.1f : 1.5f)}) {}
}

static void chip(const char *s, UiColor c, bool full) {
  CLAY({.layout = {.sizing = {.height = CLAY_SIZING_FIXED(gui_px(26))}, .padding = {gui_px(9), gui_px(10), 0, 0}, .childGap = gui_px(6), .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}},
        .backgroundColor = gui_rgba(WHITE, 16), .cornerRadius = corner(13)}) {
    dot(c, 8, full);
    text(s, 12.5f, FONT_TEXT, t->paper);
  }
}

// DE | EN, always at the top right.
static int language_switch(const MultiplayerMenu *m) {
  int tapped = GUI_NONE;
  CLAY({.id = CLAY_ID("Language"), .layout = {.sizing = {.height = CLAY_SIZING_FIXED(gui_px(28))}, .padding = CLAY_PADDING_ALL(gui_px(2)), .childGap = gui_px(2), .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}},
        .backgroundColor = gui_rgba(WHITE, 24), .cornerRadius = corner(14), .border = m->on_language ? edge(t->paper, 255, 2) : edge(t->hi, 150, 1)}) {
    for (int i = 0; i < 2; i++) {
      Clay_ElementId id = CLAY_IDI("Tongue", i);
      bool on = menu_english == (i == 1);
      if (gui_tapped(id)) tapped = GUI_LANGUAGE + i;
      CLAY({.id = id, .layout = {.sizing = {CLAY_SIZING_FIXED(gui_px(34)), CLAY_SIZING_GROW(0)}, .childAlignment = {.x = CLAY_ALIGN_X_CENTER, .y = CLAY_ALIGN_Y_CENTER}},
            .backgroundColor = on ? gui_rgb(t->hi) : gui_rgba(WHITE, Clay_PointerOver(id) && gui_mouse_hovering() ? 40 : 0), .cornerRadius = corner(12)})
        text(i ? "EN" : "DE", 13, FONT_BOLD, on ? t->on_hi : t->soft);
    }
  }
  return tapped;
}

static int head(const MultiplayerMenu *m) {
  int tapped = GUI_NONE;
  CLAY({.layout = {.sizing = {CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(gui_px(44))}, .childGap = gui_px(6), .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}}}) {
    if (m->home) {
      text("Oracle of", 21, FONT_BOLD, t->paper);
      text("Ages", 21, FONT_BOLD, AGES);
      text("+", 21, FONT_BOLD, t->muted);
      text("Seasons", 21, FONT_BOLD, SEASONS);
      if (m->version) CLAY({.layout = {.padding = {gui_px(6), 0, gui_px(6), 0}}}) text(m->version, 12, FONT_TEXT, t->muted);
    } else {
      Clay_ElementId back = CLAY_ID("Back");
      if (gui_tapped(back)) tapped = GUI_BACK;
      CLAY({.id = back, .layout = {.sizing = {.height = CLAY_SIZING_FIXED(gui_px(32))}, .padding = {gui_px(12), gui_px(14), 0, 0}, .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}},
            .backgroundColor = gui_rgba(WHITE, Clay_PointerOver(back) && gui_mouse_hovering() ? 40 : 18), .cornerRadius = corner(16)}) text(TR("< Zurück", "< Back"), 13, FONT_TEXT, t->soft);
      CLAY({.layout = {.sizing = {CLAY_SIZING_FIXED(gui_px(4)), CLAY_SIZING_FIXED(1)}}}) {}
      text(m->title, 20, FONT_BOLD, t->paper);
    }
    spacer();
    for (int i = 0; i < 2; i++) chip(gui_str("%s: %s", i ? "Seasons" : "Ages", m->rom[i] ? TR("Bereit", "Ready") : TR("Fehlt", "Missing")).chars, m->rom[i] ? t->accent : t->error, m->rom[i]);
    chip(m->name, t->hi, true);
    chip(m->pad[0] ? m->pad : "Controller", m->pad[0] ? t->accent : t->muted, m->pad[0] != 0);
    int tongue = language_switch(m);
    if (tongue != GUI_NONE) tapped = tongue;
  }
  CLAY({.layout = {.sizing = {CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(1)}}, .backgroundColor = gui_rgba(WHITE, 28)}) {}
  return tapped;
}

static void toggle(bool on, bool enabled) {
  uint8_t a = enabled ? 255 : 90;
  CLAY({.layout = {.sizing = {CLAY_SIZING_FIXED(gui_px(34)), CLAY_SIZING_FIXED(gui_px(18))}, .padding = CLAY_PADDING_ALL(gui_px(2)),
                   .childAlignment = {.x = on ? CLAY_ALIGN_X_RIGHT : CLAY_ALIGN_X_LEFT, .y = CLAY_ALIGN_Y_CENTER}},
        .backgroundColor = on ? gui_rgba(t->accent, a) : gui_rgba(t->line_strong, enabled ? 150 : 70), .cornerRadius = corner(9)}) {
    CLAY({.layout = {.sizing = {CLAY_SIZING_FIXED(gui_px(14)), CLAY_SIZING_FIXED(gui_px(14))}}, .backgroundColor = gui_rgba(WHITE, a), .cornerRadius = corner(7)}) {}
  }
}

static int choices(const MultiplayerRow *r, int i, bool selected) {
  int tapped = GUI_NONE;
  bool presets = r->kind == ROW_PRESETS;
  CLAY({.layout = {.childGap = gui_px(presets ? 8 : 2), .padding = CLAY_PADDING_ALL(gui_px(presets ? 0 : 2)), .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}},
        .backgroundColor = presets ? gui_clear() : gui_rgba(WHITE, 14), .cornerRadius = corner(8)}) {
    for (int k = 0; k < r->choices; k++) {
      Clay_ElementId id = CLAY_IDI("Choice", i * MULTI_CHOICES + k);
      bool on = k == r->at, over = r->enabled && gui_mouse_hovering() && Clay_PointerOver(id), mark = presets && selected && k == r->marked;
      if (r->enabled && gui_tapped(id)) tapped = GUI_CHOICE + i * MULTI_CHOICES + k;
      CLAY({.id = id, .layout = {.sizing = {.height = CLAY_SIZING_FIXED(gui_px(presets ? 28 : 22))}, .padding = {gui_px(presets ? 13 : 7), gui_px(presets ? 13 : 7), 0, 0}, .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}},
            .backgroundColor = on ? gui_rgba(t->hi, r->enabled ? 255 : 90) : over ? gui_rgba(WHITE, 34) : presets ? gui_rgba(WHITE, 18) : gui_clear(),
            .cornerRadius = corner(presets ? 14 : 6), .border = mark ? edge(t->paper, 255, 1.5f) : (Clay_BorderElementConfig){0}}) {
        text(r->choice[k], 12.5f, on ? FONT_BOLD : FONT_TEXT, on ? t->on_hi : r->enabled ? t->paper : t->muted);
      }
    }
  }
  return tapped;
}

// The three parts of the setup. Those that count for nothing in this mode are grey and say so.
static int tabs(const MultiplayerRow *r, int i, bool selected) {
  int tapped = GUI_NONE;
  CLAY({.id = CLAY_IDI("Multi", i), .layout = {.sizing = {CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(gui_px(38))}, .padding = CLAY_PADDING_ALL(gui_px(3)), .childGap = gui_px(4)},
        .backgroundColor = gui_rgba(WHITE, 16), .cornerRadius = corner(11), .border = selected ? edge(t->paper, 255, 1.5f) : edge(WHITE, 40, 1)}) {
    for (int k = 0; k < r->choices; k++) {
      Clay_ElementId id = CLAY_IDI("Choice", i * MULTI_CHOICES + k);
      bool on = k == r->at, dim = r->dim >> k & 1;
      if (gui_tapped(id)) tapped = GUI_CHOICE + i * MULTI_CHOICES + k;
      CLAY({.id = id, .layout = {.sizing = {CLAY_SIZING_PERCENT(1.0f / (float)r->choices), CLAY_SIZING_GROW(0)}, .childAlignment = {.x = CLAY_ALIGN_X_CENTER, .y = CLAY_ALIGN_Y_CENTER}},
            .backgroundColor = on ? dim ? gui_rgb(t->line_strong) : gui_rgb(t->hi) : gui_rgba(WHITE, Clay_PointerOver(id) && gui_mouse_hovering() ? 40 : 0), .cornerRadius = corner(8)})
        text(r->choice[k], 14, on ? FONT_BOLD : FONT_TEXT, on ? dim ? t->paper : t->on_hi : dim ? t->muted : t->paper);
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
  UiColor fg = r->strong ? t->on_hi : r->enabled ? t->paper : t->muted;
  Clay_Color back = r->danger ? gui_rgba(t->error, 235) : r->strong ? gui_rgba(t->accent, r->enabled ? selected ? 255 : 215 : 70) : selected ? gui_rgba(t->hi, 38) : gui_rgba(WHITE, m->home || r->side || m->entering || r->kind == ROW_CODE || r->kind == ROW_BUTTON ? 15 : 0);
  CLAY({.id = id, .layout = {.sizing = {CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(gui_px(height))}, .padding = {gui_px(12), gui_px(10), 0, 0}, .childGap = gui_px(8), .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}},
        .backgroundColor = back, .cornerRadius = corner(9), .border = selected ? edge(r->strong ? t->paper : t->hi, 255, 1.5f) : (Clay_BorderElementConfig){0}}) {
    if (r->strong && !r->value[0]) spacer();
    if (r->sub[0]) CLAY({.layout = {.sizing = {CLAY_SIZING_GROW(0)}, .layoutDirection = CLAY_TOP_TO_BOTTOM, .childGap = gui_px(3)}}) {
      CLAY({.layout = {.sizing = {CLAY_SIZING_GROW(0)}, .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}}}) {
        text(r->label, 15, FONT_BOLD, fg);
        spacer();
        text(r->value, 13, r->done ? FONT_BOLD : FONT_TEXT, r->done ? t->accent : t->hi);
      }
      text(r->sub, 12.5f, FONT_TEXT, t->soft);
    }
    else text(r->label, m->home || r->strong ? 15 : 14, r->strong ? FONT_BOLD : FONT_TEXT, fg);
    if (!r->sub[0]) spacer();
    if (own_choices) { int c = choices(r, i, selected); if (c != GUI_NONE) { m->sel = i; tapped = c; } }
    else if (r->kind == ROW_TOGGLE) { if (r->value[0]) text(r->value, 12, FONT_TEXT, t->muted); toggle(r->on, r->enabled); }
    else if (r->kind == ROW_CODE) {
      text(r->value, r->enabled ? 13.5f : 13, r->enabled ? FONT_BOLD : FONT_TEXT, r->enabled ? t->hi : t->muted);
      if (r->enabled) CLAY({.layout = {.padding = {gui_px(8), gui_px(8), gui_px(2), gui_px(2)}}, .backgroundColor = gui_rgba(t->accent, 50), .cornerRadius = corner(6)}) text(TR("Kopieren", "Copy"), 12, FONT_TEXT, t->accent);
    } else if (r->value[0] && !r->sub[0]) text(r->value, 13, r->done ? FONT_BOLD : FONT_TEXT, r->strong ? t->on_hi : r->done ? t->accent : t->muted);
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
          CLAY({.layout = {.sizing = {n > 1 ? CLAY_SIZING_PERCENT(m->row[i].sub[0] ? k ? 0.17f : 0.815f : n < 4 ? 1.0f / n : k ? 0.21f : 0.37f) : CLAY_SIZING_GROW(0)}}}) { int c = one_row(m, i + k, m->row[i].sub[0] ? 54 : height, marked); if (c != GUI_NONE) tapped = c; }
        }
      }
    }
    i += n;
  }
  return tapped;
}

static Clay_ElementDeclaration card(void) {
  return (Clay_ElementDeclaration){.layout = {.sizing = {CLAY_SIZING_GROW(0)}, .padding = CLAY_PADDING_ALL(gui_px(14)), .childGap = gui_px(8), .layoutDirection = CLAY_TOP_TO_BOTTOM},
                                   .backgroundColor = gui_rgba(WHITE, 13), .cornerRadius = corner(12)};
}

static void info(const MultiplayerMenu *m) {
  if (!m->note[0] && !m->places[0]) return;
  // a long text is set smaller and takes the place of the two facts, the lobby below needs its own
  size_t long_ = m->dashboard ? strlen(m->note) : 0;
  CLAY(card()) {
    if (m->note_title) text(m->note_title, 15, FONT_BOLD, t->hi);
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
            .backgroundColor = m->hero_locked ? gui_rgba(WHITE, 60) : gui_rgba(t->accent, 46), .cornerRadius = corner(14), .border = edge(m->hero_locked ? t->muted : t->accent, 200, 1.5f)})
        CLAY({.layout = {.sizing = {CLAY_SIZING_FIXED(gui_px(96)), CLAY_SIZING_FIXED(gui_px(96))}}, .image = {.imageData = m->hero}}) {}
      CLAY({.layout = {.sizing = {CLAY_SIZING_GROW(0)}, .layoutDirection = CLAY_TOP_TO_BOTTOM, .childGap = gui_px(6)}}) {
        text(m->hero_name, 17, FONT_BOLD, m->hero_locked ? t->muted : t->paper);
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
      text("Lobby", 15, FONT_BOLD, t->hi);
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
            .backgroundColor = gui_rgba(c, q->there ? 34 : 12), .cornerRadius = corner(9)}) {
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
                .backgroundColor = on ? gui_rgb(t->hi) : gui_rgba(WHITE, over ? 40 : 18), .cornerRadius = corner(8)})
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
  float w = fminf(f->safe.w - 2 * gui_px(18), gui_px(m->entering ? 600 : m->dashboard ? 1000 : 880)), h = fminf(f->safe.h - 2 * gui_px(16), gui_px(m->entering ? 470 : m->dashboard ? 740 : 532));
  // the lines of the setup take the height there is, whatever part of it is open
  float line = m->dashboard ? fminf(44, fmaxf(24, (h / gui_px(1000) * 1000 - 196) / 10 - 5)) : 44;
  if (!m->dashboard && m->rows && !m->row[0].section) line = fminf(44, fmaxf(30, (h / gui_px(1000) * 1000 - 118) / (float)(m->row[m->rows - 1].line + 1) - 7));
  CLAY({.id = CLAY_ID("Page"), .layout = {.sizing = {CLAY_SIZING_FIXED(f->w), CLAY_SIZING_FIXED(f->h)}, .childAlignment = {.x = CLAY_ALIGN_X_CENTER, .y = CLAY_ALIGN_Y_CENTER}}}) {
    CLAY({.id = CLAY_ID("Glass"), .layout = {.sizing = {CLAY_SIZING_FIXED(w), CLAY_SIZING_FIXED(h)}, .padding = {gui_px(18), gui_px(18), gui_px(10), gui_px(10)}, .childGap = gui_px(10), .layoutDirection = CLAY_TOP_TO_BOTTOM},
          .backgroundColor = {12, 15, 24, m->dashboard ? 246 : 226}, .cornerRadius = corner(18), .border = edge(WHITE, 36, 1)}) {
      if (m->entering) {
        CLAY({.layout = {.sizing = {CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(gui_px(44))}, .childGap = gui_px(12), .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}}}) {
          Clay_ElementId back = CLAY_ID("Back");
          if (gui_tapped(back)) tapped = GUI_BACK;
          CLAY({.id = back, .layout = {.sizing = {.height = CLAY_SIZING_FIXED(gui_px(32))}, .padding = {gui_px(12), gui_px(14), 0, 0}, .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}},
                .backgroundColor = gui_rgba(WHITE, 18), .cornerRadius = corner(16)}) text(TR("< Zurück", "< Back"), 13, FONT_TEXT, t->soft);
          text(m->title, 20, FONT_BOLD, t->paper);
        }
        words(m->status, 14, t->paper);
        CLAY({.layout = {.sizing = {CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(gui_px(48))}, .padding = {gui_px(14), gui_px(14), 0, 0}, .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}},
              .backgroundColor = gui_rgba(WHITE, 16), .cornerRadius = corner(10), .border = edge(t->hi, 200, 1.5f)}) text(gui_str("%s_", m->text).chars, 22, FONT_BOLD, t->paper);
        int c = keyboard(m);
        if (c != GUI_NONE) tapped = c;
        CLAY({.layout = {.sizing = {CLAY_SIZING_GROW(0)}, .layoutDirection = CLAY_TOP_TO_BOTTOM}}) if ((c = rows(m, false, 38)) != GUI_NONE) tapped = c;
        if (m->note[0]) words(m->note, 12, t->muted);
      } else {
        tapped = head(m);
        CLAY({.layout = {.sizing = {CLAY_SIZING_GROW(0), CLAY_SIZING_GROW(0)}, .childGap = gui_px(16)}}) {
          int c;
          CLAY({.id = CLAY_ID("MultiList"), .layout = {.sizing = {CLAY_SIZING_PERCENT(m->dashboard || (m->rows && m->row[0].sub[0]) ? 0.69f : 0.5f), CLAY_SIZING_GROW(0)}, .layoutDirection = CLAY_TOP_TO_BOTTOM, .childGap = gui_px(m->dashboard ? 5 : 7), .padding = CLAY_PADDING_ALL(gui_px(m->dashboard ? 10 : 0))}, .backgroundColor = m->dashboard ? (Clay_Color){6, 8, 14, 170} : gui_clear(), .cornerRadius = corner(12),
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
