#pragma once
// The menu screens, one file each in src/gui (built from src/gui/widgets.h). Each begins a gui
// frame at the scale that fits it and declares its elements; the caller may add the toast or the
// wait and then ends the frame (gui_end draws it). Keys and buttons still go through the src/ui
// state machines; these return what was tapped.
#include "gui/gui.h"
#include "platform/achievements.h"
#include "game/cheats.h"
#include "ui/home.h"
#include "ui/menu.h"
#include "ui/settings.h"
#include "ui/controls.h"
#include "ui/syncui.h"
#include "ui/touch.h"
#include "mods/mods.h"

// The pages of the hub, the setup and the tracker speak German or English, as the game does.
extern bool menu_english;
#define TR(german, english) (menu_english ? (english) : (german))

typedef struct {
  SDL_FRect game;               // the game picture on the screen, render pixels
  SDL_FRect safe;               // the part of the screen clear of notches and system bars
  float w, h;                   // the whole screen
  bool hints;                   // keyboard hints ("Enter select   Esc back"); off on touch screens
  const char *ok_key, *back_key; // what the hints call accept and back ("Enter"/"Esc", "A"/"B", "Cross"/"Circle"); NULL = keyboard names
} GuiFrame;

#define GUI_NONE (-1)
#define GUI_BACK (-2)
#define GUI_UPDATE (-3)

// The pause menu over the dimmed game, inside the game picture. Returns the PauseItem tapped.
int gui_pause(PauseMenu *m, const GuiTheme *t, const GuiFrame *f);
int gui_cheats(int *sel, const CheatRow *rows, bool tunes, const GuiTheme *t, const GuiFrame *f);
enum { ERROR_ISSUE, ERROR_COPY, ERROR_BACK, ERROR_ACTIONS };
// A stopped game's report actions. The page stays open after copying or opening GitHub.
// issue: there is a place on the web to tell it.
int gui_error(int *sel, bool issue, bool has_log, const GuiTheme *t, const GuiFrame *f);
// The slot list, full screen: the slot tapped, GUI_BACK, or GUI_NONE. stamp changes when the
// thumbnails do.
int gui_slots(SlotsMenu *m, const GuiTheme *t, const GuiFrame *f, uint32_t stamp);

// A tap in a settings list: the row (or GUI_NONE) and the button it amounts to (GUI_NONE when it
// only selects the row); a tap on a volume bar sets volume (1..10) instead.
typedef struct { int row; UiButton button; int volume; } GuiSettingsTap;

// The settings page from the pause menu. Returns true when Back was tapped.
bool gui_settings(SettingsMenu *m, const Settings *s, const char *sync_label, const GuiTheme *t, const GuiFrame *f, GuiSettingsTap *tap);
// The main menu (with the settings list on its settings tab). A tap moves the selection (or changes
// tab) and returns the button it amounts to (UI_ACCEPT, UI_BACK), GUI_UPDATE for the newer release's
// notice (s->update), or GUI_NONE; settings rows report in tap.
int gui_home(Home *h, const GuiTheme *t, const GuiFrame *f, SettingsMenu *sm, const Settings *s, const char *sync_label, GuiSettingsTap *tap);
// Key and pad bindings. A row tap returns the row; *page is set to the tab tapped (0 keyboard,
// 1 gamepad) or -1. GUI_BACK for Back.
int gui_controls(ControlsMenu *m, const Bindings *b, const char *(*key_name)(int), const char *(*pad_name)(int), const GuiTheme *t,
                 const GuiFrame *f, int *page);
