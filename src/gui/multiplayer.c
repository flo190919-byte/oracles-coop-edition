// The tracker (Pause > Items & Checkliste): what Link has of the things that matter, the dungeons, and the owls' hints; and the
// world inventory, the other world's things in the same tiles.
#include "gui/widgets.h"
#include <math.h>

static const UiColor WHITE = {255, 255, 255}, NIGHT = {24, 29, 43}, SLATE = {58, 67, 90}, SOFT = {188, 198, 218}, AMBER = {255, 176, 46}, GREEN = {116, 214, 92};
typedef struct { UiColor accent, second, tile; const char *name; } World;
static const World worlds[2] = {{{84, 190, 255}, {60, 226, 226}, {30, 78, 126}, "Oracle of Ages"}, {{246, 200, 72}, {116, 214, 92}, {92, 84, 26}, "Oracle of Seasons"}};
static GuiTheme theme;

static void text(const char *s, float points, int font, UiColor c) {
  CLAY_TEXT(gui_str("%s", s), CLAY_TEXT_CONFIG({.textColor = gui_rgb(c), .fontId = (uint16_t)font, .fontSize = gui_px(points), .wrapMode = CLAY_TEXT_WRAP_NONE}));
}
static void words(const char *s, float points, int font, UiColor c, bool centred) {
  CLAY_TEXT(gui_str("%s", s), CLAY_TEXT_CONFIG({.textColor = gui_rgb(c), .fontId = (uint16_t)font, .fontSize = gui_px(points), .lineHeight = gui_px(points * 1.25f), .wrapMode = CLAY_TEXT_WRAP_WORDS,
                                                .textAlignment = centred ? CLAY_TEXT_ALIGN_CENTER : CLAY_TEXT_ALIGN_LEFT}));
}
static Clay_CornerRadius corner(float points) { return CLAY_CORNER_RADIUS(gui_px(points)); }
static Clay_BorderElementConfig edge(UiColor c, uint8_t alpha, float points) { return (Clay_BorderElementConfig){.color = gui_rgba(c, alpha), .width = CLAY_BORDER_OUTSIDE(gui_px(points))}; }

// Two or one colours in a rounded bar.
static void bar(float height, float first, UiColor a, float second, UiColor b) {
  CLAY({.layout = {.sizing = {CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(gui_px(height))}}, .backgroundColor = gui_rgb(SLATE), .cornerRadius = corner(height / 2)}) {
    if (first > 0) CLAY({.layout = {.sizing = {CLAY_SIZING_PERCENT(first), CLAY_SIZING_GROW(0)}}, .backgroundColor = gui_rgb(a), .cornerRadius = corner(height / 2)}) {}
    if (second > 0) CLAY({.layout = {.sizing = {CLAY_SIZING_PERCENT(second), CLAY_SIZING_GROW(0)}}, .backgroundColor = gui_rgb(b), .cornerRadius = corner(height / 2)}) {}
  }
}

static void badge(const char *s, UiColor back, UiColor ink) {
  CLAY({.layout = {.sizing = {.height = CLAY_SIZING_FIXED(gui_px(18))}, .padding = {gui_px(6), gui_px(6), 0, 0}, .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}}, .backgroundColor = gui_rgb(back), .cornerRadius = corner(9)})
    text(s, 12, FONT_BOLD, ink);
}

