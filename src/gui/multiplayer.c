// The tracker (Pause > Items & Checkliste): what Link has of the things that matter, the dungeons, and the owls' hints; and the
// world inventory, the other world's things in the same tiles.
#include "gui/widgets.h"
#include "gui/look.h"
#include <math.h>

// On wood and on the page: LIGHT and SOFT; on parchment: INK and SEPIA. A world has a colour for each of the two.
static const UiColor LIGHT = {0xfb, 0xf1, 0xd4}, SOFT = {0xd6, 0xc4, 0x98}, SEPIA = {0x6b, 0x4a, 0x28}, STONE = {0x55, 0x4c, 0x3c}, SHUT = {0x33, 0x21, 0x13},
                     AMBER = {0xf0, 0xb0, 0x3c}, GREEN = {0x8e, 0xe0, 0x78}, MOSS = {0x2c, 0x74, 0x36}, RUST = {0x9c, 0x4a, 0x14};
typedef struct { UiColor accent, deep, board; const char *name; } World;
static const World worlds[2] = {{{0x8f, 0xd2, 0xff}, {0x1c, 0x5a, 0x94}, {0x1c, 0x34, 0x44}, "Oracle of Ages"}, {{0xff, 0xb5, 0x5c}, {0xa4, 0x46, 0x12}, {0x4c, 0x2a, 0x16}, "Oracle of Seasons"}};
static GuiTheme theme;

static void text(const char *s, float points, int font, UiColor c) {
  CLAY_TEXT(gui_str("%s", s), CLAY_TEXT_CONFIG({.textColor = gui_rgb(c), .fontId = (uint16_t)font, .fontSize = gui_px(points), .wrapMode = CLAY_TEXT_WRAP_NONE}));
}
static void words(const char *s, float points, int font, UiColor c, bool centred) {
  CLAY_TEXT(gui_str("%s", s), CLAY_TEXT_CONFIG({.textColor = gui_rgb(c), .fontId = (uint16_t)font, .fontSize = gui_px(points), .lineHeight = gui_px(points * 1.25f), .wrapMode = CLAY_TEXT_WRAP_WORDS,
                                                .textAlignment = centred ? CLAY_TEXT_ALIGN_CENTER : CLAY_TEXT_ALIGN_LEFT}));
}

// One or two colours in a golden frame; gems: one at each end.
static void bar(float height, float first, UiColor a, float second, UiColor b, bool gems) {
  uint16_t p = (uint16_t)(2 * gui_look_pixel()), side = (uint16_t)(gems ? 7 * gui_look_pixel() : p);
  CLAY({.layout = {.sizing = {CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED((float)(gui_px(height) > 3 * p ? gui_px(height) : 3 * p))}, .padding = {side, side, p, p}}, .backgroundColor = gui_rgb(GOLD), .userData = gui_look(LOOK_BAR, GOLD, gems)}) {
    if (first > 0) CLAY({.layout = {.sizing = {CLAY_SIZING_PERCENT(first), CLAY_SIZING_GROW(0)}}, .backgroundColor = gui_rgb(a), .userData = gui_look(LOOK_FILL, GOLD, false)}) {}
    if (second > 0) CLAY({.layout = {.sizing = {CLAY_SIZING_PERCENT(second), CLAY_SIZING_GROW(0)}}, .backgroundColor = gui_rgb(b), .userData = gui_look(LOOK_FILL, GOLD, false)}) {}
  }
}

static void badge(const char *s, UiColor back, UiColor ink) {
  CLAY({.layout = {.sizing = {.height = CLAY_SIZING_FIXED(gui_px(21))}, .padding = {gui_px(7), gui_px(7), 0, 0}, .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}}, .backgroundColor = gui_rgb(back), .userData = gui_look(LOOK_PLAQUE, GOLD, false)})
    text(s, 12, FONT_BOLD, ink);
}