// The save sync page: the row tapped, or GUI_BACK. *reveal toggles when the masked code is tapped.
int gui_sync(SyncMenu *m, const GuiTheme *t, const GuiFrame *f, bool *reveal);
#define GUI_CONNECT 100
// Entering a sync code: the digit tapped (0..15), GUI_CONNECT, or GUI_BACK.
int gui_code(CodeEntry *e, const GuiTheme *t, const GuiFrame *f);
// A save changed on two devices: the side tapped (0 here, 1 the other), or GUI_BACK (decide later).
int gui_conflict(ConflictView *v, const GuiTheme *t, const GuiFrame *f);
// The message near the bottom of the game picture; true when its Undo was tapped.
bool gui_toast(const char *msg, const char *action, SDL_Texture *badge, const GuiTheme *t, const GuiFrame *f);
// Somebody new can be chosen: his picture and two lines over the top of the game picture. since: milliseconds it has been there, of all.
void gui_unlocked(const char *title, const char *says, SDL_Texture *face, uint64_t since, uint64_t all, const GuiTheme *t, const GuiFrame *f);
// Something the player has to wait for (a sync), over everything: a dimmed screen, the message,
// and three squares lit in turn by ticks (milliseconds). Taps and hover don't reach what is under it.
void gui_wait(const char *msg, uint64_t ticks, const GuiTheme *t, const GuiFrame *f);
// The touch controls where the layout puts them (src/gui/pad.c), drawn at once; held actions lit.
void gui_pad(const TouchLayout *l, uint32_t held, const GuiTheme *t);
// "Today 14:02:37", "Yesterday 09:15:12", "Tue 21:40:05", "Sep 26 21:40".
void gui_when(int64_t time, int64_t now, char *out, size_t size);

// Official mod catalogue; returns the tapped entry, Back, or None.
int gui_mods(const ModInfo *official, const bool *enabled, int selected, bool playing, const ModInstalled *installed, int installed_count, const char *status, const GuiTheme *t, const GuiFrame *f);

// The start hub, and multiplayer and the randomizer (F6): what the page says and its rows; entering shows the code, name
// or seed being typed.
#define MULTI_ROWS 128
// The letters to pick from without a keyboard, in rows of KEY_COLUMNS; the last one takes a letter back.
#define KEY_COLUMNS 10
#define KEYS 40
extern const char gui_keys[KEYS + 1];
#define GUI_KEY 100              // a tap on letter i: GUI_KEY + i
#define GUI_CHOICE 1000          // a tap on choice k of row i: GUI_CHOICE + i * MULTI_CHOICES + k
#define MULTI_CHOICES 6
#define GUI_LANGUAGE 900         // the switch at the top right: + 0 German, + 1 English
typedef enum { ROW_BUTTON, ROW_TOGGLE, ROW_CHOICE, ROW_PRESETS, ROW_CODE, ROW_TABS } MultiplayerRowKind;       // presets: choice marked is only applied when picked
typedef struct {
  const char *label;
  char value[64];
  bool enabled;
  MultiplayerRowKind kind;
  bool on;                      // a switch
  bool done;                    // what it is about is done: its value shines
  uint8_t dim;                  // tabs: those of which nothing counts at the moment, a bit each
  int at, marked, choices;      // the choice that holds (-1: none), and the one a preset row is at
  const char *choice[MULTI_CHOICES];
  const char *section;          // the heading over it
  int line, col;                // rows of one line stand beside each other
  bool side, strong;            // in the right column; the page's main button
  bool danger;                  // cannot be undone: red
  char sub[128];                // a second line under it, small: such a line is taller, and what is beside it narrow
} MultiplayerRow;
typedef struct { bool shown, there, me, ready; char name[24], doing[48]; SDL_Texture *face; } HubPlayer;
typedef enum { BADGE_OFF, BADGE_WAIT, BADGE_ON, BADGE_BAD } HubBadge;
typedef struct {
  int sel, rows;
  const char *title, *hint;
  MultiplayerRow row[MULTI_ROWS];
  bool entering;
  int key;                      // the letter picked, -1: a row below is
  char text[32], status[480], note[600];
  char lan_code[24], net_code[32];
  const char *net_name;         // what net_code is
  bool on_language;             // the start page: the language switch is marked, not a row
  bool dashboard, home;         // the setup in two columns; the start page
  const char *note_title;       // what the note is about
  const char *fact;             // what `places` counts, when it is not what is mixed
  char places[32], length[40];  // how much is mixed, and about how long that takes
  bool lobby;                   // who is there is shown
  HubPlayer player[3];
  HubBadge badge;
  const char *badge_text;
  bool rom[2];                  // Ages, Seasons
  const char *version;
  SDL_Texture *hero;            // a character is looked at: his picture, who he is, and whether he is open or what opens him
  const char *hero_name;
  char hero_says[160];
  bool hero_locked;
  char name[24], pad[40];       // pad: "" when no controller is there
} MultiplayerMenu;
int gui_multiplayer(MultiplayerMenu *m, const GuiFrame *f);