// Glass over whatever is behind, with a title, what goes back, and tabs. begin/end by the macro below.
static Clay_ElementDeclaration page(const GuiFrame *f, float w, float h) {
  return (Clay_ElementDeclaration){.id = CLAY_ID("Glass"), .layout = {.sizing = {CLAY_SIZING_FIXED(fminf(f->safe.w - 2 * gui_px(8), gui_px(w))), CLAY_SIZING_FIXED(fminf(f->safe.h - 2 * gui_px(8), gui_px(h)))},
            .padding = {gui_px(18), gui_px(18), gui_px(12), gui_px(12)}, .childGap = gui_px(10), .layoutDirection = CLAY_TOP_TO_BOTTOM},
          .backgroundColor = {14, 17, 27, 244}, .cornerRadius = corner(18), .border = edge(WHITE, 60, 1)};
}
static Clay_ElementDeclaration screen(const GuiFrame *f) {
  return (Clay_ElementDeclaration){.id = CLAY_ID("Page"), .layout = {.sizing = {CLAY_SIZING_FIXED(f->w), CLAY_SIZING_FIXED(f->h)}, .childAlignment = {.x = CLAY_ALIGN_X_CENTER, .y = CLAY_ALIGN_Y_CENTER}}};
}
static bool back_button(void) {
  Clay_ElementId back = CLAY_ID("Back");
  bool tapped = gui_tapped(back);
  CLAY({.id = back, .layout = {.sizing = {.height = CLAY_SIZING_FIXED(gui_px(32))}, .padding = {gui_px(12), gui_px(14), 0, 0}, .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}},
        .backgroundColor = gui_rgba(WHITE, Clay_PointerOver(back) && gui_mouse_hovering() ? 50 : 24), .cornerRadius = corner(16)}) text(TR("< Zurück", "< Back"), 13, FONT_TEXT, WHITE);
  return tapped;
}

static float part_of(int found, int all) { return all ? (float)found / (float)all : 0; }

static void progress(const Checklist *c) {
  int found = c->found[0] + c->found[1], all = c->all[0] + c->all[1];
  CLAY({.layout = {.sizing = {CLAY_SIZING_GROW(0)}, .childGap = gui_px(5), .layoutDirection = CLAY_TOP_TO_BOTTOM}}) {
    CLAY({.layout = {.sizing = {CLAY_SIZING_GROW(0)}, .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}, .childGap = gui_px(10)}}) {
      text(gui_str(TR("Fortschritt: %d / %d Checks", "Progress: %d / %d checks"), found, all).chars, 16, FONT_BOLD, WHITE);
      spacer();
      text(gui_str("%d %%", all ? found * 100 / all : 0).chars, 18, FONT_BOLD, GREEN);
    }
    bar(14, part_of(c->found[0], all), worlds[0].accent, part_of(c->found[1], all), worlds[1].accent);
    if (c->goal[0]) text(c->goal, 14, FONT_BOLD, c->goal_met ? GREEN : AMBER);
  }
}

// A thing with its picture, its name, and in the corner how good it is.
static void tile(Clay_ElementId id, const World *w, const char *name, const char *mark, SDL_Texture *icon, bool have, bool waits, bool selected, float height) {
  UiColor line = selected ? WHITE : have ? w->accent : waits ? AMBER : SLATE;
  CLAY({.id = id, .layout = {.sizing = {CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(gui_px(height))}, .padding = {gui_px(4), gui_px(4), gui_px(8), gui_px(6)}, .childGap = gui_px(5), .layoutDirection = CLAY_TOP_TO_BOTTOM,
                             .childAlignment = {.x = CLAY_ALIGN_X_CENTER, .y = CLAY_ALIGN_Y_CENTER}},
        .backgroundColor = have || waits ? gui_rgb(w->tile) : gui_rgb(NIGHT), .cornerRadius = corner(12), .border = edge(line, 255, selected ? 3 : have ? 2 : 1.5f)}) {
    float s = height - 56;
    CLAY({.layout = {.sizing = {CLAY_SIZING_FIXED(gui_px(s)), CLAY_SIZING_FIXED(gui_px(s))}}, .image = {.imageData = icon}, .backgroundColor = icon ? gui_clear() : gui_rgba(SLATE, 120), .cornerRadius = corner(icon ? 0 : 8)}) {}
    CLAY({.layout = {.sizing = {CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(gui_px(32))}, .childAlignment = {.x = CLAY_ALIGN_X_CENTER, .y = CLAY_ALIGN_Y_CENTER}}}) words(name, 11.5f, FONT_BOLD, have || waits ? WHITE : SOFT, true);
    if (mark[0]) CLAY({.floating = {.attachTo = CLAY_ATTACH_TO_PARENT, .attachPoints = {.element = CLAY_ATTACH_POINT_RIGHT_TOP, .parent = CLAY_ATTACH_POINT_RIGHT_TOP}, .offset = {-gui_px(5), gui_px(5)}, .pointerCaptureMode = CLAY_POINTER_CAPTURE_MODE_PASSTHROUGH}})
      badge(mark, have ? w->accent : AMBER, NIGHT);
  }
}

