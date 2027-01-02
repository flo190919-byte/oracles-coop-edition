// What sits over the game picture: the pause menu, a message, and the wait while a sync runs.
#include "gui/widgets.h"
#include "gui/look.h"
#include <math.h>

int gui_error(int *sel, bool issue, bool has_log, const GuiTheme *t, const GuiFrame *f) {
  static const char *const actions[] = {"Create issue", "Copy error log", "Back to menu"};
  gui_begin(page_scale(f));
  int tapped = GUI_NONE;
  keep_visible(CLAY_ID("ErrorList"), CLAY_IDI("Error", *sel));
  PAGE(t, f) {
    if (header(t, "Game stopped", f->hints ? hint_of(f, "select", "back") : NULL)) tapped = ERROR_BACK;
    LIST("ErrorList") {
      paragraph(CLAY_STRING("Sorry this shouldn't have crashed"), TEXT, t->paper, 16, 12);
      paragraph(issue ? CLAY_STRING("Please create an issue and attach the error log") : CLAY_STRING("The error log says what happened. It is in log.txt, too."), SMALL, t->muted, 0, 24);
      for (int i = 0; i < ERROR_ACTIONS; i++) {
        if (list_row(t, (Row){.id = CLAY_IDI("Error", i), .label = gui_str("%s", actions[i]),
                            .enabled = i == ERROR_ISSUE ? issue : i != ERROR_COPY || has_log}, sel, i)) tapped = i;
      }
    }
  }
  return tapped;
}

static const char *const pause_labels[2][PAUSE_ITEMS] = {
  {"Weiterspielen", "Mehrspieler / Lobby", "Randomizer-Setup", "Items & Checkliste", "Ringe", "Speichern", "Laden", "Einstellungen", "Cheats", "Erfolge", "RetroAchievements", "Notfall-Warp (Startstadt)", "Zum Hauptmenü"},
  {"Resume", "Multiplayer / lobby", "Randomizer setup", "Items & checklist", "Rings", "Save", "Load", "Settings", "Cheats", "Achievements", "RetroAchievements", "Emergency warp (home town)", "Main menu"}};

static bool whole;              // the pause menu drawn just now takes the whole window, and so does the message under it
int gui_pause(PauseMenu *m, const GuiTheme *t, const GuiFrame *f) {
  // fits the title, menu rows, the hint and room for a message under them inside the picture;
  // a big picture grows it up to half again the display's scale
  int lines = 0;
  while (lines < 5 && m->lines[lines]) lines++;
  float need_h = 64 + 20 + 14 + (lines ? 34 + 21 * lines : 0) + PAUSE_ITEMS * ROW_H + (f->hints ? 36 : 0) + TOAST_ROOM + 24, need_w = 390;
  // a small picture with room around it: the menu takes the whole window
  whole = f->game.h / need_h < 0.8f;
  SDL_FRect at = whole ? f->safe : f->game;
  gui_begin(fminf(gui_display_scale() * 1.5f, fminf(at.h / need_h, at.w / need_w)));
  int tapped = GUI_NONE, sel = (int)m->sel;
  CLAY({.id = CLAY_ID("Dim"), .layout = {.sizing = {CLAY_SIZING_FIXED(f->w), CLAY_SIZING_FIXED(f->h)}}, .backgroundColor = {12, 8, 4, 150}}) {
    CLAY({.floating = {.attachTo = CLAY_ATTACH_TO_ROOT, .offset = {at.x, at.y}},
          .layout = {.sizing = {CLAY_SIZING_FIXED(at.w), CLAY_SIZING_FIXED(at.h)}, .layoutDirection = CLAY_TOP_TO_BOTTOM,
                     .padding = {0, 0, 0, gui_px(TOAST_ROOM)},
                     .childAlignment = {.x = CLAY_ALIGN_X_CENTER, .y = CLAY_ALIGN_Y_CENTER}, .childGap = gui_px(14)}})
    CLAY({.layout = {.layoutDirection = CLAY_TOP_TO_BOTTOM, .padding = {gui_px(26), gui_px(26), gui_px(16), gui_px(18)}, .childAlignment = {.x = CLAY_ALIGN_X_CENTER}, .childGap = gui_px(10)},
          .backgroundColor = gui_rgb(t->ink), .userData = gui_look(LOOK_PANEL, GOLD, false)}) {
      CLAY_TEXT(CLAY_STRING("Pause"), title_line(TEXT, t->hi));
      if (m->lines[0]) CLAY({.layout = {.sizing = {CLAY_SIZING_FIXED(gui_px(310))}, .padding = {gui_px(12), gui_px(12), gui_px(7), gui_px(7)}, .childGap = gui_px(3), .layoutDirection = CLAY_TOP_TO_BOTTOM, .childAlignment = {.x = CLAY_ALIGN_X_CENTER}},
                             .backgroundColor = gui_rgb(OAK), .userData = gui_look(LOOK_WOOD, GOLD_DARK, false)})
        for (int i = 0; i < 5 && m->lines[i]; i++) label(m->lines[i], i ? 15 : 22, i ? t->paper : t->accent);
      CLAY({.layout = {.sizing = {CLAY_SIZING_FIXED(gui_px(310))}, .layoutDirection = CLAY_TOP_TO_BOTTOM}}) {
        for (int i = 0; i < PAUSE_ITEMS; i++) {
          Clay_ElementId id = CLAY_IDI("Pause", i);
          if (list_row(t, (Row){.id = id, .label = gui_str("%s", m->race && i == PAUSE_RESCUE ? m->rush ? TR("Boss-Rush aufgeben", "Give up the boss rush") : TR("Rennen aufgeben", "Give up the race") : pause_labels[menu_english][i]), .enabled = pause_enabled(m, (PauseItem)i)}, &sel, i)) tapped = i;
        }
      }
      if (f->hints) label(hint_of(f, TR("wählen", "select"), TR("zurück", "back")), TAG, t->muted);
    }
  }
  m->sel = (PauseItem)sel;
  return tapped;
}