// A framed board over whatever is behind, with a title, what goes back, and tabs. begin/end by the macro below.
static Clay_ElementDeclaration page(const GuiFrame *f, float w, float h) {
  return (Clay_ElementDeclaration){.id = CLAY_ID("Glass"), .layout = {.sizing = {CLAY_SIZING_FIXED(fminf(f->safe.w - 2 * gui_px(8), gui_px(w))), CLAY_SIZING_FIXED(fminf(f->safe.h - 2 * gui_px(8), gui_px(h)))},
            .padding = {gui_px(22), gui_px(22), gui_px(15), gui_px(18)}, .childGap = gui_px(8), .layoutDirection = CLAY_TOP_TO_BOTTOM},
          .backgroundColor = gui_rgb(theme.ink), .userData = gui_look(LOOK_PANEL, GOLD, false)};
}
static Clay_ElementDeclaration screen(const GuiFrame *f) {
  return (Clay_ElementDeclaration){.id = CLAY_ID("Page"), .layout = {.sizing = {CLAY_SIZING_FIXED(f->w), CLAY_SIZING_FIXED(f->h)}, .childAlignment = {.x = CLAY_ALIGN_X_CENTER, .y = CLAY_ALIGN_Y_CENTER}}};
}
static bool back_button(void) {
  Clay_ElementId back = CLAY_ID("Back");
  bool tapped = gui_tapped(back);
  CLAY({.id = back, .layout = {.sizing = {.height = CLAY_SIZING_FIXED(gui_px(32))}, .padding = {gui_px(12), gui_px(14), 0, 0}, .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}},
        .backgroundColor = gui_rgb(STONE), .userData = gui_look(LOOK_PLAQUE, GOLD, Clay_PointerOver(back) && gui_mouse_hovering())}) text(TR("< Zurück", "< Back"), 13, FONT_BOLD, LIGHT);
  return tapped;
}

static float part_of(int found, int all) { return all ? (float)found / (float)all : 0; }

static void progress(const Checklist *c) {
  int found = c->found[0] + c->found[1], all = c->all[0] + c->all[1];
  CLAY({.layout = {.sizing = {CLAY_SIZING_GROW(0)}, .childGap = gui_px(5), .layoutDirection = CLAY_TOP_TO_BOTTOM}}) {
    CLAY({.layout = {.sizing = {CLAY_SIZING_GROW(0)}, .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}, .childGap = gui_px(10)}}) {
      text(gui_str(TR("Fortschritt: %d / %d Fundorte", "Progress: %d / %d checks"), found, all).chars, 18, FONT_TITLE, LIGHT);
      spacer();
      text(gui_str("%d %%", all ? found * 100 / all : 0).chars, 18, FONT_BOLD, GREEN);
    }
    bar(16, part_of(c->found[0], all), (UiColor){0x3f, 0x9c, 0xe0}, part_of(c->found[1], all), (UiColor){0xe8, 0x86, 0x2e}, true);
    if (c->goal[0]) text(c->goal, 14, FONT_BOLD, c->goal_met ? GREEN : AMBER);
  }
}

// A thing with its picture, its name, and in the corner how good it is.
static void tile(Clay_ElementId id, const World *w, const char *name, const char *mark, SDL_Texture *icon, bool have, bool waits, bool selected, float height) {
  bool lit = have || waits;
  CLAY({.id = id, .layout = {.sizing = {CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(gui_px(height))}, .padding = {gui_px(4), gui_px(4), gui_px(8), gui_px(6)}, .childGap = gui_px(5), .layoutDirection = CLAY_TOP_TO_BOTTOM,
                             .childAlignment = {.x = CLAY_ALIGN_X_CENTER, .y = CLAY_ALIGN_Y_CENTER}},
        .backgroundColor = gui_rgb(lit ? PAPER : SHUT), .userData = gui_look(lit ? LOOK_PAPER : LOOK_WOOD, have ? GOLD : waits ? AMBER : GOLD_DARK, selected)}) {
    float s = height - 56;
    CLAY({.layout = {.sizing = {CLAY_SIZING_FIXED(gui_px(s)), CLAY_SIZING_FIXED(gui_px(s))}}, .image = {.imageData = icon}, .backgroundColor = icon ? gui_clear() : gui_rgba(GOLD_DARK, 90)}) {}
    CLAY({.layout = {.sizing = {CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(gui_px(32))}, .childAlignment = {.x = CLAY_ALIGN_X_CENTER, .y = CLAY_ALIGN_Y_CENTER}}}) words(name, 11.5f, FONT_BOLD, lit ? INK : SOFT, true);
    if (mark[0]) CLAY({.floating = {.attachTo = CLAY_ATTACH_TO_PARENT, .attachPoints = {.element = CLAY_ATTACH_POINT_RIGHT_TOP, .parent = CLAY_ATTACH_POINT_RIGHT_TOP}, .offset = {-gui_px(5), gui_px(5)}, .pointerCaptureMode = CLAY_POINTER_CAPTURE_MODE_PASSTHROUGH}})
      badge(mark, have ? w->deep : RUST, LIGHT);
  }
}