static void items(const Checklist *c) {
  enum { COLUMNS = 4 };
  CLAY({.layout = {.sizing = {CLAY_SIZING_GROW(0), CLAY_SIZING_GROW(0)}, .childGap = gui_px(14)}}) {
    for (int g = 0; g < 2; g++) CLAY({.layout = {.sizing = {CLAY_SIZING_PERCENT(0.5f), CLAY_SIZING_GROW(0)}, .padding = CLAY_PADDING_ALL(gui_px(10)), .childGap = gui_px(8), .layoutDirection = CLAY_TOP_TO_BOTTOM},
                                      .backgroundColor = gui_rgba(worlds[g].tile, 70), .cornerRadius = corner(14), .border = edge(worlds[g].accent, 130, 1)}) {
      CLAY({.layout = {.sizing = {CLAY_SIZING_GROW(0)}, .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}}}) {
        text(worlds[g].name, 17, FONT_BOLD, worlds[g].accent);
        spacer();
        text(gui_str("%d / %d", c->found[g], c->all[g]).chars, 14, FONT_BOLD, WHITE);
      }
      bar(6, part_of(c->found[g], c->all[g]), worlds[g].accent, 0, WHITE);
      for (int row = 0; row < TRACKED / COLUMNS; row++) CLAY({.layout = {.sizing = {CLAY_SIZING_GROW(0)}, .childGap = gui_px(8)}}) {
        for (int k = 0; k < COLUMNS; k++) {
          int i = row * COLUMNS + k;
          const TrackedItem *q = &c->item[g][i];
          CLAY({.layout = {.sizing = {CLAY_SIZING_PERCENT(1.0f / COLUMNS)}}}) tile(CLAY_IDI("Tracked", g * TRACKED + i), &worlds[g], q->name, q->badge, q->icon, q->have, q->waits, false, 127);
        }
      }
    }
  }
}

static void dungeons(const Checklist *c) {
  const World *w = &worlds[c->page == CHECK_SEASONS];
  static const char *const heads[2][DUNGEON_THINGS] = {{"Schlüssel", "Boss-Schl.", "Karte", "Kompass", "Essenz"}, {"Keys", "Boss key", "Map", "Compass", "Essence"}};
  if (!c->there) { words(TR("In dieser Welt gibt es noch keinen Spielstand.", "There is no save in this world yet."), 15, FONT_TEXT, SOFT, false); CLAY({.layout = {.sizing = {CLAY_SIZING_GROW(0), CLAY_SIZING_GROW(0)}}}) {} return; }
  CLAY({.layout = {.sizing = {CLAY_SIZING_GROW(0), CLAY_SIZING_GROW(0)}, .childGap = gui_px(4), .layoutDirection = CLAY_TOP_TO_BOTTOM}}) {
    CLAY({.layout = {.sizing = {CLAY_SIZING_GROW(0)}, .padding = {gui_px(14), gui_px(14), 0, 0}, .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}}}) {
      CLAY({.layout = {.sizing = {CLAY_SIZING_PERCENT(0.22f)}}}) text("Dungeon", 13, FONT_BOLD, w->accent);
      for (int k = 0; k < DUNGEON_THINGS; k++) CLAY({.layout = {.sizing = {CLAY_SIZING_PERCENT(0.156f)}, .childAlignment = {.x = CLAY_ALIGN_X_CENTER}}}) text(heads[menu_english][k], 13, FONT_BOLD, w->accent);
    }
    for (int i = 0; i < c->rows; i++) {
      const ChecklistRow *r = &c->row[i];
      bool done = r->have[DUNGEON_ESSENCE];
      CLAY({.layout = {.sizing = {CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(gui_px(40))}, .padding = {gui_px(14), gui_px(14), 0, 0}, .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}},
            .backgroundColor = done ? gui_rgb(w->tile) : gui_rgb(NIGHT), .cornerRadius = corner(10), .border = edge(done ? w->accent : SLATE, 255, 1.5f)}) {
        CLAY({.layout = {.sizing = {CLAY_SIZING_PERCENT(0.22f)}}}) text(r->name, 16, FONT_BOLD, WHITE);
        for (int k = 0; k < DUNGEON_THINGS; k++) CLAY({.layout = {.sizing = {CLAY_SIZING_PERCENT(0.156f)}, .childGap = gui_px(6), .childAlignment = {.x = CLAY_ALIGN_X_CENTER, .y = CLAY_ALIGN_Y_CENTER}}}) {
          if (r->icon[k]) CLAY({.layout = {.sizing = {CLAY_SIZING_FIXED(gui_px(32)), CLAY_SIZING_FIXED(gui_px(32))}}, .image = {.imageData = r->icon[k]}}) {}
          else text(r->have[k] ? "[x]" : "[ ]", 14, FONT_BOLD, r->have[k] ? w->accent : SOFT);
          if (k == DUNGEON_KEY) text(gui_str("%d/%d", r->keys, r->total).chars, 15, FONT_BOLD, r->keys ? WHITE : SOFT);
        }
      }
    }
  }
}