int gui_cheats(int *sel, const CheatRow *rows, bool tunes, const GuiTheme *t, const GuiFrame *f) {
  gui_begin(page_scale(f));
  int tapped = GUI_NONE;
  Clay_ElementId list = tunes ? CLAY_ID("TuneList") : CLAY_ID("CheatList");
  keep_visible(list, tunes ? CLAY_IDI("Tune", *sel) : CLAY_IDI("Cheat", *sel));
  PAGE(t, f) {
    if (header(t, tunes ? "Choose Harp tune" : "Cheats", f->hints ? hint_of(f, "select", "back") : NULL))
      tapped = GUI_BACK;
    CLAY(list_box(list)) {
      for (int i = 0; i < (tunes ? HARP_TUNES : CHEAT_ROWS); i++) {
        const CheatRow *r = &rows[i];
        Row row = {.id = tunes ? CLAY_IDI("Tune", i) : CLAY_IDI("Cheat", i), .label = gui_str("%s", r->label),
                   .value = gui_str("%s", r->value), .enabled = r->available, .toggle = r->toggle};
        if (list_row(t, row, sel, i)) tapped = i;
      }
    }
  }
  return tapped;
}

void gui_unlocked(const char *title, const char *says, SDL_Texture *face, uint64_t since, uint64_t all, const GuiTheme *t, const GuiFrame *f) {
  float in = since < 260 ? (float)since / 260 : since + 260 > all ? (float)(all > since ? all - since : 0) / 260 : 1;
  bool bright = since < 1600 && since / 130 & 1;        // it gleams at first
  CLAY({.id = CLAY_ID("Unlocked"),
        .floating = {.attachTo = CLAY_ATTACH_TO_ROOT, .zIndex = 110, .pointerCaptureMode = CLAY_POINTER_CAPTURE_MODE_PASSTHROUGH,
                     .offset = {f->game.x + f->game.w / 2, f->game.y + f->game.h * 0.14f - (1 - in) * (f->game.h * 0.14f + gui_px(110))},
                     .attachPoints = {.element = CLAY_ATTACH_POINT_CENTER_TOP, .parent = CLAY_ATTACH_POINT_LEFT_TOP}},
        .layout = {.sizing = {CLAY_SIZING_FIT(0), CLAY_SIZING_FIT(0)}, .padding = {gui_px(14), gui_px(22), gui_px(10), gui_px(10)}, .childGap = gui_px(16), .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}},
        .backgroundColor = gui_rgb(t->ink), .userData = gui_look(LOOK_WOOD, bright ? t->paper : GOLD, true)}) {
    if (face) CLAY({.layout = {.sizing = {CLAY_SIZING_FIXED(gui_px(72)), CLAY_SIZING_FIXED(gui_px(72))}}, .image = {.imageData = face}}) {}
    CLAY({.layout = {.layoutDirection = CLAY_TOP_TO_BOTTOM, .childGap = gui_px(4)}}) {
      CLAY_TEXT(gui_german(gui_str("%s", title)), title_line(20, t->hi));
      label(says, 20, t->paper);
    }
  }
}