void gui_race_clock(const char *time, const char *hash, bool done, const GuiTheme *t, const GuiFrame *f);
void gui_reward(const char *title, const char *name, const char *line, const char *hint, const char *status, const GuiTheme *t, const GuiFrame *f);         // before the podiums of the boss rush
// The boss rush was lost: what there is to tell of it, and what to do now. again: it can be begun anew here. Returns what was tapped.
enum { LOST_AGAIN, LOST_HUB, LOST_ACTIONS };
int gui_lost(int *sel, bool again, const char *why_not, const char *const lines[], int n, const GuiTheme *t, const GuiFrame *f);
void gui_race_results(const char *title, const char *const lines[], int n, const GuiTheme *t, const GuiFrame *f);

// What Link has: the main items of both worlds, the dungeons, a page for each world, and what the owls said; returns a tapped page, or Back.
#define CHECKLIST_ROWS 9
#define TRACKED 12
#define CHECKLIST_HINTS 48
enum { CHECK_ITEMS, CHECK_AGES, CHECK_SEASONS, CHECK_DOORS, CHECK_TRADES, CHECK_HINTS, CHECK_PAGES, CHECK_BUY };          // CHECK_BUY: a tap on the button that buys a hint
// trades: the things of the trading sequences, only when they are mixed
enum { DUNGEON_KEY, DUNGEON_BOSS_KEY, DUNGEON_MAP, DUNGEON_COMPASS, DUNGEON_ESSENCE, DUNGEON_THINGS };
typedef struct { const char *name; int keys, total; bool have[DUNGEON_THINGS]; SDL_Texture *icon[DUNGEON_THINGS]; } ChecklistRow;
typedef struct { const char *name; char badge[16]; bool have, waits; SDL_Texture *icon; } TrackedItem;           // waits: found, and there when Link goes to that world
typedef struct { char text[220], by[64]; bool done, open; } ChecklistHint;      // done: the thing it is about was found; open: Link can get there now
// An entrance: where it is, and once somebody went through it, what is behind and how far one is there. inside: "" while that is not known
typedef struct { const char *where; char inside[64]; int world, keys, total; bool boss_key, essence; SDL_Texture *icon[3]; } ChecklistDoor;              // icon: small key, boss key, essence
typedef struct {
  int page, rows, hints, scroll;        // scroll: the hint to be seen
  bool there;                   // the page's world has a save file
  bool run;                     // a randomizer is played
  ChecklistRow row[CHECKLIST_ROWS];
  TrackedItem item[2][TRACKED];
  ChecklistHint hint[CHECKLIST_HINTS];
  ChecklistDoor door[2][8];     // by world
  int known;                    // how many of them
  int found[2], all[2];         // checks, by world
  char note[260], goal[100];    // goal: the essences the finale takes
  bool goal_met, trades, doors;
  bool sells, sure;             // the hints page: one can be bought; the button was pressed once
  const char *offer, *offer_note;               // what the button says, and beside it why not, or what Link has
} Checklist;
int gui_checklist(const Checklist *c, const GuiFrame *f);

// The line over the game's own item menu that says whose things it shows and how to get to the other world's. True when tapped.
bool gui_world_strip(bool seasons, const char *keys, bool beside, const GuiFrame *f);           // beside: only the name of the world, over its things to the right of the menu

typedef struct {
  RaInput input;
  int sel, tap;
  bool account;
  SDL_Renderer *renderer;
} AchievementMenu;
int gui_achievements(AchievementMenu *m, const GuiTheme *t, const GuiFrame *f);