static void doors(const Checklist *c) {
  CLAY({.layout = {.sizing = {CLAY_SIZING_GROW(0), CLAY_SIZING_GROW(0)}, .childGap = gui_px(14)}}) {
    for (int g = 0; g < 2; g++) CLAY({.layout = {.sizing = {CLAY_SIZING_PERCENT(0.5f), CLAY_SIZING_GROW(0)}, .padding = CLAY_PADDING_ALL(gui_px(10)), .childGap = gui_px(5), .layoutDirection = CLAY_TOP_TO_BOTTOM},
                                      .backgroundColor = gui_rgba(worlds[g].tile, 70), .cornerRadius = corner(14), .border = edge(worlds[g].accent, 130, 1)}) {
      text(gui_str(TR("Eingänge in %s", "Entrances in %s"), g ? "Holodrum (Seasons)" : "Labrynna (Ages)").chars, 15, FONT_BOLD, worlds[g].accent);
      for (int d = 0; d < 8; d++) {
        const ChecklistDoor *r = &c->door[g][d];
        bool known = r->inside[0] != 0;
        CLAY({.layout = {.sizing = {CLAY_SIZING_GROW(0), CLAY_SIZING_GROW(0)}, .padding = {gui_px(10), gui_px(8), 0, 0}, .childGap = gui_px(4), .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}},
              .backgroundColor = known ? gui_rgb(worlds[r->world].tile) : gui_rgb(NIGHT), .cornerRadius = corner(10), .border = edge(known ? worlds[r->world].accent : SLATE, 255, 1.5f)}) {
          CLAY({.layout = {.sizing = {CLAY_SIZING_GROW(0)}, .childGap = gui_px(1), .layoutDirection = CLAY_TOP_TO_BOTTOM}}) {
            text(gui_str("%s D%d", r->where, d + 1).chars, 12.5f, FONT_TEXT, SOFT);
            text(gui_str("\xc2\xbb %s", known ? r->inside : "???").chars, 13, FONT_BOLD, known ? WHITE : SOFT);
          }
          if (known) for (int k = 0; k < 3; k++) {
            if (r->icon[k]) CLAY({.layout = {.sizing = {CLAY_SIZING_FIXED(gui_px(20)), CLAY_SIZING_FIXED(gui_px(20))}}, .image = {.imageData = r->icon[k]}}) {}
            if (!k) text(gui_str("%d/%d", r->keys, r->total).chars, 13, FONT_BOLD, r->keys ? WHITE : SOFT);
          }
        }
      }
    }
  }
}

// True when the button that buys one is tapped.
static bool hint_shop(const Checklist *c) {
  if (!c->offer) return false;
  Clay_ElementId id = CLAY_ID("BuyHint");
  bool over = c->sells && gui_mouse_hovering() && Clay_PointerOver(id);
  UiColor back = c->sure ? AMBER : GREEN;
  CLAY({.layout = {.sizing = {CLAY_SIZING_GROW(0)}, .childGap = gui_px(14), .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}}}) {
    CLAY({.id = id, .layout = {.sizing = {.height = CLAY_SIZING_FIXED(gui_px(40))}, .padding = {gui_px(18), gui_px(18), 0, 0}, .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}},
          .backgroundColor = c->sells ? gui_rgba(back, over ? 255 : 225) : gui_rgba(WHITE, 24), .cornerRadius = corner(12)}) text(c->offer, 15, FONT_BOLD, c->sells ? NIGHT : SOFT);
    CLAY({.layout = {.sizing = {CLAY_SIZING_GROW(0)}}}) if (c->offer_note) words(c->offer_note, 13, FONT_TEXT, SOFT, false);
  }
  return c->sells && gui_tapped(id);
}