static void items(const Checklist *c) {
  enum { COLUMNS = 4 };
  CLAY({.layout = {.sizing = {CLAY_SIZING_GROW(0), CLAY_SIZING_GROW(0)}, .childGap = gui_px(14)}}) {
    for (int g = 0; g < 2; g++) CLAY({.layout = {.sizing = {CLAY_SIZING_PERCENT(0.5f), CLAY_SIZING_GROW(0)}, .padding = CLAY_PADDING_ALL(gui_px(10)), .childGap = gui_px(8), .layoutDirection = CLAY_TOP_TO_BOTTOM},
                                      .backgroundColor = gui_rgb(worlds[g].board), .userData = gui_look(LOOK_WOOD, GOLD, false)}) {
      CLAY({.layout = {.sizing = {CLAY_SIZING_GROW(0)}, .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}}}) {
        text(worlds[g].name, 19, FONT_TITLE, worlds[g].accent);
        spacer();
        text(gui_str("%d / %d", c->found[g], c->all[g]).chars, 14, FONT_BOLD, LIGHT);
      }
      bar(8, part_of(c->found[g], c->all[g]), worlds[g].accent, 0, LIGHT, false);
      for (int row = 0; row < TRACKED / COLUMNS; row++) CLAY({.layout = {.sizing = {CLAY_SIZING_GROW(0)}, .childGap = gui_px(8)}}) {
        for (int k = 0; k < COLUMNS; k++) {
          int i = row * COLUMNS + k;
          const TrackedItem *q = &c->item[g][i];
          CLAY({.layout = {.sizing = {CLAY_SIZING_PERCENT(1.0f / COLUMNS)}}}) tile(CLAY_IDI("Tracked", g * TRACKED + i), &worlds[g], q->name, q->badge, q->icon, q->have, q->waits, false, 116);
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
      CLAY({.layout = {.sizing = {CLAY_SIZING_PERCENT(0.22f)}}}) text("Dungeon", 15, FONT_TITLE, w->accent);
      for (int k = 0; k < DUNGEON_THINGS; k++) CLAY({.layout = {.sizing = {CLAY_SIZING_PERCENT(0.156f)}, .childAlignment = {.x = CLAY_ALIGN_X_CENTER}}}) text(heads[menu_english][k], 15, FONT_TITLE, w->accent);
    }
    for (int i = 0; i < c->rows; i++) {
      const ChecklistRow *r = &c->row[i];
      bool done = r->have[DUNGEON_ESSENCE];
      CLAY({.layout = {.sizing = {CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(gui_px(40))}, .padding = {gui_px(14), gui_px(14), 0, 0}, .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}},
            .backgroundColor = gui_rgb(done ? PAPER : OAK), .userData = gui_look(done ? LOOK_PAPER : LOOK_WOOD, done ? GOLD : GOLD_DARK, false)}) {
        CLAY({.layout = {.sizing = {CLAY_SIZING_PERCENT(0.22f)}}}) text(r->name, 16, FONT_BOLD, done ? INK : LIGHT);
        for (int k = 0; k < DUNGEON_THINGS; k++) CLAY({.layout = {.sizing = {CLAY_SIZING_PERCENT(0.156f)}, .childGap = gui_px(6), .childAlignment = {.x = CLAY_ALIGN_X_CENTER, .y = CLAY_ALIGN_Y_CENTER}}}) {
          if (r->icon[k]) CLAY({.layout = {.sizing = {CLAY_SIZING_FIXED(gui_px(32)), CLAY_SIZING_FIXED(gui_px(32))}}, .image = {.imageData = r->icon[k]}}) {}
          else text(r->have[k] ? "[x]" : "[ ]", 14, FONT_BOLD, done ? r->have[k] ? w->deep : SEPIA : r->have[k] ? w->accent : SOFT);
          if (k == DUNGEON_KEY) text(gui_str("%d/%d", r->keys, r->total).chars, 15, FONT_BOLD, done ? r->keys ? INK : SEPIA : r->keys ? LIGHT : SOFT);
        }
      }
    }
  }
}