bool gui_toast(const char *msg, const char *action, SDL_Texture *badge, const GuiTheme *t, const GuiFrame *f) {
  SDL_FRect at = whole ? f->safe : f->game;
  whole = false;
  Clay_ElementId u = Clay_GetElementId((Clay_String){.length = action ? (int32_t)SDL_strlen(action) : 0, .chars = action ? action : ""});
  bool tapped = action && gui_tapped(u);
  CLAY({.id = CLAY_ID("Toast"),
        .floating = {.attachTo = CLAY_ATTACH_TO_ROOT, .zIndex = 100,
                     .offset = {at.x + at.w / 2, at.y + at.h - gui_px(14)},
                     .attachPoints = {.element = CLAY_ATTACH_POINT_CENTER_BOTTOM, .parent = CLAY_ATTACH_POINT_LEFT_TOP}},
        .layout = {.sizing = {CLAY_SIZING_FIT(0), CLAY_SIZING_FIXED(gui_px(ROW_H))}, .padding = {gui_px(16), gui_px(action ? 4 : 16), 0, 0},
                   .childGap = gui_px(14), .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}},
        .backgroundColor = gui_rgb(OAK), .userData = gui_look(LOOK_WOOD, GOLD, false)}) {
    if (badge) {
      CLAY({.layout = {.sizing = {CLAY_SIZING_FIXED(gui_px(34)), CLAY_SIZING_FIXED(gui_px(34))}},
            .image = {.imageData = badge}}) {}
    } else mark(true, t->accent);
    label(msg, 22, t->paper);
    if (action)
      CLAY({.id = u, .layout = {.sizing = {CLAY_SIZING_FIT(0), CLAY_SIZING_GROW(0)}, .padding = {gui_px(12), gui_px(12), 0, 0}, .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}}}) {
        label(action, 22, t->accent);
      }
  }
  return tapped;
}

void gui_wait(const char *msg, uint64_t ticks, const GuiTheme *t, const GuiFrame *f) {
  // Over the whole screen, so nothing under it can be hovered or tapped while it waits.
  CLAY({.id = CLAY_ID("Wait"),
        .floating = {.attachTo = CLAY_ATTACH_TO_ROOT, .zIndex = 200},
        .layout = {.sizing = {CLAY_SIZING_FIXED(f->w), CLAY_SIZING_FIXED(f->h)}, .childAlignment = {.x = CLAY_ALIGN_X_CENTER, .y = CLAY_ALIGN_Y_CENTER}},
        .backgroundColor = gui_rgba(t->ink, 200)}) {
    CLAY({.layout = {.sizing = {CLAY_SIZING_FIT(gui_px(200))}, .layoutDirection = CLAY_TOP_TO_BOTTOM, .childGap = gui_px(14),
                     .padding = {gui_px(24), gui_px(24), gui_px(18), gui_px(20)}, .childAlignment = {.x = CLAY_ALIGN_X_CENTER}},
          .backgroundColor = gui_rgb(OAK), .userData = gui_look(LOOK_WOOD, GOLD, true)}) {
      label(msg, TEXT, t->paper);
      // three squares, lit in turn: it is working, without a percentage it cannot know
      int lit = (int)(ticks / 300 % 3);
      CLAY({.layout = {.childGap = gui_px(10)}}) {
        for (int i = 0; i < 3; i++) mark(i == lit, i == lit ? t->accent : t->line_strong);
      }
    }
  }
}

// The clock of a race in the corner of the picture, and under it the word that says all play the same.
void gui_race_clock(const char *time, const char *hash, bool done, const GuiTheme *t, const GuiFrame *f) {
  CLAY({.id = CLAY_ID("RaceClock"),
        .floating = {.attachTo = CLAY_ATTACH_TO_ROOT, .zIndex = 90, .pointerCaptureMode = CLAY_POINTER_CAPTURE_MODE_PASSTHROUGH,
                     .offset = {f->game.x + gui_px(8), f->game.y + f->game.h - gui_px(8)}, .attachPoints = {.element = CLAY_ATTACH_POINT_LEFT_BOTTOM, .parent = CLAY_ATTACH_POINT_LEFT_TOP}},
        .layout = {.padding = {gui_px(9), gui_px(9), gui_px(4), gui_px(4)}, .childGap = gui_px(1), .layoutDirection = CLAY_TOP_TO_BOTTOM},
        .backgroundColor = gui_rgba(OAK, 200), .userData = gui_look(LOOK_WOOD, GOLD_DARK, false)}) {
    label(time, 21, done ? t->accent : t->paper);
    label(hash, 13, t->muted);
  }
}
// Who came in when, once somebody is through.
void gui_reward(const char *title, const char *name, const char *line, const char *hint, const char *status, const GuiTheme *t, const GuiFrame *f) {
  CLAY({.id = CLAY_ID("Reward"),
        .floating = {.attachTo = CLAY_ATTACH_TO_ROOT, .zIndex = 94, .pointerCaptureMode = CLAY_POINTER_CAPTURE_MODE_PASSTHROUGH,
                     .offset = {f->game.x + f->game.w / 2, f->game.y + f->game.h * 0.97f}, .attachPoints = {.element = CLAY_ATTACH_POINT_CENTER_BOTTOM, .parent = CLAY_ATTACH_POINT_LEFT_TOP}},
        .layout = {.padding = {gui_px(18), gui_px(18), gui_px(8), gui_px(10)}, .childGap = gui_px(3), .layoutDirection = CLAY_TOP_TO_BOTTOM, .childAlignment = {.x = CLAY_ALIGN_X_CENTER}},
        .backgroundColor = gui_rgb(OAK), .userData = gui_look(LOOK_WOOD, GOLD, true)}) {
    CLAY_TEXT(gui_str("%s", name[0] ? name : title), title_line(name[0] ? 19 : 16, t->hi));
    if (line[0]) label(line, 18, t->paper);
    if (hint[0]) label(hint, 18, t->accent);
    if (status[0]) label(status, 16, t->paper);
  }
}