static void hints(const Checklist *c) {
  if (!c->hints) {
    CLAY({.layout = {.sizing = {CLAY_SIZING_GROW(0), CLAY_SIZING_GROW(0)}, .padding = {gui_px(60), gui_px(60), gui_px(60), 0}}})
      words(c->run ? TR("Noch keine Hinweise. Stell dich in den Dungeons vor eine Eulenstatue und drücke A, oder triff sie mit einem Arkanum-Kern. Jede nennt etwas Wichtiges, das du jetzt schon holen kannst, und wo es liegt.",
                       "No hints yet. In the dungeons, stand in front of an owl statue and press A, or hit it with a Mystery Seed. Each one names something important you can get right now, and where it lies.")
                   : TR("Hinweise gibt es im Randomizer: Dort verraten die Eulenstatuen, wo wichtige Gegenstände liegen.", "Hints are for the randomizer: there the owl statues tell where important things lie."), 16, FONT_TEXT, SOFT, true);
    return;
  }
  CLAY({.id = CLAY_ID("Hints"), .layout = {.sizing = {CLAY_SIZING_GROW(0), CLAY_SIZING_GROW(0)}, .childGap = gui_px(8), .layoutDirection = CLAY_TOP_TO_BOTTOM}, .clip = {.vertical = true, .childOffset = Clay_GetScrollOffset()}}) {
    for (int i = 0; i < c->hints; i++) {
      const ChecklistHint *h = &c->hint[i];
      CLAY({.id = CLAY_IDI("Hint", i), .layout = {.sizing = {CLAY_SIZING_GROW(0)}, .padding = {gui_px(14), gui_px(14), gui_px(10), gui_px(10)}, .childGap = gui_px(12), .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}},
            .backgroundColor = gui_rgb(NIGHT), .cornerRadius = corner(12), .border = edge(h->done ? GREEN : AMBER, 255, 1.5f)}) {
        CLAY({.layout = {.sizing = {CLAY_SIZING_GROW(0)}, .childGap = gui_px(3), .layoutDirection = CLAY_TOP_TO_BOTTOM}}) {
          words(h->text, 15, h->done ? FONT_TEXT : FONT_BOLD, h->done ? SOFT : WHITE, false);
          text(h->by, 12, FONT_TEXT, SOFT);
        }
        badge(h->done ? TR("gefunden", "found") : h->open ? TR("erreichbar", "in reach") : TR("später", "later"), h->done ? GREEN : h->open ? AMBER : SOFT, NIGHT);
      }
    }
  }
  keep_visible(CLAY_ID("Hints"), CLAY_IDI("Hint", c->scroll));
}