static void doors(const Checklist *c) {
  CLAY({.layout = {.sizing = {CLAY_SIZING_GROW(0), CLAY_SIZING_GROW(0)}, .childGap = gui_px(14)}}) {
    for (int g = 0; g < 2; g++) CLAY({.layout = {.sizing = {CLAY_SIZING_PERCENT(0.5f), CLAY_SIZING_GROW(0)}, .padding = {gui_px(10), gui_px(10), gui_px(7), gui_px(9)}, .childGap = gui_px(4), .layoutDirection = CLAY_TOP_TO_BOTTOM},
                                      .backgroundColor = gui_rgb(worlds[g].board), .userData = gui_look(LOOK_WOOD, GOLD, false)}) {
      text(gui_str(TR("Eingänge in %s", "Entrances in %s"), g ? "Holodrum (Seasons)" : "Labrynna (Ages)").chars, 17, FONT_TITLE, worlds[g].accent);
      for (int d = 0; d < 8; d++) {
        const ChecklistDoor *r = &c->door[g][d];
        bool known = r->inside[0] != 0;
        CLAY({.layout = {.sizing = {CLAY_SIZING_GROW(0), CLAY_SIZING_GROW(0)}, .padding = {gui_px(10), gui_px(8), 0, 0}, .childGap = gui_px(4), .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}},
              .backgroundColor = gui_rgb(known ? PAPER : SHUT), .userData = gui_look(known ? LOOK_PAPER : LOOK_WOOD, known ? GOLD : GOLD_DARK, false)}) {
          CLAY({.layout = {.sizing = {CLAY_SIZING_GROW(0)}, .layoutDirection = CLAY_TOP_TO_BOTTOM}}) {
            text(gui_str("%s D%d", r->where, d + 1).chars, 11.5f, FONT_TEXT, known ? SEPIA : SOFT);
            text(gui_str("\xc2\xbb %s", known ? r->inside : "???").chars, 13, FONT_BOLD, known ? worlds[r->world].deep : SOFT);
          }
          if (known) for (int k = 0; k < 3; k++) {
            if (r->icon[k]) CLAY({.layout = {.sizing = {CLAY_SIZING_FIXED(gui_px(20)), CLAY_SIZING_FIXED(gui_px(20))}}, .image = {.imageData = r->icon[k]}}) {}
            if (!k) text(gui_str("%d/%d", r->keys, r->total).chars, 13, FONT_BOLD, r->keys ? INK : SEPIA);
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
  CLAY({.layout = {.sizing = {CLAY_SIZING_GROW(0)}, .childGap = gui_px(14), .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}}}) {
    CLAY({.id = id, .layout = {.sizing = {.height = CLAY_SIZING_FIXED(gui_px(40))}, .padding = {gui_px(18), gui_px(18), 0, 0}, .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}},
          .backgroundColor = gui_rgb(!c->sells ? STONE : c->sure ? RUST : MOSS), .userData = gui_look(LOOK_PLAQUE, c->sells ? GOLD : GOLD_DARK, over || (c->sells && c->sure))}) text(c->offer, 17, FONT_TITLE, c->sells ? LIGHT : SOFT);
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
            .backgroundColor = gui_rgb(h->done ? OAK : PAPER), .userData = gui_look(h->done ? LOOK_WOOD : LOOK_PAPER, h->done ? GOLD_DARK : GOLD, false)}) {
        CLAY({.layout = {.sizing = {CLAY_SIZING_GROW(0)}, .childGap = gui_px(3), .layoutDirection = CLAY_TOP_TO_BOTTOM}}) {
          words(h->text, 15, h->done ? FONT_TEXT : FONT_BOLD, h->done ? SOFT : INK, false);
          text(h->by, 12.5f, FONT_TEXT, h->done ? SOFT : SEPIA);
        }
        badge(h->done ? TR("gefunden", "found") : h->open ? TR("erreichbar", "in reach") : TR("später", "later"), h->done ? MOSS : h->open ? RUST : STONE, LIGHT);
      }
    }
  }
  keep_visible(CLAY_ID("Hints"), CLAY_IDI("Hint", c->scroll));
}