int gui_lost(int *sel, bool again, const char *why_not, const char *const lines[], int n, const GuiTheme *t, const GuiFrame *f) {
  const char *const labels[LOST_ACTIONS] = {TR("Neuer Boss-Rush ab Kampf 1", "New boss rush from fight 1"), TR("Zum Hauptmenü", "Main menu")};
  float need_h = 40 + 40 + 26.0f * (float)n + 24 + LOST_ACTIONS * ROW_H + (why_not ? 28 : 0) + (f->hints ? 30 : 0) + 70, need_w = 470;
  gui_begin(fminf(gui_display_scale() * 1.5f, fminf(f->game.h / need_h, f->w / need_w)));
  int tapped = GUI_NONE;
  CLAY({.id = CLAY_ID("Dim"), .layout = {.sizing = {CLAY_SIZING_FIXED(f->w), CLAY_SIZING_FIXED(f->h)}, .childAlignment = {.x = CLAY_ALIGN_X_CENTER, .y = CLAY_ALIGN_Y_CENTER}}, .backgroundColor = {12, 8, 4, 190}}) {
    CLAY({.layout = {.sizing = {CLAY_SIZING_FIXED(gui_px(450))}, .padding = {gui_px(24), gui_px(24), gui_px(18), gui_px(18)}, .childGap = gui_px(12), .layoutDirection = CLAY_TOP_TO_BOTTOM, .childAlignment = {.x = CLAY_ALIGN_X_CENTER}},
          .backgroundColor = gui_rgb(t->ink), .userData = gui_look(LOOK_PANEL, GOLD, false)}) {
      CLAY_TEXT(CLAY_STRING("GAME OVER"), title_line(28, t->hi));
      CLAY({.layout = {.layoutDirection = CLAY_TOP_TO_BOTTOM, .childGap = gui_px(5), .childAlignment = {.x = CLAY_ALIGN_X_CENTER}}}) {
        for (int i = 0; i < n; i++) label(lines[i], i ? 16 : 20, i ? t->muted : t->paper);
      }
      CLAY({.layout = {.sizing = {CLAY_SIZING_GROW(0)}, .layoutDirection = CLAY_TOP_TO_BOTTOM}}) {
        for (int i = 0; i < LOST_ACTIONS; i++) if (list_row(t, (Row){.id = CLAY_IDI("Lost", i), .label = gui_str("%s", labels[i]), .enabled = i != LOST_AGAIN || again}, sel, i)) tapped = i;
      }
      if (why_not) label(why_not, 15, t->paper);
      if (f->hints) label(gui_str("%s %s", hint_ok(f), TR("wählen", "select")).chars, TAG, t->muted);
    }
  }
  return tapped;
}

void gui_race_results(const char *title, const char *const lines[], int n, const GuiTheme *t, const GuiFrame *f) {
  CLAY({.id = CLAY_ID("RaceResults"),
        .floating = {.attachTo = CLAY_ATTACH_TO_ROOT, .zIndex = 95, .pointerCaptureMode = CLAY_POINTER_CAPTURE_MODE_PASSTHROUGH,
                     .offset = {f->game.x + f->game.w / 2, f->game.y + f->game.h * 0.12f}, .attachPoints = {.element = CLAY_ATTACH_POINT_CENTER_TOP, .parent = CLAY_ATTACH_POINT_LEFT_TOP}},
        .layout = {.padding = {gui_px(22), gui_px(22), gui_px(12), gui_px(14)}, .childGap = gui_px(6), .layoutDirection = CLAY_TOP_TO_BOTTOM, .childAlignment = {.x = CLAY_ALIGN_X_CENTER}},
        .backgroundColor = gui_rgb(OAK), .userData = gui_look(LOOK_WOOD, GOLD, true)}) {
    CLAY_TEXT(gui_str("%s", title), title_line(19, t->hi));
    for (int i = 0; i < n; i++) label(lines[i], 18, i ? t->paper : t->accent);
  }
}