int gui_checklist(const Checklist *c, const GuiFrame *f) {
  static const char *const pages[2][CHECK_PAGES] = {{"Items", "Dungeons Ages", "Dungeons Seasons", "Eingänge", "Tausch", "Hinweise"}, {"Items", "Dungeons Ages", "Dungeons Seasons", "Entrances", "Trades", "Hints"}};
  gui_theme_hub(&theme);
  gui_set_hub(true);
  gui_begin(fminf(f->safe.w / 900, f->safe.h / 640));
  int tapped = GUI_NONE;
  CLAY(screen(f)) CLAY(page(f, 884, 624)) {
    CLAY({.layout = {.sizing = {CLAY_SIZING_GROW(0)}, .childGap = gui_px(6), .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}}}) {
      if (back_button()) tapped = GUI_BACK;
      CLAY({.layout = {.sizing = {CLAY_SIZING_FIXED(gui_px(6)), CLAY_SIZING_FIXED(1)}}}) {}
      if (!c->trades) text(TR("Items & Checkliste", "Items & checklist"), 16, FONT_BOLD, WHITE);       // all the tabs need its room
      spacer();
      for (int i = 0; i < CHECK_PAGES; i++) {
        if ((i == CHECK_TRADES && !c->trades) || (i == CHECK_DOORS && !c->doors)) continue;
        Clay_ElementId id = CLAY_IDI("Tab", i);
        bool on = i == c->page;
        UiColor lit = i == CHECK_AGES ? worlds[0].accent : i == CHECK_SEASONS ? worlds[1].accent : i == CHECK_HINTS ? AMBER : WHITE;
        if (gui_tapped(id)) tapped = i;
        CLAY({.id = id, .layout = {.sizing = {.height = CLAY_SIZING_FIXED(gui_px(32))}, .padding = {gui_px(13), gui_px(13), 0, 0}, .childGap = gui_px(6), .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}},
              .backgroundColor = on ? gui_rgb(lit) : gui_rgba(WHITE, Clay_PointerOver(id) && gui_mouse_hovering() ? 50 : 24), .cornerRadius = corner(16)}) {
          text(pages[menu_english][i], 13.5f, on ? FONT_BOLD : FONT_TEXT, on ? NIGHT : WHITE);
          if (i == CHECK_HINTS && c->hints) text(gui_str("%d", c->hints).chars, 13.5f, FONT_BOLD, on ? NIGHT : AMBER);
        }
      }
    }
    progress(c);
    if (c->page == CHECK_ITEMS || c->page == CHECK_TRADES) items(c);
    else if (c->page == CHECK_DOORS) doors(c);
    else if (c->page == CHECK_HINTS) { if (hint_shop(c)) tapped = CHECK_BUY; hints(c); }
    else dungeons(c);
    if (c->note[0]) words(c->note, 12.5f, FONT_TEXT, SOFT, false);
  }
  return tapped;
}

// --- the world inventory ----------------------------------------------------------------------------

bool gui_world_strip(bool seasons, const char *keys, bool beside, const GuiFrame *f) {
  const World *g = &worlds[seasons];
  gui_theme_hub(&theme);
  float px = f->game.h / 144;           // a pixel of the game
  gui_begin(px / 1.5f);
  Clay_ElementId id = CLAY_ID("WorldStrip");
  bool tapped = gui_tapped(id);
  if (beside) {
    float side = (f->game.w - 160 * px) / 2;
    CLAY({.floating = {.attachTo = CLAY_ATTACH_TO_ROOT, .offset = {f->game.x + f->game.w - side, f->game.y + 15 * px}}, .layout = {.sizing = {CLAY_SIZING_FIXED(side), CLAY_SIZING_FIXED(10 * px)}, .childAlignment = {.x = CLAY_ALIGN_X_CENTER, .y = CLAY_ALIGN_Y_CENTER}}})
      CLAY({.id = id, .layout = {.sizing = {.height = CLAY_SIZING_FIXED(10 * px)}, .padding = {gui_px(5), gui_px(5), 0, 0}, .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}},
            .backgroundColor = gui_rgb(NIGHT), .cornerRadius = corner(8), .border = edge(g->accent, 255, 1)})
        text(seasons ? "Holodrum" : "Labrynna", 8.5f, FONT_BOLD, g->accent);
    return tapped;
  }
  // over the frame between the bag and the line of text under it
  CLAY({.floating = {.attachTo = CLAY_ATTACH_TO_ROOT, .offset = {f->game.x, f->game.y + 112 * px}}, .layout = {.sizing = {CLAY_SIZING_FIXED(f->game.w), CLAY_SIZING_FIXED(11 * px)}, .childAlignment = {.x = CLAY_ALIGN_X_CENTER, .y = CLAY_ALIGN_Y_CENTER}}})
    CLAY({.id = id, .layout = {.sizing = {.height = CLAY_SIZING_FIXED(11 * px)}, .padding = {gui_px(9), gui_px(9), 0, 0}, .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}},
          .backgroundColor = gui_rgb(NIGHT), .cornerRadius = corner(8), .border = edge(g->accent, 255, 1)})
      text(gui_str(TR("[%s] Welt-Inventar: %s", "[%s] World inventory: %s"), keys, seasons ? "Holodrum" : "Labrynna").chars, 9.5f, FONT_BOLD, g->accent);
  return tapped;
}