int gui_checklist(const Checklist *c, const GuiFrame *f) {
  static const char *const pages[2][CHECK_PAGES] = {{"Items", "Dungeons Ages", "Dungeons Seasons", "Eingänge", "Tausch", "Hinweise"}, {"Items", "Dungeons Ages", "Dungeons Seasons", "Entrances", "Trades", "Hints"}};
  gui_theme_hub(&theme);
  gui_set_hub(true);
  gui_begin(fminf(f->safe.w / 900, f->safe.h / 650));
  int tapped = GUI_NONE;
  CLAY(screen(f)) CLAY(page(f, 884, 624)) {
    CLAY({.layout = {.sizing = {CLAY_SIZING_GROW(0)}, .childGap = gui_px(6), .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}}}) {
      if (back_button()) tapped = GUI_BACK;
      CLAY({.layout = {.sizing = {CLAY_SIZING_FIXED(gui_px(6)), CLAY_SIZING_FIXED(1)}}}) {}
      if (!c->trades) text(TR("Items & Checkliste", "Items & checklist"), 18, FONT_TITLE, GOLD);       // all the tabs need its room
      spacer();
      for (int i = 0; i < CHECK_PAGES; i++) {
        if ((i == CHECK_TRADES && !c->trades) || (i == CHECK_DOORS && !c->doors)) continue;
        Clay_ElementId id = CLAY_IDI("Tab", i);
        bool on = i == c->page;
        UiColor lit = i == CHECK_AGES ? worlds[0].accent : i == CHECK_SEASONS ? worlds[1].accent : GOLD;
        if (gui_tapped(id)) tapped = i;
        CLAY({.id = id, .layout = {.sizing = {.height = CLAY_SIZING_FIXED(gui_px(32))}, .padding = {gui_px(on ? 7 : 9), gui_px(9), 0, 0}, .childGap = gui_px(5), .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}},
              .backgroundColor = gui_rgb(on ? lit : STONE), .userData = gui_look(on ? LOOK_MARK : LOOK_PLAQUE, on ? GOLD_LIGHT : GOLD_DARK, !on && Clay_PointerOver(id) && gui_mouse_hovering())}) {
          if (on) CLAY({.layout = {.sizing = {CLAY_SIZING_FIXED(gui_px(13)), CLAY_SIZING_FIXED(gui_px(13))}}, .backgroundColor = gui_rgb(GOLD), .userData = gui_look(LOOK_CURSOR, GOLD, false)}) {}
          text(pages[menu_english][i], 14.5f, FONT_TITLE, on ? INK : LIGHT);
          if (i == CHECK_HINTS && c->hints) text(gui_str("%d", c->hints).chars, 13.5f, FONT_BOLD, on ? INK : AMBER);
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
            .backgroundColor = gui_rgb(OAK), .userData = gui_look(LOOK_WOOD, GOLD, false)})
        text(seasons ? "Holodrum" : "Labrynna", 8.5f, FONT_BOLD, g->accent);
    return tapped;
  }
  // over the frame between the bag and the line of text under it
  CLAY({.floating = {.attachTo = CLAY_ATTACH_TO_ROOT, .offset = {f->game.x, f->game.y + 112 * px}}, .layout = {.sizing = {CLAY_SIZING_FIXED(f->game.w), CLAY_SIZING_FIXED(11 * px)}, .childAlignment = {.x = CLAY_ALIGN_X_CENTER, .y = CLAY_ALIGN_Y_CENTER}}})
    CLAY({.id = id, .layout = {.sizing = {.height = CLAY_SIZING_FIXED(11 * px)}, .padding = {gui_px(9), gui_px(9), 0, 0}, .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}},
          .backgroundColor = gui_rgb(OAK), .userData = gui_look(LOOK_WOOD, GOLD, false)})
      text(gui_str(TR("[%s] Welt-Inventar: %s", "[%s] World inventory: %s"), keys, seasons ? "Holodrum" : "Labrynna").chars, 9.5f, FONT_BOLD, g->accent);
  return tapped;
}
