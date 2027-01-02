// The shipped app: native engine, no interpreter, no boot ROM, no ROM code. On first launch it
// takes the user's ROM (argument, or the launcher's ADD ROM dialog; loose or in a zip or gz, see
// platform/archive.c), checks its SHA1 against the known ROMs (each game's USA and European
// release), builds the cycle table from the original bytes, zeroes the code bytes and writes the
// result to the per-platform cache; later launches load the cache and never see the ROM again.
// Each ROM keeps its own folder there (ages, ages-eu, seasons, seasons-eu), saves and states
// included, and the one added last is the one its game's tab starts (active.txt). Saves are the game's own SRAM image in that
// cache; Cmd+S / Cmd+R save and load one state slot there.
//
// usage: oracles-native [ROM] [--game ages|seasons] [--file 1-3 | --state auto|1-4 | --latest] [--continue | --menu | --launcher] [--host [--players 2-3] [--port N] | --join CODE] [--cache DIR] [--frames N]
//   --host waits for others and prints the lobby code; --join CODE goes to that game (F6 does both in the app).
//   --file N boots straight into save file N, as choosing it in the launcher does.
//   With neither a ROM nor --game it opens the launcher, which asks for a ROM through its ADD ROM
//   row rather than putting a file dialog on screen before anything is drawn.
//   Without any of these the start page comes first; --menu shows it in a timed run too, --continue goes straight on
//   with what was played last, --launcher opens the launcher instead.
//   --frames N exits after N frames (tests run the app under SDL_VIDEO_DRIVER=dummy).
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include "core/gb.h"
#include "core/sha1.h"
#include "hw/render.h"
#include "platform/setup.h"
#include "platform/meeting.h"
#include "platform/archive.h"
#include "platform/achievements.h"
#include "platform/error_log.h"
#include "platform/window.h"
#include "platform/png.h"
#include "rt/fibers.h"
#include "game/game.h"
#include "game/features.h"
#include "game/loadout.h"
#include "game/coop.h"
#include "game/coop_world.h"
#include "game/portal.h"
#include "game/race.h"
#include "game/feats.h"
#include "game/music.h"
#include "game/rings.h"
#include "game/rules.h"
#include "game/rush.h"
#include "game/setup_code.h"
#include "game/stats.h"
#include "game/rando.h"
#include "game/coop_carry.h"
#include "game/coop_pvp.h"
#include "game/coop_hook.h"
#include "game/doors.h"
#include "game/coop_boss.h"
#include "game/cross_items.h"
#include "game/flutes.h"
#include "platform/runs.h"
#include "platform/world_page.h"
#include "game/coop_share.h"
#include "game/pictures.h"
#include "game/title.h"
#include "platform/log.h"
#include "game/difficulty.h"
#include "game/finale.h"
#include "game/pictures.h"
#include "game/rescue.h"
#include "game/checkpoint.h"
#include "game/story.h"
#include "game/texts.h"
#include "game/progress.h"
#include "net/net.h"
#include "net/upnp.h"
#include "wide/partner.h"
#include "wide/podium.h"
#include "wide/mapmarks.h"
#include "hooks/hooks.h"
#include "assets/assets.h"
#include "ui/launcher.h"
#include "ui/menu.h"
#include "ui/settings.h"
#include "ui/filter.h"
#include "ui/touch.h"
#include "ui/syncui.h"
#include "ui/home.h"
#include "gui/screens.h"
#include "platform/sync_client.h"
#include "platform/haptic.h"
#include "sync/http.h"
#include "sync/update.h"

#include "platform/companion.h"
#ifdef __ANDROID__
#include <jni.h>

// Insets arrive on Android's UI thread, while layout runs on the game thread.
static SDL_SpinLock picture_insets_lock;
static struct { int left, top, right, bottom; } picture_insets = {.left = -1};

JNIEXPORT void JNICALL Java_org_oracles_OraclesActivity_setPictureInsets(JNIEnv *env, jclass cls,
    jint left, jint top, jint right, jint bottom) {
  (void)env; (void)cls;
  SDL_LockSpinlock(&picture_insets_lock);
  picture_insets.left = left;
  picture_insets.top = top;
  picture_insets.right = right;
  picture_insets.bottom = bottom;
  SDL_UnlockSpinlock(&picture_insets_lock);
}

JNIEXPORT void JNICALL Java_org_oracles_OraclesActivity_controllerBack(JNIEnv *env, jclass cls, jboolean down) {
  SDL_Event ev = {0};
  ev.type = down ? SDL_EVENT_GAMEPAD_BUTTON_DOWN : SDL_EVENT_GAMEPAD_BUTTON_UP;
  ev.gbutton.button = PAD_ANDROID_BACK;
  ev.gbutton.down = down;
  SDL_PushEvent(&ev);
}

#define ON_PHONE true           // the settings show Vibration and leave out Fullscreen
#else
#include "platform/desktop_companion.h"
#define ON_PHONE false
#endif
// what the update notice downloads: this system's file in the release
#if defined(__ANDROID__)
#define RELEASE_ASSET "Oracles-android.apk"
#elif defined(_WIN32)
#define RELEASE_ASSET "Oracles-windows-x64.zip"
#elif defined(__APPLE__)
#define RELEASE_ASSET "Oracles-macOS.dmg"
#else
#define RELEASE_ASSET "Oracles-linux-x86_64.AppImage"
#endif
#include "wide/wide.h"
#include "wide/hud.h"
#include "wide/room.h"
#include "ui/labels.h"
#include "wide/npcs.h"
#include "game/heroes.h"
#include "game/rival.h"
#include "mods/mods.h"
#include "mods/picture.h"
#include <stdio.h>
#include <time.h>
#include <stdlib.h>
#include <string.h>

#define AUDIO_TARGET_BYTES (APU_SAMPLE_RATE / 10 * 4)
#define ASSETS_VERSION 1

// id: the ROM's folder in the cache. A save made on one release would not load on the other
// (the European one keeps a language and a signature in it), so each keeps its own.
static const struct { const char *sha1, *id; } known[] = {
  {"880374fb978b18af4aa529e2e32f7ffb4d7dd2f4", "ages"},
  {"ba1268290fb2b1b70505d2d7b5825fc8a4816a4b", "seasons"},
  {"9f2dff3c46406839f839a8d535353dfc1e3e8670", "ages-eu"},        // Europe (En,Fr,De,Es,It)
  {"360b9408e569ba826212eac1ebea1b09573cb48c", "seasons-eu"},     // Europe (En,Fr,De,Es,It)
};

// A ROM folder's game: "ages-eu" is Ages.
static bool is_ages(const char *id) { return !strncmp(id, "ages", 4); }

static bool write_file(const char *path, const void *data, size_t n) {
  FILE *f = fopen(path, "wb");
  if (!f) return false;
  bool ok = fwrite(data, 1, n, f) == n;
  fclose(f);
  return ok;
}

static const char *game_of(const uint8_t *rom, size_t n) {
  char hex[41];
  sha1_hex(rom, n, hex);
  for (size_t i = 0; i < sizeof known / sizeof known[0]; i++)
    if (strcmp(hex, known[i].sha1) == 0) return known[i].id;
  fprintf(stderr, "ROM sha1 %s is not Oracle of Ages or Seasons (USA or Europe)\n", hex);
  return NULL;
}

// What is wrong with a file that is none of the four, by the name in its header.
static void rom_wrong(const uint8_t *rom, size_t n, char *err, size_t size) {
  enum { TITLE = 0x134, SOLD_IN = 0x14a, SIZE = 2 * 1024 * 1024 };
  const char *is = n < 0x150 ? NULL : !memcmp(rom + TITLE, "ZELDA NAYRU", 11) ? "Oracle of Ages" : !memcmp(rom + TITLE, "ZELDA DIN", 9) ? "Oracle of Seasons" : NULL;
  if (!is) snprintf(err, size, TR("Das ist kein ROM von Oracle of Ages oder Oracle of Seasons.", "This is no ROM of Oracle of Ages or Oracle of Seasons."));
  else if (n < SIZE) snprintf(err, size, TR("Diese Datei von %s ist unvollständig. Nimm eine vollständige Kopie deines Moduls.", "This file of %s is not complete. Take a complete copy of your cartridge."), is);
  else if (!rom[SOLD_IN]) snprintf(err, size, TR("Das ist die japanische Fassung von %s. Es gehen nur USA und Europa.", "This is the Japanese version of %s. Only those of the USA and Europe work."), is);
  else snprintf(err, size, TR("Das ist %s, aber verändert oder beschädigt. Es geht nur das unveränderte ROM aus USA oder Europa.", "This is %s, but changed or damaged. Only the unchanged ROM of the USA or Europe works."), is);
}

static bool cached(const char *cache, const char *game);

// active.txt: per game, the ROM folder its tab starts ("ages ages-eu"), so adding the other
// release switches to it and leaves the first one's saves where they are.
static void active_set(const char *cache, const char *id) {
  char path[1100], ids[2][16] = {"", ""};
  snprintf(path, sizeof path, "%sactive.txt", cache);
  FILE *f = fopen(path, "r");
  if (f) {
    char a[16], b[16];
    while (fscanf(f, "%15s %15s", a, b) == 2) snprintf(ids[is_ages(a) ? 0 : 1], sizeof ids[0], "%s", b);
    fclose(f);
  }
  snprintf(ids[is_ages(id) ? 0 : 1], sizeof ids[0], "%s", id);
  if (!(f = fopen(path, "w"))) return;
  if (ids[0][0]) fprintf(f, "ages %s\n", ids[0]);
  if (ids[1][0]) fprintf(f, "seasons %s\n", ids[1]);
  fclose(f);
}

// The ROM folder a game's tab uses: the one active.txt names if it is installed, else whichever
// release is installed (the USA one first), else the USA folder (shown as not installed).
static const char *rom_id(const char *cache, int ages) {
  static char out[2][16];
  const char *us = ages ? "ages" : "seasons", *eu = ages ? "ages-eu" : "seasons-eu";
  char path[1100], a[16], b[16];
  snprintf(path, sizeof path, "%sactive.txt", cache);
  FILE *f = fopen(path, "r");
  char *o = out[ages ? 0 : 1];
  o[0] = 0;
  if (f) {
    while (fscanf(f, "%15s %15s", a, b) == 2)
      if (!strcmp(a, ages ? "ages" : "seasons") && (!strcmp(b, us) || !strcmp(b, eu)) && cached(cache, b)) snprintf(o, 16, "%s", b);
    fclose(f);
  }
  if (!o[0]) snprintf(o, 16, "%s", cached(cache, us) || !cached(cache, eu) ? us : eu);
  return o;
}

// The cache holds, per game, the ROM image with its code bytes zeroed, the cycle table built
// from the original bytes, and a manifest naming both.
// `err` takes a short reason the status line can show, since the player picking a file in the app
// never sees stderr.
static bool extract(const char *rom_path, const char *cache, char *game_out, char *err, size_t err_size) {
  size_t n, raw_n;
  // Read through SDL, not stdio: on Android the picker returns a content:// URI, which only
  // SDL_IOFromFile can open -- the app asks for no storage permission and has no path to open.
  uint8_t *raw = SDL_LoadFile(rom_path, &raw_n);
  if (!raw) {
    snprintf(err, err_size, TR("Die Datei lässt sich nicht lesen.", "The file cannot be read."));
    fprintf(stderr, "cannot read %s: %s\n", rom_path, SDL_GetError());
    return false;
  }
  uint8_t *rom = archive_rom_from_memory(raw, raw_n, &n, err, err_size);
  SDL_free(raw);
  if (!rom) {
    fprintf(stderr, "cannot read %s: %s\n", rom_path, *err ? err : "unreadable");
    snprintf(err, err_size, TR("In dieser Datei ist kein lesbares ROM. Entpacke das Archiv und wähle die .gbc-Datei aus.", "There is no readable ROM in this file. Unpack the archive and choose the .gbc file."));
    return false;
  }
  const char *game = game_of(rom, n);
  if (!game) { rom_wrong(rom, n, err, err_size); free(rom); return false; }
  char hex[41];
  sha1_hex(rom, n, hex);
  char hash[33] = "";
  ra_hash(hash, rom, n);
  uint8_t *tab = cyctab_alloc(rom, n);
  size_t zeroed = assets_zero_code(rom, n);
  char dir[1024], path[1200];
  snprintf(dir, sizeof dir, "%s%s", cache, game);
  SDL_CreateDirectory(dir);
  snprintf(path, sizeof path, "%s/rom.bin", dir);
  bool ok = write_file(path, rom, n);
  snprintf(path, sizeof path, "%s/cyctab.bin", dir);
  ok = ok && write_file(path, tab, n);
  char manifest[512];
  snprintf(manifest, sizeof manifest, "oracles-assets %d\ngame %s\nregion %s\nrom_sha1 %s\nsize %zu\ncode_bytes_zeroed %zu\nra_hash %s\n", ASSETS_VERSION, is_ages(game) ? "ages" : "seasons", strchr(game, '-') ? "eu" : "us", hex, n, zeroed, hash);
  snprintf(path, sizeof path, "%s/manifest.txt", dir);
  ok = ok && write_file(path, manifest, strlen(manifest));
  if (ok) fprintf(stderr, "extracted %s: %zu code bytes zeroed, cache %s\n", game, zeroed, dir);
  else { fprintf(stderr, "cannot write the cache in %s\n", dir); snprintf(err, err_size, TR("Das ROM lässt sich nicht speichern. Ist die Festplatte voll oder der Datenordner schreibgeschützt?", "The ROM cannot be stored. Is the disk full, or the data folder read-only?")); }
  strcpy(game_out, game);
  free(rom); free(tab);
  if (ok) active_set(cache, game);
  return ok;
}

static bool cached(const char *cache, const char *game) {
  char path[1200];
  snprintf(path, sizeof path, "%s%s/manifest.txt", cache, game);
  FILE *f = fopen(path, "r");
  if (!f) return false;
  int version = 0;
  bool ok = fscanf(f, "oracles-assets %d", &version) == 1 && version == ASSETS_VERSION;
  fclose(f);
  // a folder that lost its ROM counts as one without
  SDL_PathInfo rom, tab;
  snprintf(path, sizeof path, "%s%s/rom.bin", cache, game);
  ok = ok && SDL_GetPathInfo(path, &rom) && rom.size > 0;
  snprintf(path, sizeof path, "%s%s/cyctab.bin", cache, game);
  return ok && SDL_GetPathInfo(path, &tab) && tab.size == rom.size;
}

static Settings settings;
static char app_cache[1024];
static char error_report[ERROR_LOG_SIZE];

static void error_log_refresh(void) {
  settings.error_log = error_log_read(app_cache, error_report);
}


// The device that sent the last input decides what the screen calls the buttons (touch_on covers
// touch), and the last pad's type what Auto means.
static bool touch_on, pad_last;
static PadStyle pad_seen = STYLE_AUTO;

static PadStyle style_of_pad(SDL_JoystickID id) {
  switch (SDL_GetGamepadTypeForID(id)) {
  case SDL_GAMEPAD_TYPE_PS3: case SDL_GAMEPAD_TYPE_PS4: case SDL_GAMEPAD_TYPE_PS5: return STYLE_PLAYSTATION;
  case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO: case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_LEFT:
  case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT: case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR: return STYLE_NINTENDO;
  default: return STYLE_XBOX;
  }
}
static InputDevice input_device(void) { return touch_on ? DEVICE_TOUCH : pad_last ? DEVICE_PAD : DEVICE_KEYBOARD; }
static PadStyle pad_style(void) { return pad_style_resolve(settings.pad_style, pad_seen); }

static uint8_t joy_of(Action a) {
  static const uint8_t bits[ACTIONS] = {JOY_UP, JOY_DOWN, JOY_LEFT, JOY_RIGHT, JOY_A, JOY_B, JOY_START, JOY_SELECT, 0, 0, 0, 0, 0, 0, 0};
  return a < ACTIONS ? bits[a] : 0;
}
static uint32_t action_bit(Action a) { return a < ACTIONS ? 1u << a : 0; }

static const char *key_name(int sc) {
  static char buf[32];
  snprintf(buf, sizeof buf, "%s", SDL_GetScancodeName((SDL_Scancode)sc));
  for (char *p = buf; *p; p++) *p = (char)SDL_toupper(*p);
  return *buf ? buf : "?";
}
static const char *pad_name(int button) {
  static char buf[32];
  const char *styled = pad_style_name(pad_style(), button);
  if (styled) return styled;
  if (button == PAD_RIGHT_TRIGGER) return "RT";
  if (button == PAD_LEFT_TRIGGER) return "LT";
  const char *s = SDL_GetGamepadStringForButton((SDL_GamepadButton)button);
  snprintf(buf, sizeof buf, "%s", s ? s : "?");
  for (char *p = buf; *p; p++) *p = (char)SDL_toupper(*p);
  return buf;
}

static uint8_t live_joy, slot_joy[4], stick_pressed;
static TapLatch taps;
// VBlank latches the button before the game dispatches it on the next frame.
static uint8_t item_frames[4], item_released;
static int axis_down = NO_BINDING;
static void show_status(const char *msg);
// Who was opened just now, over the picture for a while.
enum { UNLOCK_MS = 6500 };
static struct { int hero, language; uint64_t since, until; } unlocked;
static void unlock_banner(const GuiFrame *f);
static const RivalLook *rival_now;      // the hero as the last enemy
static uint32_t axis_releases; // action bits; disconnect can release more than one axis
static bool input_off;          // Link is on his way to the other world
static uint8_t live_input(void *ctx, uint64_t frame) { (void)ctx; (void)frame; return input_off ? 0 : coop_pvp_joy(coop_carry_joy(rush_joy(rules_joy(live_joy) | slot_joy[0] | slot_joy[1] | slot_joy[2] | slot_joy[3]))); }

static void release_item_buttons(GB *gb) {
  memset(item_frames, 0, sizeof item_frames);
  item_released = 0;
  for (int slot = 0; slot < 4; slot++) features_slot_release(gb, slot);
  memset(slot_joy, 0, sizeof slot_joy);
}

// ---- what is held down right now, on every device ----

// Every loop's events pass here, the menus' too, so nothing that was let go while a menu was open stays held. Before each frame it is
// checked against what SDL says of the devices themselves (held_check).
#define PADS 8
typedef struct { bool used; SDL_JoystickID id; uint32_t buttons; int axis[SDL_GAMEPAD_AXIS_COUNT]; } PadHeld;   // axis: the PAD_ button it is pushed to, 0 none
static PadHeld pads[PADS];
static bool key_held[SDL_SCANCODE_COUNT];
static enum { FROM_KEYS, FROM_PADS } walk_from;          // the device that a direction was last pressed on
static uint32_t touch_held;

// Test hook: the keys and buttons of ORACLES_TEST_KEYS are events only, no device holds them.
static bool held_faked(void) {
  static int is = -1;
  if (is < 0) is = SDL_getenv("ORACLES_TEST_KEYS") != NULL;
  return is;
}

static const struct { int negative, positive; } axis_buttons[SDL_GAMEPAD_AXIS_COUNT] = {
  [SDL_GAMEPAD_AXIS_LEFTX] = {PAD_LS_LEFT, PAD_LS_RIGHT},
  [SDL_GAMEPAD_AXIS_LEFTY] = {PAD_LS_UP, PAD_LS_DOWN},
  [SDL_GAMEPAD_AXIS_RIGHTX] = {PAD_RS_LEFT, PAD_RS_RIGHT},
  [SDL_GAMEPAD_AXIS_RIGHTY] = {PAD_RS_UP, PAD_RS_DOWN},
  [SDL_GAMEPAD_AXIS_LEFT_TRIGGER] = {NO_BINDING, PAD_LEFT_TRIGGER},
  [SDL_GAMEPAD_AXIS_RIGHT_TRIGGER] = {NO_BINDING, PAD_RIGHT_TRIGGER},
};
// The dead zone, with a gap between pushed and let go, so a stick at its edge does not flutter.
static int axis_pushed(int axis, int value, int was) {
  int next = pad_axis_button(value, axis_buttons[axis].negative, axis_buttons[axis].positive, was ? was : NO_BINDING);
  return next == NO_BINDING ? 0 : next;
}

static PadHeld *pad_of(SDL_JoystickID id, bool add) {
  PadHeld *unused = NULL;
  for (int i = 0; i < PADS; i++) {
    if (pads[i].used && pads[i].id == id) return &pads[i];
    if (!pads[i].used && !unused) unused = &pads[i];
  }
  if (!add || !unused) return NULL;
  *unused = (PadHeld){.used = true, .id = id};
  return unused;
}

static const uint8_t stick_moves[] = {JOY_LEFT, JOY_RIGHT, JOY_UP, JOY_DOWN};          // from PAD_LS_LEFT on
static uint32_t dir_actions(uint8_t joy) { return (joy & JOY_UP ? 1u << ACT_UP : 0) | (joy & JOY_DOWN ? 1u << ACT_DOWN : 0) | (joy & JOY_LEFT ? 1u << ACT_LEFT : 0) | (joy & JOY_RIGHT ? 1u << ACT_RIGHT : 0); }

static uint32_t keys_actions(void) {
  uint32_t a = 0;
  for (int k = 0; k < SDL_SCANCODE_COUNT; k++) if (key_held[k]) a |= action_bit(bindings_key_action(&settings.bindings, k));
  return a;
}
static uint32_t pads_buttons(void) {
  uint32_t b = 0;
  for (int i = 0; i < PADS; i++) if (pads[i].used) b |= pads[i].buttons;
  return b;
}
static uint32_t pads_actions(void) {
  uint32_t a = 0, b = pads_buttons();
  for (int k = 0; k < 32; k++) if (b >> k & 1) a |= action_bit(bindings_pad_action(&settings.bindings, k));
  for (int i = 0; i < PADS; i++)
    for (int x = 0; pads[i].used && x < SDL_GAMEPAD_AXIS_COUNT; x++) {
      int at = pads[i].axis[x];
      if (!at) continue;
      Action does = bindings_pad_action(&settings.bindings, at);
      // the left stick walks, unless it was given something else to do
      a |= does == ACTIONS && at >= PAD_LS_LEFT && at <= PAD_LS_DOWN ? dir_actions(stick_moves[at - PAD_LS_LEFT]) : action_bit(does);
    }
  return a;
}

static void held_none(void) {
  memset(key_held, 0, sizeof key_held);
  for (int i = 0; i < PADS; i++) { pads[i].buttons = 0; memset(pads[i].axis, 0, sizeof pads[i].axis); }
}

static uint32_t dirs_of(uint32_t actions) { return actions & (1u << ACT_UP | 1u << ACT_DOWN | 1u << ACT_LEFT | 1u << ACT_RIGHT); }

static void held_event(const SDL_Event *ev) {
  uint32_t keys = dirs_of(keys_actions()), pad = dirs_of(pads_actions());
  PadHeld *p;
  switch (ev->type) {
  case SDL_EVENT_KEY_DOWN: case SDL_EVENT_KEY_UP:
    if (ev->key.scancode > 0 && ev->key.scancode < SDL_SCANCODE_COUNT) key_held[ev->key.scancode] = ev->type == SDL_EVENT_KEY_DOWN;
    break;
  case SDL_EVENT_GAMEPAD_BUTTON_DOWN: case SDL_EVENT_GAMEPAD_BUTTON_UP:
    if (ev->gbutton.button < 32 && (p = pad_of(ev->gbutton.which, true))) {
      if (ev->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) p->buttons |= 1u << ev->gbutton.button; else p->buttons &= ~(1u << ev->gbutton.button);
    }
    break;
  case SDL_EVENT_GAMEPAD_AXIS_MOTION:
    if (ev->gaxis.axis < SDL_GAMEPAD_AXIS_COUNT && (p = pad_of(ev->gaxis.which, true))) p->axis[ev->gaxis.axis] = axis_pushed(ev->gaxis.axis, ev->gaxis.value, p->axis[ev->gaxis.axis]);
    break;
  case SDL_EVENT_GAMEPAD_REMOVED:
    if ((p = pad_of(ev->gdevice.which, false))) p->used = false;
    break;
  case SDL_EVENT_WINDOW_FOCUS_LOST: held_none(); break;
  }
  if (dirs_of(keys_actions()) & ~keys) walk_from = FROM_KEYS;
  if (dirs_of(pads_actions()) & ~pad) walk_from = FROM_PADS;
}

// Lets go of whatever its device no longer holds: an event for that never came.
static void held_check(void) {
  if (held_faked()) return;
  int n = 0;
  const bool *keys = SDL_GetKeyboardState(&n);
  for (int k = 0; k < SDL_SCANCODE_COUNT; k++) if (key_held[k] && (k >= n || !keys[k])) key_held[k] = false;
  for (int i = 0; i < PADS; i++) {
    if (!pads[i].used) continue;
    SDL_Gamepad *g = SDL_GetGamepadFromID(pads[i].id);
    if (!g || !SDL_GamepadConnected(g)) { pads[i].used = false; continue; }
    for (int b = 0; b < 32 && b < SDL_GAMEPAD_BUTTON_COUNT; b++) if (pads[i].buttons >> b & 1 && !SDL_GetGamepadButton(g, (SDL_GamepadButton)b)) pads[i].buttons &= ~(1u << b);
    for (int x = 0; x < SDL_GAMEPAD_AXIS_COUNT; x++) if (pads[i].axis[x]) pads[i].axis[x] = axis_pushed(x, SDL_GetGamepadAxis(g, (SDL_GamepadAxis)x), pads[i].axis[x]);
  }
}

// The actions held, with the directions of one device only: the one used last, if it holds any.
static uint32_t held_actions(void) {
  uint32_t k = keys_actions(), p = pads_actions(), first = dirs_of(walk_from == FROM_KEYS ? k : p), other = dirs_of(walk_from == FROM_KEYS ? p : k);
  return ((k | p) & ~dirs_of(~0u)) | (first ? first : other) | touch_held;
}

static void stick_event(const SDL_Event *ev) {
  axis_down = NO_BINDING;
  axis_releases = 0;
  stick_pressed = 0;
  bool gone = ev->type == SDL_EVENT_GAMEPAD_REMOVED;
  if (!gone && (ev->type != SDL_EVENT_GAMEPAD_AXIS_MOTION || ev->gaxis.axis >= SDL_GAMEPAD_AXIS_COUNT)) return;
  PadHeld *p = pad_of(gone ? ev->gdevice.which : ev->gaxis.which, !gone);
  if (!p) return;
  if (gone) {
    for (int i = 0; i < SDL_GAMEPAD_AXIS_COUNT; i++) if (p->axis[i]) axis_releases |= action_bit(bindings_pad_action(&settings.bindings, p->axis[i]));
    return;
  }
  int old = p->axis[ev->gaxis.axis], next = axis_pushed(ev->gaxis.axis, ev->gaxis.value, old);
  if (old == next) return;
  if (old) axis_releases = action_bit(bindings_pad_action(&settings.bindings, old));
  if (next) axis_down = next;
  if (next >= PAD_LS_LEFT && next <= PAD_LS_DOWN) stick_pressed = stick_moves[next - PAD_LS_LEFT];  // menu navigation is always available
}

// ---- controllers coming and going ----

static void pads_open(bool say) {
  int n = 0;
  SDL_JoystickID *ids = SDL_GetGamepads(&n);
  for (int i = 0; ids && i < n; i++) {
    if (SDL_GetGamepadFromID(ids[i])) continue;
    SDL_Gamepad *g = SDL_OpenGamepad(ids[i]);
    fprintf(stderr, "controller: %s %s\n", SDL_GetGamepadNameForID(ids[i]), g ? "connected" : SDL_GetError());
    if (g && say) show_status(TR("Controller verbunden", "Controller connected"));
  }
  SDL_free(ids);
}
static void pads_event(const SDL_Event *ev) {
  if (ev->type == SDL_EVENT_GAMEPAD_ADDED) pads_open(true);
  if (ev->type == SDL_EVENT_GAMEPAD_REMOVED) {
    SDL_Gamepad *g = SDL_GetGamepadFromID(ev->gdevice.which);
    if (g) SDL_CloseGamepad(g);
    if (!SDL_HasGamepad()) pad_last = false;
    fprintf(stderr, "controller: disconnected\n");
    show_status(TR("Controller getrennt", "Controller disconnected"));
  }
}
// Now and then without being told: some drivers bring a controller back without a word.
static void pads_tick(void) {
  static uint64_t next;
  uint64_t now = SDL_GetTicks();
  if (now < next) return;
  next = now + 2000;
  pads_open(true);
}

static char *picked;
static SDL_AtomicInt pick_state;
static void SDLCALL on_pick(void *userdata, const char *const *files, int filter) {
  (void)userdata; (void)filter;
  if (files && files[0]) picked = SDL_strdup(files[0]);
  SDL_SetAtomicInt(&pick_state, picked ? 1 : files && !files[0] ? -1 : -2);
}

static void load_sram(GB *gb, const char *path) {
  FILE *f = fopen(path, "rb");
  if (!f) return;
  size_t n = fread(gb->eram, 1, gb->eram_size, f);
  (void)n;
  fclose(f);
}

// The three normal files share one SRAM image. Keep dates per slot, tied to its contents so a
// replaced/imported/synced SRAM cannot reuse a stale date. Older files fall back to SRAM's mtime;
// if several are tied, --latest leaves the choice to the player. This metadata is local only.
typedef struct { char hash[41]; SDL_Time time; } SaveDate;

static void save_dates(const char *path, const uint8_t *sram, size_t size, bool ages, SaveDate out[UI_FILES]) {
  SDL_PathInfo info;
  SDL_Time fallback = SDL_GetPathInfo(path, &info) ? info.modify_time : 0;
  memset(out, 0, sizeof(SaveDate) * UI_FILES);
  for (int i = 0; i < UI_FILES; i++) {
    const uint8_t *file = ui_file_data(sram, size, ages, i);
    if (file) { sha1_hex(file, UI_FILE_SIZE, out[i].hash); out[i].time = fallback; }
  }
  char meta[1400];
  snprintf(meta, sizeof meta, "%s.dates", path);
  FILE *f = fopen(meta, "r");
  if (!f) return;
  char line[128], hash[41];
  int slot;
  long long time;
  while (fgets(line, sizeof line, f))
    if (sscanf(line, "%d %40s %lld", &slot, hash, &time) == 3 && slot >= 0 && slot < UI_FILES &&
        time >= 0 && time <= fallback && !strcmp(hash, out[slot].hash)) out[slot].time = (SDL_Time)time;
  fclose(f);
}

static void save_sram(GB *gb, const char *path) {
  if (!gb->eram_size) return;
  size_t n = 0;
  uint8_t *old = oracles_read_file(path, &n);
  // Periodic flushes and quitting must not make an unchanged save newer than a save state.
  if (old && n == gb->eram_size && !memcmp(old, gb->eram, n)) { free(old); return; }
  bool ages = gb->rom_size > 0x150 && !memcmp(gb->rom + 0x134, "ZELDA NAYRU", 11);
  SaveDate dates[UI_FILES];
  save_dates(path, old, n, ages, dates);
  free(old);
  if (!write_file(path, gb->eram, gb->eram_size)) return;
  SDL_PathInfo info;
  if (!SDL_GetPathInfo(path, &info)) return;
  char meta[1400], text[256];
  int len = 0;
  for (int i = 0; i < UI_FILES; i++) {
    const uint8_t *file = ui_file_data(gb->eram, gb->eram_size, ages, i);
    if (!file) continue;
    char hash[41];
    sha1_hex(file, UI_FILE_SIZE, hash);
    SDL_Time time = !strcmp(hash, dates[i].hash) ? dates[i].time : info.modify_time;
    len += snprintf(text + len, sizeof text - len, "%d %s %lld\n", i, hash, (long long)time);
  }
  snprintf(meta, sizeof meta, "%s.dates", path);
  write_file(meta, text, (size_t)len);
}

static bool poll_event(SDL_Event *ev);
static void show_status(const char *msg);
static void multiplayer_tick(void);
static PlayerState coop_local;          // our Link, as the other player is told

// SDL runs the callback on a platform-dependent thread. The atomic flag publishes the path.
static const char *pick_file(SDL_Window *win, const SDL_DialogFileFilter *filter, const char *save_as) {
  SDL_free(picked);
  picked = NULL;
  SDL_SetAtomicInt(&pick_state, 0);
  const char *test = getenv("ORACLES_TEST_PICK");               // the file a test picks
  if (test) return picked = SDL_strdup(test);
#ifdef __ANDROID__
  if (save_as) SDL_SetHint("ORACLES_EXPORT_NAME", save_as);
  filter = NULL; // document providers commonly have no MIME mapping for .sav or .gbc
#endif
  if (save_as) SDL_ShowSaveFileDialog(on_pick, NULL, win, filter, filter ? 1 : 0, save_as);
  else SDL_ShowOpenFileDialog(on_pick, NULL, win, filter, filter ? 1 : 0, NULL, false);
  while (!SDL_GetAtomicInt(&pick_state)) {
    SDL_Event ev;
    while (poll_event(&ev)) {
      if (ev.type == SDL_EVENT_QUIT) { SDL_PushEvent(&ev); return NULL; }
    }
    SDL_Delay(10);
  }
  if (SDL_GetAtomicInt(&pick_state) == -2) show_status(TR("Die Dateiauswahl ließ sich nicht öffnen", "Couldn't open the file picker"));
  return picked;
}

// .7z is offered so picking one explains itself rather than being greyed out with no reason.
static char rom_error[200];             // why the last file was no good; "" when it was
static bool pick_rom(char *game_out, const char *cache) {
  static const SDL_DialogFileFilter filter = {"ROM or archive", "gbc;gb;zip;gz;7z"};
  if (!pick_file(NULL, &filter, NULL)) return false;
  rom_error[0] = 0;
  if (extract(picked, cache, game_out, rom_error, sizeof rom_error)) return true;
  if (!rom_error[0]) snprintf(rom_error, sizeof rom_error, TR("Das ROM lässt sich nicht hinzufügen.", "The ROM cannot be added."));
  show_status(TR("Dieses ROM geht nicht", "This ROM does not work"));
  return false;
}

// Save states: slots 1-4 (state_1..state_4) and the auto state written on quit (state_auto), each
// with its frame as a thumbnail (state_N.thumb, raw RGB24) and its file time as the date.
#define SLOT_AUTO UI_SLOTS

static void slot_path(char *out, size_t n, const char *dir, int slot, const char *ext) {
  if (slot == SLOT_AUTO) snprintf(out, n, "%s/state_auto%s", dir, ext);
  else snprintf(out, n, "%s/state_%d%s", dir, slot + 1, ext);
}

static bool file_exists(const char *path) { return SDL_GetPathInfo(path, NULL); }

// The single Cmd+S state of earlier versions becomes slot 1.
static void migrate_state(const char *dir) {
  char old[1300], slot1[1300];
  snprintf(old, sizeof old, "%s/savestate", dir);
  slot_path(slot1, sizeof slot1, dir, 0, "");
  if (file_exists(old) && !file_exists(slot1)) SDL_RenamePath(old, slot1);
}

// Saving over a slot keeps what was there as state_N.undo (and its thumbnail), until the next save.
static const char *const slot_extensions[] = {"", ".thumb", ".ra"};
static void slot_keep_undo(const char *dir, int slot) {
  char from[1300], to[1300];
  for (size_t k = 0; k < SDL_arraysize(slot_extensions); k++) {
    slot_path(from, sizeof from, dir, slot, slot_extensions[k]);
    snprintf(to, sizeof to, "%s.undo", from);
    SDL_RemovePath(to);
    if (file_exists(from)) SDL_RenamePath(from, to);
  }
}

// Puts back what the last save replaced; a save into an empty slot leaves no .undo, so undoing it
// empties the slot again.
static bool slot_undo(const char *dir, int slot) {
  char from[1300], to[1300];
  bool ok = true;
  for (size_t k = 0; k < SDL_arraysize(slot_extensions); k++) {
    slot_path(to, sizeof to, dir, slot, slot_extensions[k]);
    snprintf(from, sizeof from, "%s.undo", to);
    SDL_RemovePath(to);
    if (file_exists(from)) ok = SDL_RenamePath(from, to) && ok;
  }
  return ok;
}

static bool slot_save(GB *gb, const char *dir, int slot, const uint8_t *rgb) {
  char path[1300];
  // Flush normal saves first: this state is the newer, complete snapshot of the same progress.
  snprintf(path, sizeof path, "%s/sram.sav", dir);
  save_sram(gb, path);
  slot_path(path, sizeof path, dir, slot, "");
  if (slot != SLOT_AUTO) slot_keep_undo(dir, slot);
  if (!oracles_save_boot_state(gb, path)) return false;
  ra_save(path);
  slot_path(path, sizeof path, dir, slot, ".thumb");
  write_file(path, rgb, FB_W * FB_H * 3);
  return true;
}

static bool slot_load(GB *gb, const char *dir, int slot) {
  char path[1300];
  slot_path(path, sizeof path, dir, slot, "");
  if (!oracles_load_boot_state(gb, path)) return false;
  fibers_reset(gb);
  coop_world_reset();
  ra_restore(path);
  wide_npcs_reset();
  return true;
}

// The copies of the game that walk into the rooms beside the screen (wide/npcs.h) run here, so
// the game never waits for one.
static SDL_Semaphore *npcs_wake;

static int npcs_thread(void *arg) {
  (void)arg;
  SDL_SetCurrentThreadPriority(SDL_THREAD_PRIORITY_LOW);
  for (;;) {
    SDL_WaitSemaphore(npcs_wake);
    wide_npcs_work();
  }
  return 0;
}

static void npcs_signal(void) {
  if (!npcs_wake) {
    npcs_wake = SDL_CreateSemaphore(0);
    // the copy's kernel runs on this stack as the game's does on the main thread's
    SDL_PropertiesID props = SDL_CreateProperties();
    SDL_SetPointerProperty(props, SDL_PROP_THREAD_CREATE_ENTRY_FUNCTION_POINTER, (void *)npcs_thread);
    SDL_SetStringProperty(props, SDL_PROP_THREAD_CREATE_NAME_STRING, "npcs");
    SDL_SetNumberProperty(props, SDL_PROP_THREAD_CREATE_STACKSIZE_NUMBER, 8 << 20);
    SDL_DetachThread(SDL_CreateThreadWithProperties(props));
    SDL_DestroyProperties(props);
  }
  SDL_SignalSemaphore(npcs_wake);
}

// A state file's time and thumbnail (black when it has none).
static void slot_read(UiSlot *s, const char *dir, int slot) {
  char path[1300];
  SDL_PathInfo info;
  slot_path(path, sizeof path, dir, slot, "");
  s->used = SDL_GetPathInfo(path, &info) && info.type == SDL_PATHTYPE_FILE;
  s->time = s->used ? info.modify_time : 0;
  memset(s->thumb, 0, sizeof s->thumb);
  if (!s->used) return;
  slot_path(path, sizeof path, dir, slot, ".thumb");
  size_t n;
  uint8_t *img = oracles_read_file(path, &n);
  if (img && n == sizeof s->thumb) memcpy(s->thumb, img, n);
  free(img);
}

static void slots_scan(SlotsMenu *m, const char *dir) {
  for (int i = 0; i < UI_SLOTS; i++) slot_read(&m->slots[i], dir, i);
}

static bool any_slot(const char *dir) {
  for (int i = 0; i < UI_SLOTS; i++) {
    char path[1300];
    slot_path(path, sizeof path, dir, i, "");
    if (file_exists(path)) return true;
  }
  return false;
}

static char settings_path[1100];

static void settings_store(void) {
  char text[1024];
  int n = settings_format(&settings, text, sizeof text);
  write_file(settings_path, text, (size_t)n);
}

// Portable mode: portable.txt beside the app (beside Oracles.app on a Mac, whose bundle must stay
// unmodified) keeps the data in oracles-data/ there instead of the user's app-data folder.
static bool portable_dir(char *out, size_t size) {
#ifdef __ANDROID__
  (void)out; (void)size;
  return false;
#else
  // an AppImage runs from a read-only mount; APPIMAGE is the file itself
  const char *appimage = getenv("APPIMAGE");
  if (appimage && strrchr(appimage, '/')) {
    snprintf(out, size, "%.*s", (int)(strrchr(appimage, '/') - appimage + 1), appimage);
    return true;
  }
  const char *base = SDL_GetBasePath();
  if (!base) return false;
  snprintf(out, size, "%s", base);
  char *bundle = strstr(out, ".app/Contents/");
  if (bundle) { *bundle = 0; char *slash = strrchr(out, '/'); if (slash) slash[1] = 0; }
  return true;
#endif
}

static bool portable_marker(char *out, size_t size) {
  char dir[1024];
  if (!portable_dir(dir, sizeof dir)) return false;
  snprintf(out, size, "%sportable.txt", dir);
  return true;
}

static bool portable_marked(void) {
  char marker[1100];
  return portable_marker(marker, sizeof marker) && file_exists(marker);
}

static SDL_EnumerationResult SDLCALL any_entry(void *found, const char *dir, const char *name) {
  (void)dir; (void)name;
  *(bool *)found = true;
  return SDL_ENUM_SUCCESS;
}

static bool dir_empty(const char *dir) {
  bool found = false;
  SDL_EnumerateDirectory(dir, any_entry, &found);
  return !found;
}

static bool copy_tree(const char *from, const char *to);

static SDL_EnumerationResult SDLCALL copy_entry(void *to, const char *dir, const char *name) {
  char src[1100], dst[1100];
  SDL_PathInfo info;
  snprintf(src, sizeof src, "%s%s", dir, name);
  snprintf(dst, sizeof dst, "%s%s", (const char *)to, name);
  if (!SDL_GetPathInfo(src, &info)) return SDL_ENUM_FAILURE;
  if (info.type == SDL_PATHTYPE_DIRECTORY) {
    strcat(src, "/");
    strcat(dst, "/");
    return copy_tree(src, dst) ? SDL_ENUM_CONTINUE : SDL_ENUM_FAILURE;
  }
  return SDL_CopyFile(src, dst) ? SDL_ENUM_CONTINUE : SDL_ENUM_FAILURE;
}

static bool copy_tree(const char *from, const char *to) {
  return SDL_CreateDirectory(to) && SDL_EnumerateDirectory(from, copy_entry, (void *)to);
}

// The data folder for this run, with pref the user's app-data folder. On the first run after Portable
// is switched on or off, the folder it switches to gets a copy of the other one, unless it already
// holds something: nothing is ever overwritten, and the old folder stays as it was.
static void data_folder(char *cache, size_t size, const char *pref) {
  char dir[1024], portable[1100];
  snprintf(cache, size, "%s", pref);
  if (!portable_dir(dir, sizeof dir)) return;
  snprintf(portable, sizeof portable, "%soracles-data/", dir);
  bool on = portable_marked();
  const char *from = on ? pref : portable;
  if (on) snprintf(cache, size, "%s", portable);
  bool copied = true;
  if (file_exists(from) && !dir_empty(from) && (!file_exists(cache) || dir_empty(cache))) {
    char dest[1100], part[1110], part_dir[1120];
    snprintf(dest, sizeof dest, "%.*s", (int)strlen(cache) - 1, cache);
    snprintf(part, sizeof part, "%s.part", dest);
    snprintf(part_dir, sizeof part_dir, "%s/", part);
    SDL_RemovePath(dest);
    copied = copy_tree(from, part_dir) && SDL_RenamePath(part, dest);
  }
  if (!copied || !SDL_CreateDirectory(cache)) {
    fprintf(stderr, "could not set up %s: %s\n", cache, SDL_GetError());
    snprintf(cache, size, "%s", pref);
    return;
  }
  // SDL_GetPrefPath creates the app-data folder and its organization folder; a portable run that
  // never used them takes them away again (SDL_RemovePath leaves a folder with anything in it)
  if (on) {
    char p[1024];
    snprintf(p, sizeof p, "%s", pref);
    for (int i = 0; i < 2; i++) {
      size_t n = strlen(p);
      while (n && (p[n - 1] == '/' || p[n - 1] == '\\')) p[--n] = 0;
      if (!n || !SDL_RemovePath(p)) break;
      while (n && p[n - 1] != '/' && p[n - 1] != '\\') p[--n] = 0;
    }
  }
}

static void apply_window_settings(SDL_Window *win) {
#ifdef __ANDROID__
  settings.fullscreen = true;
#endif
  if (!!(SDL_GetWindowFlags(win) & SDL_WINDOW_FULLSCREEN) != settings.fullscreen) SDL_SetWindowFullscreen(win, settings.fullscreen);
}

static int picture_width(void) {
  return settings.widescreen == WIDE_16_10 ? UI_W_16_10 : settings.widescreen == WIDE_16_9 ? WIDE_W : FB_W;
}

// Turning widescreen on or off reshapes a desktop window to the new picture at its current scale.
static void fit_window_to_picture(SDL_Window *win) {
#ifndef __ANDROID__
  if (SDL_GetWindowFlags(win) & SDL_WINDOW_FULLSCREEN) return;
  int w, h;
  if (!SDL_GetWindowSize(win, &w, &h)) return;
  int s = SDL_max(1, h / FB_H);
  SDL_SetWindowSize(win, picture_width() * s, FB_H * s);
#else
  (void)win;
#endif
}

static float volume_gain(bool muted) { return muted ? 0.0f : settings.volume / 10.0f; }

// A message shown over the screen for two seconds (state saved, item set, ...).
static int screen_white;        // 0..255: how much of the picture is white
static char toast[160];
static uint32_t toast_badge;
static uint64_t toast_until;
static bool toast_high;         // somebody's words are where it would be, or the answers to choose from: then it goes to the top
static const char *toast_action;            // the message's button (Undo, Restart), or NULL
static bool undo_tapped, restart_tapped;
static void show_status(const char *msg) {
  toast_badge = 0;
  snprintf(toast, sizeof toast, "%s", msg);
  toast_until = SDL_GetTicks() + 2000;
  toast_action = NULL;
  undo_tapped = false;
}

static void achievement_status(const char *msg, uint32_t badge) {
  show_status(msg);
  toast_badge = badge;
}

// While set, the wait shown over everything (a sync the player has to wait for); it replaces the message.
static const char *waiting;

// A message with an Undo to tap, shown a little longer.
static void show_undoable(const char *msg) {
  show_status(msg);
  toast_until = SDL_GetTicks() + 4000;
  toast_action = TR("Zurück", "Undo");
}

// The Portable row writes or removes portable.txt; the data folder follows on the next start.
static void portable_switched(void) {
  char marker[1100];
  if (!portable_marker(marker, sizeof marker)) return;
  bool ok = settings.portable ? write_file(marker, "", 0) : SDL_RemovePath(marker);
  if (!ok) { settings.portable = !settings.portable; show_status(TR("Neben dem Programm darf nicht geschrieben werden", "Can't write beside the app")); return; }
  show_status(TR("Neu starten, um den Ordner zu wechseln", "Restart to change folder"));
  toast_until = SDL_GetTicks() + 8000;
  toast_action = "Restart";
}

static void apply_game_settings(SDL_Window *win) {
#ifdef __ANDROID__
  (void)win;
  companion_set_displays(settings.dual_screen, settings.swap_screens);
#else
  if (!desktop_companion_apply(win, &settings, settings_store)) {
    settings.dual_screen = false;
    show_status(TR("Das zweite Fenster ließ sich nicht öffnen", "Could not open the second window"));
  }
#endif
  features.mute_low_health_beep = !settings.low_health_beep;
  features.fast_text = settings.fast_text;
  features.quick_swap = settings.quick_swap;
  features.fast_menus = settings.fast_menus;
  features.extra_slots = settings.holdable_items - 2;
}

// Per-game X/Y/L/R assignments. Older profiles contain only the first two bytes.
static void item_buttons_load(const char *dir) {
  char path[1300];
  size_t n;
  snprintf(path, sizeof path, "%s/item_buttons", dir);
  uint8_t *b = oracles_read_file(path, &n);
  memset(features.slot_item, 0, sizeof features.slot_item);
  if (b && (n == 2 || n == sizeof features.slot_item)) memcpy(features.slot_item, b, n);
  free(b);
}

static void item_buttons_store(const char *dir) {
  char path[1300];
  snprintf(path, sizeof path, "%s/item_buttons", dir);
  write_file(path, features.slot_item, sizeof features.slot_item);
}

// X/Y: in the inventory they take the highlighted item; in play they use theirs while held.
static void item_button(GB *gb, const char *dir, int slot, bool down) {
  uint8_t bit = (uint8_t)(1u << slot);
  if (!down) {
    if (item_frames[slot]) item_released |= bit;
    else { features_slot_release(gb, slot); slot_joy[slot] = 0; }
    return;
  }
  item_released &= (uint8_t)~bit;
  if (slot_joy[slot]) return;
  if (features_assign_slot(gb, slot)) {
    item_buttons_store(dir);
    char message[32];
    snprintf(message, sizeof message, "Item set on %c", "XYLR"[slot]);
    show_status(message);
    return;
  }
  slot_joy[slot] = features_slot_press(gb, slot, live_joy);
  if (slot_joy[slot]) item_frames[slot] = 2;
}

// The touch overlay: shown from the first touch until a controller or keyboard is used. The layout
// comes from the last present, and every finger holds the actions under it.
#define TEST_TOUCH_ID 0x7e57
#define FINGERS 10
static TouchLayout layout;
static bool touch_mouse;
static uint32_t touch_pressed, touch_released;
static struct { SDL_FingerID id; uint32_t held; bool down; } fingers[FINGERS];
static UiTheme overlay_theme;            // the game's title-screen colours, behind widescreen's sides
static UiFont mod_font;                  // the ROM's dialogue font, for mods' overlay text

static void overlay_style(const UiTheme *theme) { overlay_theme = *theme; }

// The menus at screen resolution (src/gui). ui_layer, when set, declares the open menu into the
// frame present_frame draws; a full-screen page blocks the touch overlay so taps reach its rows.
// A tap becomes a button event (gui_button_event, code = UiButton) after moving the selection, so
// every menu keeps one code path for keys, pads and touch.
static GuiTheme gui_t;
static void (*ui_layer)(const GuiFrame *f);
static bool overlay_blocked;
static Uint32 gui_button_event;

static void push_button(int b) {
  if (b < 0 || !gui_button_event) return;
  SDL_Event ev = {0};
  ev.type = gui_button_event;
  ev.user.code = b;
  SDL_PushEvent(&ev);
}

static void nav_page(void);
typedef struct { void (*layer)(const GuiFrame *f); bool blocked; } UiScope;
static const uint8_t page_black[FB_W * FB_H * 3];

static UiScope ui_enter(void (*layer)(const GuiFrame *f), bool blocked) {
  UiScope was = {ui_layer, overlay_blocked};
  nav_page();
  ui_layer = layer;
  overlay_blocked = blocked;
  return was;
}
static void ui_leave(UiScope was) {
  nav_page(); ui_layer = was.layer; overlay_blocked = was.blocked; }

static bool direct_touch(SDL_TouchID id) {
  return id == TEST_TOUCH_ID || (touch_mouse && id == SDL_MOUSE_TOUCHID) || SDL_GetTouchDeviceType(id) == SDL_TOUCH_DEVICE_DIRECT;
}

// A finger that came down on a menu row or button belongs to the menu, not the controls under it.
static SDL_FingerID menu_finger;
static bool menu_finger_down;

static void touch_event(const SDL_Event *ev) {
  touch_pressed = touch_released = 0;
  if (ev->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN || (ev->type == SDL_EVENT_KEY_DOWN && ev->key.scancode != SDL_SCANCODE_AC_BACK)) {
    touch_on = false;
    memset(fingers, 0, sizeof fingers);
    touch_released = touch_held;
    touch_held = 0;
    return;
  }
  bool down = ev->type == SDL_EVENT_FINGER_DOWN, move = ev->type == SDL_EVENT_FINGER_MOTION;
  bool up = ev->type == SDL_EVENT_FINGER_UP || ev->type == SDL_EVENT_FINGER_CANCELED;
  if ((!down && !move && !up) || !direct_touch(ev->tfinger.touchID)) return;
  if (!touch_on) { touch_on = down; return; }
  if (menu_finger_down && ev->tfinger.fingerID == menu_finger) {
    if (up) menu_finger_down = false;
    return;
  }
  int f = -1;
  for (int i = 0; i < FINGERS && f < 0; i++) if (fingers[i].down && fingers[i].id == ev->tfinger.fingerID) f = i;
  for (int i = 0; i < FINGERS && f < 0 && down; i++) if (!fingers[i].down) f = i;
  if (f < 0) return;
  fingers[f].id = ev->tfinger.fingerID;
  fingers[f].down = !up;
  float x = ev->tfinger.x * layout.screen_w / layout.scale, y = ev->tfinger.y * layout.screen_h / layout.scale;
  fingers[f].held = up || overlay_blocked ? 0 : touch_hit(&layout, x, y);
  uint32_t held = 0;
  for (int i = 0; i < FINGERS; i++) held |= fingers[i].held;
  touch_pressed = held & ~touch_held;
  touch_released = touch_held & ~held;
  touch_held = held;
  // a tick for each control a finger comes onto, sliding across the D-pad included
  if (touch_pressed && settings.haptics) haptic_tick();
}

// Every loop polls through here, so the touch state sees each event once.
static void nav_event(const SDL_Event *ev);
static void nav_tick(void);
static void nav_page(void);
static bool poll_event(SDL_Event *ev) {
  for (;;) {
    if (!SDL_PollEvent(ev)) {
      ra_poll();
      multiplayer_tick();
      nav_tick();
      pads_tick();
#ifdef __ANDROID__
      companion_achievements();
#else
      desktop_companion_tick();
#endif
      return false;
    }
#ifndef __ANDROID__
    if (desktop_companion_event(ev)) {
      if (ev->type == SDL_EVENT_WINDOW_CLOSE_REQUESTED) {
        desktop_companion_close();
        settings.dual_screen = false;
        settings_store();
      }
      continue;
    }
    if (ev->type == SDL_EVENT_WINDOW_CLOSE_REQUESTED) ev->type = SDL_EVENT_QUIT;
#endif
    break;
  }
  bool finger = ev->type >= SDL_EVENT_FINGER_DOWN && ev->type <= SDL_EVENT_FINGER_CANCELED;
  if ((!finger || direct_touch(ev->tfinger.touchID)) && gui_event(ev, touch_mouse) && touch_on) {
    menu_finger = ev->tfinger.fingerID;
    menu_finger_down = true;
  }
  if (ev->type == SDL_EVENT_KEY_DOWN && ev->key.scancode != SDL_SCANCODE_AC_BACK) pad_last = false;
  else if (ev->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) { pad_last = true; pad_seen = style_of_pad(ev->gbutton.which); }
  else if (ev->type == SDL_EVENT_GAMEPAD_AXIS_MOTION && (ev->gaxis.value > 16000 || ev->gaxis.value < -16000)) {
    pad_last = true;
    pad_seen = style_of_pad(ev->gaxis.which);
  }
  oracles_window_event(ev);
  touch_event(ev);
  stick_event(ev);
  pads_event(ev);
  held_event(ev);
  nav_event(ev);
  if (ev->type == SDL_EVENT_KEY_DOWN || ev->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN || stick_pressed) gui_follow_selection();
  if (ev->type == SDL_EVENT_DID_ENTER_FOREGROUND) sync_retry_soon();
  return true;
}

// Sharp and uncorrected frames go straight to the 160x144 texture; filters render at the layout's
// integer scale into a texture of that size, shown 1:1. A fractional (fill) scale renders at the
// next whole scale and shrinks that smoothly, so pixels stay sharp without uneven widths. The
// overlay is drawn in game pixels too.
#define MAX_FILTER_SCALE 12

static uint64_t test_tick;

// Test hook: ORACLES_SHOT="tick:path.png[,tick:path.png]" saves the window's pixels at the first frame
// drawn at or after each loop tick.
static void shot_if_due(SDL_Renderer *ren) {
  static const char *spec;
  static bool init;
  static uint32_t taken;
  if (!init) { init = true; spec = getenv("ORACLES_SHOT"); }
  int i = 0;
  for (const char *p = spec; p && *p; i++) {
    unsigned long long at;
    char path[512];
    int len = 0;
    if (sscanf(p, "%llu:%511[^,]%n", &at, path, &len) != 2) break;
    if (test_tick >= at && i < 32 && !(taken >> i & 1)) {
      taken |= 1u << i;
      SDL_Surface *raw = SDL_RenderReadPixels(ren, NULL);
      SDL_Surface *rgb = raw ? SDL_ConvertSurface(raw, SDL_PIXELFORMAT_RGB24) : NULL;
      if (rgb) {
        uint8_t *packed = malloc((size_t)rgb->w * rgb->h * 3);
        for (int y = 0; y < rgb->h; y++) memcpy(packed + (size_t)y * rgb->w * 3, (uint8_t *)rgb->pixels + (size_t)y * rgb->pitch, (size_t)rgb->w * 3);
        png_write_rgb(path, packed, rgb->w, rgb->h);
        free(packed);
      }
      SDL_DestroySurface(rgb);
      SDL_DestroySurface(raw);
    }
    p += len;
    if (*p == ',') p++;
  }
}

// A picture's textures: straight to the screen, or through the filter at an integer scale first.
typedef struct { SDL_Texture *direct, *big; int direct_w, direct_h, big_scale, big_w, big_h; uint8_t *buf; } PicTextures;

static SDL_Texture *draw_pic(SDL_Renderer *ren, PicTextures *t, const uint8_t *rgb, int pic_w, int pic_h, int scale, bool fractional, ScreenFilter filter,
                     const SDL_FRect *dst) {
  if (!fractional && (filter == FILTER_SHARP || scale < 2) && !settings.gbc_colours) {
    if (!t->direct || t->direct_w != pic_w || t->direct_h != pic_h) {
      if (t->direct) SDL_DestroyTexture(t->direct);
      t->direct = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGB24, SDL_TEXTUREACCESS_STREAMING, pic_w, pic_h);
      SDL_SetTextureScaleMode(t->direct, SDL_SCALEMODE_NEAREST);
      t->direct_w = pic_w;
      t->direct_h = pic_h;
    }
    SDL_UpdateTexture(t->direct, NULL, rgb, pic_w * 3);
    SDL_RenderTexture(ren, t->direct, NULL, dst);
    return t->direct;
  }
  if (!t->big || t->big_scale != scale || t->big_w != pic_w || t->big_h != pic_h) {
    if (t->big) SDL_DestroyTexture(t->big);
    t->big = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGB24, SDL_TEXTUREACCESS_STREAMING, pic_w * scale, pic_h * scale);
    free(t->buf);
    t->buf = malloc((size_t)pic_w * scale * pic_h * scale * 3);
    t->big_scale = scale;
    t->big_w = pic_w;
    t->big_h = pic_h;
  }
  SDL_SetTextureScaleMode(t->big, fractional ? SDL_SCALEMODE_LINEAR : SDL_SCALEMODE_NEAREST);
  ui_filter(rgb, pic_w, pic_h, settings.gbc_colours, scale < 2 ? FILTER_SHARP : filter, scale, t->buf);
  SDL_UpdateTexture(t->big, NULL, t->buf, pic_w * scale * 3);
  SDL_RenderTexture(ren, t->big, NULL, dst);
  return t->big;
}

// The labels stay inside the safe area. Carry the blank edge column of
// the filtered bar across each inset so its background meets the native HUD.
static void extend_item_bar(SDL_Renderer *ren, SDL_Texture *texture, SDL_FRect bar, SDL_FRect game) {
  const SDL_FRect ends[] = {
    {game.x, bar.y, bar.x - game.x, bar.h},
    {bar.x + bar.w, bar.y, game.x + game.w - (bar.x + bar.w), bar.h},
  };
  if (ends[0].w <= 0 && ends[1].w <= 0) return;
  float h;
  if (!SDL_GetTextureSize(texture, NULL, &h)) return;
  SDL_FRect paper = {0, 0, 1, h};
  for (int i = 0; i < 2; i++) {
    if (ends[i].w > 0) SDL_RenderTexture(ren, texture, &paper, &ends[i]);
  }
}

static SDL_Rect update_frame_layout(SDL_Renderer *ren, int pic_w) {
  int w = pic_w, h = FB_H;
  SDL_GetCurrentRenderOutputSize(ren, &w, &h);
  SDL_Rect safe = {0, 0, w, h};
  SDL_GetRenderSafeArea(ren, &safe);
  const UiRect *visible = NULL;
#ifdef __ANDROID__
  UiRect picture;
  if (settings.fill && w > h && pic_w > FB_W) {
    SDL_LockSpinlock(&picture_insets_lock);
    picture = (UiRect){picture_insets.left, picture_insets.top, w - picture_insets.left - picture_insets.right,
                       h - picture_insets.top - picture_insets.bottom};
    SDL_UnlockSpinlock(&picture_insets_lock);
    if (picture.x >= 0 && picture.w > 0 && picture.h > 0) visible = &picture;
  }
#endif
  touch_layout(&layout, w, h, (UiRect){safe.x, safe.y, safe.w, safe.h}, visible, touch_on, settings.holdable_items - 2, settings.fill, pic_w);
  static int logged_w, logged_h, logged_scale;
  if (w != logged_w || h != logged_h || layout.scale != logged_scale) {
    fprintf(stderr, "screen %dx%d, safe area %d,%d %dx%d, scale %d\n", w, h, safe.x, safe.y, safe.w, safe.h, layout.scale);
    logged_w = w; logged_h = h; logged_scale = layout.scale;
  }
  return safe;
}

typedef struct {
  int width, height;
  UiRect dst[2]; // One top strip (FB_W wide), or a pair of side panels.
} ItemPanels;

static ItemPanels fit_item_panels(SDL_Rect safe, int extra_slots) {
  ItemPanels p = {0};
  UiRect area = {safe.x, safe.y, safe.w, safe.h};
  if (layout.portrait && extra_slots == 4 && touch_top_item_bar(&layout, area, p.dst)) {
    p.width = FB_W;
    p.height = UI_ITEM_BAR_H;
    return p;
  }
  const int widths[] = {WIDE_BOX_W, WIDE_STRIP_W};
  // At some phone sizes the gap beside a shoulder button misses the tab by
  // a few pixels. Try the next smaller whole scale before using the playfield.
  int game_w = layout.game_px.w;
  int smaller_w = ((game_w - 1) / FB_W) * FB_W;
  int scales = layout.overlay && smaller_w > 0 && smaller_w * 3 >= game_w * 2 ? 2 : 1;
  for (int k = 0; k < scales; k++) {
    int w = k ? smaller_w : game_w;
    int h = k ? smaller_w / FB_W * FB_H : layout.game_px.h;
    for (int i = 0; i < 2; i++) {
      int rows = wide_slot_strip_height(extra_slots, widths[i] == WIDE_BOX_W);
      int sw = (w * widths[i] + FB_W - 1) / FB_W, sh = (h * rows + FB_H - 1) / FB_H;
      if (touch_item_margins(&layout, area, sw, sh, p.dst)) {
        p.width = widths[i];
        p.height = rows;
        return p;
      }
    }
  }
  if (!layout.portrait && extra_slots == 4 && touch_top_item_bar(&layout, area, p.dst)) {
    p.width = FB_W;
    p.height = UI_ITEM_BAR_H;
  }
  return p;
}

static uint8_t top_items[FB_W * UI_ITEM_BAR_H * 3];
static uint8_t item_margins[2][WIDE_BOX_W * FB_H * 3];

static const char *playing;     // the game running now, whose files never sync mid-game
static struct { WorldPage page; bool open, panel; int tick; } world_ui;         // panel: they are in sight beside the item menu; open: the cursor is among them, or, without room at the side, the menu shows them instead
static bool strip_shown, strip_seasons, strip_tapped;           // over the game's item menu: whose things it shows, and the way to the other world's
static bool race_shown(void);
static void race_draw(const GuiFrame *f);
static bool summary_shown(void);
static bool board_draw(const GuiFrame *f);
static void summary_draw(const GuiFrame *f);
static void present_frame(SDL_Renderer *ren, const uint8_t *rgb, int pic_w, SDL_Rect safe, const ItemPanels *panels) {
  static PicTextures pic, strip[2], bar;
  bool fractional = layout.game_px.w % pic_w != 0;
  int scale = SDL_min((layout.game_px.w + pic_w - 1) / pic_w, MAX_FILTER_SCALE);
  SDL_FRect dst = {(float)layout.game_px.x, (float)layout.game_px.y, (float)layout.game_px.w, (float)layout.game_px.h};
  if (touch_on) SDL_SetRenderDrawColor(ren, gui_t.ink.r, gui_t.ink.g, gui_t.ink.b, 255);
  else SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);          // not what the menus drew with last
  SDL_RenderClear(ren);
  SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);
  if (touch_on) SDL_RenderFillRect(ren, &dst);
  draw_pic(ren, &pic, rgb, pic_w, FB_H, scale, fractional, settings.filter, &dst);
  // A CRT vignette on the margins would darken the entire item box.
  ScreenFilter f = settings.filter == FILTER_CRT ? FILTER_SHARP : settings.filter;
  if (panels && panels->width) {
    bool top = panels->width == FB_W;
    for (int i = 0; i < (top ? 1 : 2); i++) {
      UiRect r = panels->dst[i];
      SDL_FRect panel = {(float)r.x, (float)r.y, (float)r.w, (float)r.h};
      int zoom = SDL_min((r.w + panels->width - 1) / panels->width, MAX_FILTER_SCALE);
      bool smooth = r.w % panels->width || r.h % panels->height;
      SDL_Texture *texture = draw_pic(ren, top ? &bar : &strip[i], top ? top_items : item_margins[i],
                                      panels->width, panels->height, zoom, smooth, f, &panel);
      if (top && texture) extend_item_bar(ren, texture, panel, dst);
    }
  }
  if (screen_white && !ui_layer) {
    SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(ren, 255, 255, 255, (uint8_t)screen_white);
    SDL_RenderFillRect(ren, &dst);
    SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_NONE);
    SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);           // RenderClear uses it too
  }
  if (touch_on && !overlay_blocked) gui_pad(&layout, touch_held, &gui_t);
  bool banner_on = SDL_GetTicks() < unlocked.until;
  bool toast_on = toast[0] && SDL_GetTicks() < toast_until;
  bool menu_strip = strip_shown && !ui_layer;
  bool clock = race_shown();
  if (ui_layer || toast_on || waiting || menu_strip || banner_on || clock) {
    GuiFrame f = {{(float)layout.game_px.x, (float)layout.game_px.y, (float)layout.game_px.w, (float)layout.game_px.h},
                  {(float)safe.x, (float)safe.y, (float)safe.w, (float)safe.h}, (float)layout.screen_w, (float)layout.screen_h, !touch_on, NULL, NULL};
    menu_hint_keys(input_device(), pad_style(), &f.ok_key, &f.back_key);
    gui_set_hub(!playing);              // outside a game every page looks like the hub
    if (!playing) gui_theme_hub(&gui_t);
    if (ui_layer) ui_layer(&f);
    else if (menu_strip) { if (gui_world_strip(strip_seasons, input_device() == DEVICE_PAD ? "L/R" : "Q/E", world_ui.panel, &f)) { strip_tapped = true; SDL_PushEvent(&(SDL_Event){.type = SDL_EVENT_USER}); } }
    else gui_begin(gui_display_scale());
    if (clock) race_draw(&f);
    bool board = board_draw(&f);
    if (summary_shown()) summary_draw(&f);
    if (waiting) gui_wait(waiting, SDL_GetTicks(), &gui_t, &f);
    GuiFrame above = f;
    if ((toast_high || board) && !ui_layer) above.game.h *= 0.3f;
    if (!waiting && toast_on && gui_toast(toast, toast_action, toast_badge ? ra_badge_texture(ren, toast_badge, true) : NULL, &gui_t, &above)) {
      if (toast_action && !strcmp(toast_action, "Restart")) { restart_tapped = true; SDL_PushEvent(&(SDL_Event){.type = SDL_EVENT_QUIT}); }
      else undo_tapped = true;
    }
    if (banner_on) unlock_banner(&f);
    gui_end();
    if (gui_take_tap() && settings.haptics) haptic_tick();
  } else gui_none();
  shot_if_due(ren);
  SDL_RenderPresent(ren);
}

static void present(SDL_Renderer *ren, SDL_Texture *tex, const uint8_t *rgb);

// The current room, bank 0 ($c000..$cfff) at the same low-12-bit offset test_wide.c's
// neighbour_cb and test_room.c's record_cb already read (`w[seasons ? 0xc4c : 0xc30]` there, for
// `w = sample->wram[0]`) -- not a real-looking 4-digit $Cxxx address, but the low 12 bits of one
// ($C000 + 0xc4c == $CC4C), which is what indexing a bank-0 array that starts at $C000 wants.
// Kept identical to that convention on purpose: an off-by-a-bank slip here would make
// mods_frame's on_room_change fire at the wrong moments. app.c is still not linked into test_mods
// (the engine stays out of oraclesmods by design) and test_wide/test_room are still multi-hour ROM
// replays that never call through app.c at all, so neither pins this particular line. The
// `mods_room` ctest (tests/test_mods_room.py) closes that gap through the real frame path instead:
// it drives oracles-native through the start of the known-good Seasons movie with a mod watching
// on_room_change, and asserts the handler fires with a room other than the pre-game default.
// Confirmed by mutation: swapping the ternary's two branches is caught by that test (it never sees
// a second, non-zero room) while leaving ctest's fast suite and tests/test_app_menus.py unaffected.
static int rd_room(const GBSample *sample, bool seasons) {
  return sample->wram[0][seasons ? 0xc4c : 0xc30];
}

// The room's group, at the same low-12-bit bank-0 convention as rd_room above -- confirmed
// against two independent existing readers of this exact address pair: tests/test_room.c's
// record_cb (`w[r->seasons ? 0xc49 : 0xc2d]`) and this file's own write_crash_log a few hundred
// lines down (`gb->wram[0][(ages ? 0xcc2d : 0xcc49) - 0xc000]`, i.e. the same offset written as a
// full $Cxxx address minus $C000). All three agree, so this is not a guess.
static int rd_room_group(const GBSample *sample, bool seasons) {
  return sample->wram[0][seasons ? 0xc49 : 0xc2d];
}

// wRoomWidth/wRoomHeight, in 8x8 tiles -- unlike rd_room/rd_room_group above, these sit at the
// same address in both games (see the plan's verified-facts table), so no seasons ternary.
static int rd_room_w(const GBSample *sample) { return sample->wram[0][0xd0a]; }
static int rd_room_h(const GBSample *sample) { return sample->wram[0][0xd0b]; }

// The running game's paused picture: menus drawn over it show it as the game frame it was.
static struct { const uint8_t *rgb; GB *gb; bool seasons; const uint8_t *rom; size_t rom_size; uint8_t rupee_tile[16]; } paused_game;

static void hud_glyphs(uint8_t g[HUD_SLOTS], uint8_t *order) {
  InputDevice d = input_device();
  PadStyle style = pad_style();
  if (settings.holdable_items == 6 && d == DEVICE_PAD) {
    hud_six_pad_layout(style, &settings.bindings, g, order);
    return;
  }
  for (int i = 0; i < HUD_SLOTS; i++) {
    g[i] = hud_slot_glyph(d, style, &settings.bindings, (HudSlot)i);
    if (order) order[i] = i;
  }
}

// Where on the maps that is, for a line of text: "Ages, Dungeon 3".
static void place_text(const PlayerState *q, char *out, size_t size) {
  int d = q->dungeon == 0x0c && !q->seasons ? 6 : q->dungeon;
  size_t n = (size_t)snprintf(out, size, "%s", q->seasons ? "Seasons" : "Ages");
  if (q->map & MAP_DUNGEON) { if (d >= 1 && d <= 8) snprintf(out + n, size - n, ", Dungeon %d", d); }
  else if (q->map & MAP_LAND) snprintf(out + n, size - n, ", %s", q->map & MAP_SECOND ? q->seasons ? "Subrosia" : TR("Vergangenheit", "past") : q->seasons ? TR("Oberwelt", "overworld") : TR("Gegenwart", "present"));
}

// When a map screen opens: where those are who have no place on it. on: map_marks_draw's.
static void map_said(int on) {
  static bool open;
  if (on < 0) { open = false; return; }
  if (open) return;
  open = true;
  char line[160] = "";
  size_t n = 0;
  for (int p = 1; p <= NET_PLAYERS && n < sizeof line; p++) {
    const PlayerState *q = &gRemote[p].now;
    if (!gRemote[p].there || on >> p & 1) continue;
    char where[40];
    snprintf(where, sizeof where, "%s", TR("im Menü", "in the menu"));
    if (q->in_game) place_text(q, where, sizeof where);
    n += (size_t)snprintf(line + n, sizeof line - n, "%s%s: %s", n ? "   " : "", coop_name(p, !menu_english), where);
  }
  if (n) show_status(line);
}

// What is left of the boss that all in the room fight, over the bottom of the picture.
static void boss_bar(uint8_t *pic, int w) {
  const BossBar *b = gBossBar.shown ? &gBossBar : &gOwnBossBar;
  if (!gDifficulty.boss_bar || !b->shown) return;
  enum { WIDE = 104, HIGH = 7 };
  bool message = toast[0] && SDL_GetTicks() < toast_until && !toast_high;      // it stands where the bar would be
  int x0 = (w - WIDE) / 2, y0 = FB_H - HIGH - (message ? 14 : 4), full = (int)((WIDE - 4) * b->left + 0.999f);
  for (int y = 0; y < HIGH; y++) for (int x = 0; x < WIDE; x++) {
    static const uint8_t rim[3] = {248, 248, 248}, dark[3] = {16, 16, 32}, empty[3] = {72, 24, 40}, red[3] = {232, 40, 56}, light[3] = {255, 128, 112};
    bool edge = !y || y == HIGH - 1 || !x || x == WIDE - 1, inner = y == 1 || y == HIGH - 2 || x == 1 || x == WIDE - 2;
    memcpy(pic + ((size_t)(y0 + y) * w + x0 + x) * 3, edge ? rim : inner ? dark : x - 2 >= full ? empty : y == 2 ? light : red, 3);
  }
  // a mark for each who fights with us
  for (int p = 0; p < b->players; p++) for (int y = 0; y < 4; y++) for (int x = 0; x < 4; x++) {
    static const uint8_t tunic[3][3] = {{63, 196, 106}, {232, 74, 72}, {91, 125, 245}};
    memcpy(pic + ((size_t)(y0 + 1 + y) * w + x0 + WIDE + 3 + p * 6 + x) * 3, tunic[p], 3);
  }
}

// The game's picture as shown: in widescreen the room around the camera fills the sides (the
// message stays centred), the status bar names the buttons in use and the mods' overlay is on top.
// rgb itself is left as the game drew it.
static void show_game(SDL_Renderer *ren, const GBSample *sample, const uint8_t *rgb, bool seasons, const uint8_t *rom, size_t rom_size) {
  static uint8_t pic[WIDE_W * FB_H * 3];
  int w = picture_width();
  SDL_Rect safe = update_frame_layout(ren, w);
  ItemPanels panels = {0};
  uint8_t diamond_order[HUD_SLOTS];
  WideOptions o = {seasons, settings.dim_sides, {overlay_theme.bg.r, overlay_theme.bg.g, overlay_theme.bg.b}, rom, rom_size,
                   settings.holdable_items - 2, {0}, wide_npcs_room, {0}, settings.widescreen == WIDE_16_10, diamond_order, settings.split_item_hud ? WIDE_HUD_STATUS_BAR : WIDE_HUD_CONTROLLER, {{0}}, paused_game.rupee_tile};
  if (settings.holdable_items == 6) {
    ItemHudMode visibility = settings_item_hud(&settings);
    if (visibility == ITEM_HUD_AB_ONLY) o.extra_slots = 0;
    if (visibility == ITEM_HUD_TOP_FOUR) o.item_hud = WIDE_HUD_TOP_FOUR;
    // at 16:10 the boxes beside the room reach into it: over the first letters of what somebody says, and over scenes
    else if (settings.widescreen == WIDE_16_10 && !settings.split_item_hud && (sample->wram[0][wTextIsActive & 0xfff] || (sample->wram[0][wMenuDisabled & 0xfff] && sample->wram[0][wDisabledObjects & 0xfff] & 1))) o.extra_slots = 0;
  }
  o.slot_item[HUD_X] = features.slot_item[0];
  o.slot_item[HUD_Y] = features.slot_item[1];
  if (o.extra_slots == 4) {
    o.slot_item[HUD_L] = features.slot_item[2];
    o.slot_item[HUD_R] = features.slot_item[3];
    o.slot_item[HUD_B] = features_hud_item(paused_game.gb, wInventoryB);
    o.slot_item[HUD_A] = features_hud_item(paused_game.gb, wInventoryA);
    if (paused_game.gb) for (int hand = 0; hand < HANDS; hand++) {      // the other world's things are in no inventory of this one
      int slot = hand == HAND_A ? HUD_A : HUD_B;
      o.made[slot].there = cross_picture(paused_game.gb, hand, o.made[slot].tiles, o.made[slot].palette, &o.made[slot].count);
    }
  }
  hud_glyphs(o.glyph, diamond_order);
  if (!settings.widescreen) {
    memcpy(pic, rgb, FB_W * FB_H * 3);
    wide_narrow_status_bar(sample, &o, pic);
    if (o.extra_slots) panels = fit_item_panels(safe, o.extra_slots);
    if (panels.width == FB_W) {
      if (!wide_top_item_bar(sample, &o, top_items)) panels.width = 0;
    } else if (panels.width) {
      bool box = panels.width == WIDE_BOX_W;
      if (!wide_slot_strip(sample, &o, 0, box, item_margins[0]) ||
          !wide_slot_strip(sample, &o, 1, box, item_margins[1])) panels.width = 0;
    } else if (o.extra_slots == 4) wide_narrow_six_hud(sample, &o, pic);
  } else wide_render(sample, &o, pic);
  uint8_t text_at = sample->wram[0][wTextboxPosition & 0xfff];
  toast_high = sample->wram[0][wTextIsActive & 0xfff] && text_at >= 2 && text_at <= 4;            // the lower places a text box has (textboxPositions)
  if (world_ui.panel) world_panel_paint(pic + (w - FB_W) / 2 * 3, w, &world_ui.page, world_ui.open, rom, rom_size, sample->ob_pal, world_ui.tick++);
  else if (world_ui.open) world_page_paint(pic + (w - FB_W) / 2 * 3, w, &world_ui.page, TR("Noch nichts da", "Nothing yet"), rom, rom_size, sample->ob_pal, world_ui.tick++);
  if (paused_game.gb && rival_now) rival_draw(sample, seasons, rom, rom_size, rival_now, pic, w);
  PodiumLook podium[3];
  if (paused_game.gb && rush_podiums(paused_game.gb, podium)) {
    static PlayerState here;
    coop_read_local(paused_game.gb, &here);
    podium_draw(sample, seasons, rom, rom_size, &here, podium, pic, w);
  }
  if (paused_game.gb) hero_draw(sample, seasons, rom, rom_size, hero_chosen(), pic, w);
  if (coop_local.seasons == seasons) {
    int who[NET_PLAYERS], y[NET_PLAYERS], x[NET_PLAYERS], n = 0;
    for (int p = 1; p <= NET_PLAYERS; p++) {            // whoever is further down the screen comes last
      if (!coop_shown(&coop_local, p, SDL_GetTicks())) continue;
      int py, px, at = n++;
      coop_remote_position(p, SDL_GetTicks(), &py, &px);
      coop_carry_place(&coop_local, p, SDL_GetTicks(), &py, &px);
      for (; at && y[at - 1] > py; at--) { who[at] = who[at - 1]; y[at] = y[at - 1]; x[at] = x[at - 1]; }
      who[at] = p; y[at] = py; x[at] = px;
    }
    for (int i = 0; i < n; i++) partner_draw(sample, seasons, rom, rom_size, &coop_local, &gRemote[who[i]].now, coop_palette(who[i]), y[i], x[i], pic, w);
    MapMark marks[2 * NET_PLAYERS];
    n = 0;
    uint64_t now = SDL_GetTicks();
    for (int p = 1; p <= NET_PLAYERS; p++) {
      const Ping *g = &gPing[p];
      if (!g->since || now - g->since >= PING_MAP_MS) continue;
      int ms = (int)(now - g->since);
      if (ms < PING_ROOM_MS && g->at.seasons == seasons && g->at.group == coop_local.group && g->at.room == coop_local.room && !coop_local.crossing) ping_draw(sample, seasons, coop_palette(p), g->y, g->x, ms, pic, w);
      marks[n++] = (MapMark){&g->at, p, coop_palette(p), ms + 1};
    }
    for (int p = 1; p <= NET_PLAYERS; p++) if (gRemote[p].there) marks[n++] = (MapMark){&gRemote[p].now, p, coop_palette(p), 0};
    map_said(n ? map_marks_draw(sample, seasons, rom, rom_size, &coop_local, marks, n, SDL_GetTicks(), pic, w) : -1);
  }
  if (paused_game.gb && !mem_rd(paused_game.gb, wOpenedMenuType) && !mem_rd(paused_game.gb, wTextIsActive)) boss_bar(pic, w);
  // the overlay was drawn for the width the mods last saw, which a paused game can have changed since
  const ModOverlay *ov = mods_overlay();
  if (ov->width == w)
    for (int y = 0; y < FB_H; y++)
      for (int x = 0; x < w; x++)
        if (overlay_cover_at(ov, x, y)) memcpy(pic + ((size_t)y * w + x) * 3, overlay_rgb_at(ov, x, y), 3);
  present_frame(ren, pic, w, safe, &panels);
  // Keep the native A/B boxes on their equipped items in six-slot mode, even with the panel hidden.
  features.slot_boxes = settings.holdable_items == 6 || (o.extra_slots && (settings.widescreen || panels.width));
}

static GBSample display_frame;

// A game frame.
static void present_game(SDL_Renderer *ren, const GBSample *sample, const uint8_t *rgb, bool seasons, const uint8_t *rom, size_t rom_size) {
  // Mods draw before the filters, so an overlay scales with the picture and takes the chosen
  // filter rather than sitting on top of it looking sharp. Run here, before the widescreen/narrow
  // split in show_game, so a mod runs in both.
  // Designated initializers, not positional: this struct already grew once since the launcher
  // first built it positionally, and a positional init here would have silently misassigned the
  // moment that happened -- see mods.h's own ModsFrame comment and tests/test_mods.c's identical
  // reasoning for Task 4 of the Stage 1 plan. `sample` is never NULL here (present_game's only
  // caller already dereferences it unguarded a line above), so wram[0]/wram[3] below are always
  // valid, live pointers -- never the NULL case the struct's own comment documents for "before
  // any game is running".
  int scroll_x, scroll_y, origin_x = 0, origin_y = 0;
  mods_picture_scroll(&display_frame, &scroll_x, &scroll_y);
  bool origin = wide_play_origin(&display_frame, seasons, &origin_x, &origin_y);
  ModsFrame mf = {
    .wram = sample->wram[0],
    .wram3 = sample->wram[3],
    .wram1 = sample->wram[1],
    .hram = sample->hram,
    .seasons = seasons,
    .width = picture_width(),
    .room = rd_room(sample, seasons),
    .room_w = rd_room_w(sample),
    .room_h = rd_room_h(sample),
    .room_group = rd_room_group(sample, seasons),
    .bg_pal = mods_picture_bg_pal(&display_frame),
    .oam = mods_picture_oam(&display_frame),
    .scroll = true,
    .scroll_x = scroll_x,
    .scroll_y = scroll_y,
    .origin = origin,
    .origin_x = origin_x,
    .origin_y = origin_y,
    .rom = rom,
    .rom_size = rom_size,
    .font = &mod_font,
  };
  mods_frame(&mf);
  show_game(ren, &display_frame, rgb, seasons, rom, rom_size);
}

// What mods wrote with oracles.wr this frame, between frames as the headless POKE does.
static void apply_mod_writes(GB *gb) {
  ModWrite w[MODS_WRITES_MAX];
  int n = mods_take_writes(w, MODS_WRITES_MAX);
  for (int i = 0; i < n; i++) gb->wram[w[i].addr >> 12 & 1][w[i].addr & 0xfff] = w[i].value;
}

// A 160-wide picture (a menu, or the game where the sides are not drawn): with the current message,
// and in widescreen centred on the theme's border colour.
static void present(SDL_Renderer *ren, SDL_Texture *tex, const uint8_t *rgb) {
  (void)tex;
  if (paused_game.gb && rgb == paused_game.rgb) {
    show_game(ren, &display_frame, rgb, paused_game.seasons, paused_game.rom, paused_game.rom_size);
    return;
  }
  if (!settings.widescreen) { present_frame(ren, rgb, FB_W, update_frame_layout(ren, FB_W), NULL); return; }
  static uint8_t wide[WIDE_W * FB_H * 3];
  const int w = picture_width(), side = (w - FB_W) / 2;
  for (int y = 0; y < FB_H; y++) {
    uint8_t *row = wide + (size_t)y * w * 3;
    for (int x = 0; x < w; x++)
      if (x < side || x >= side + FB_W) { row[x * 3] = overlay_theme.bg.r; row[x * 3 + 1] = overlay_theme.bg.g; row[x * 3 + 2] = overlay_theme.bg.b; }
    memcpy(row + side * 3, rgb + (size_t)y * FB_W * 3, FB_W * 3);
  }
  present_frame(ren, wide, w, update_frame_layout(ren, w), NULL);
}

// A modal settings screen; returns false when the window is closed. Changes apply as they are made.
static bool run_settings(SDL_Window *win, SDL_Renderer *ren, SDL_Texture *tex, const uint8_t *game_rgb, SDL_AudioStream *audio);

// Installed games, their save files and save state, and each game's colours.
static void launcher_load(Launcher *l, const char *cache) {
  memset(l->games, 0, sizeof l->games);
  for (int g = 0; g < UI_GAMES; g++) {
    LauncherGame *lg = &l->games[g];
    ui_theme_default(&lg->theme, g == UI_GAME_AGES);
    const char *id = rom_id(cache, g == UI_GAME_AGES);
    if (!cached(cache, id)) continue;
    lg->installed = true;
    char path[1300];
    size_t n;
    snprintf(path, sizeof path, "%s%s/sram.sav", cache, id);
    uint8_t *sram = oracles_read_file(path, &n);
    ui_read_files(sram, sram ? n : 0, g == UI_GAME_AGES, lg->files);
    free(sram);
    snprintf(path, sizeof path, "%s%s/sram.before-import.sav", cache, id);
    lg->has_import_backup = file_exists(path);
    char dir[1100];
    snprintf(dir, sizeof dir, "%s%s", cache, id);
    migrate_state(dir);
    for (int i = 0; i < UI_SLOTS; i++) {
      slot_path(path, sizeof path, dir, i, ".before-import");
      if (file_exists(path)) lg->has_state_backup = true;
    }
    slot_path(path, sizeof path, dir, SLOT_AUTO, "");
    lg->has_resume = file_exists(path);
    snprintf(path, sizeof path, "%s%s/rom.bin", cache, id);
    uint8_t *rom = oracles_read_file(path, &n);
    ui_theme_load(&lg->theme, rom, rom ? n : 0, g == UI_GAME_AGES);
    free(rom);
  }
}

// Test hook: ORACLES_TEST_KEYS="120:Escape,130:Down,140:X" presses each key at that loop tick (every
// pass of the launcher, menu or game loop is a tick), so ctest can drive the menus headless.
// "conflict+20:Left" counts from the tick the app last passed test_mark("conflict") instead, for
// screens that open after something the tick count cannot predict (a sync over the network).
static struct { char name[16]; uint64_t tick; } test_marks[4];

static void test_mark(const char *name) {
  int i = 0;
  while (i < 3 && test_marks[i].name[0] && strcmp(test_marks[i].name, name)) i++;
  snprintf(test_marks[i].name, sizeof test_marks[i].name, "%s", name);
  test_marks[i].tick = test_tick + 1;
}

static bool test_key_tick(const char *p, unsigned long long *at, char name[32], int *len) {
  char mark[16];
  if (sscanf(p, "%15[a-z]+%llu:%31[^,]%n", mark, at, name, len) == 3) {
    for (int i = 0; i < 4; i++)
      if (!strcmp(test_marks[i].name, mark)) { *at += test_marks[i].tick; return true; }
    *at = 0;
    return true;
  }
  return sscanf(p, "%llu:%31[^,]%n", at, name, len) == 2;
}

// "#A", "#UP", ... in ORACLES_TEST_KEYS touch that control of the overlay (one finger).
static void test_touch(const char *name, bool down) {
  static const char *const names[ACTIONS] = {"UP", "DOWN", "LEFT", "RIGHT", "A", "B", "START", "SELECT", "PAUSE", "FAST", "SWAP", "X", "Y", "SAVE", "LOAD", "L", "R"};
  float x, y;
  for (int a = 0; a < ACTIONS; a++) {
    if (strcmp(name, names[a]) || !touch_point(&layout, (Action)a, &x, &y)) continue;
    SDL_Event ev = {0};
    ev.type = down ? SDL_EVENT_FINGER_DOWN : SDL_EVENT_FINGER_UP;
    ev.tfinger.touchID = TEST_TOUCH_ID;
    ev.tfinger.fingerID = 1;
    ev.tfinger.x = x * layout.scale / layout.screen_w;
    ev.tfinger.y = y * layout.scale / layout.screen_h;
    SDL_PushEvent(&ev);
  }
}

// "^Slot.0", "^Back" in ORACLES_TEST_KEYS tap that element of the last menu drawn (one finger),
// so tests drive the menus the way a phone does.
static void test_tap(const char *name, bool down) {
  char id[32];
  int index = 0;
  if (sscanf(name, "%31[^.].%d", id, &index) < 1) return;
  // Settings rows can move when an option is added, even if it is hidden on this platform.
  if (!strcmp(name, "Setting.CopyErrorLog")) index = SET_ERROR_LOG;
  else if (!strcmp(name, "Setting.Mods")) index = SET_MODS;
  Clay_ElementId eid = Clay_GetElementIdWithIndex((Clay_String){.length = (int32_t)strlen(id), .chars = id}, (uint32_t)index);
  Clay_ElementData e = Clay_GetElementData(eid);
  if (!e.found || !gui_tappable(eid) || layout.screen_w <= 0 || layout.screen_h <= 0) { if (down) fprintf(stderr, "test tap: no %s\n", name); return; }
  SDL_Event ev = {0};
  ev.type = down ? SDL_EVENT_FINGER_DOWN : SDL_EVENT_FINGER_UP;
  ev.tfinger.touchID = TEST_TOUCH_ID;
  ev.tfinger.fingerID = 2;
  ev.tfinger.x = (e.boundingBox.x + e.boundingBox.width / 2) / layout.screen_w;
  ev.tfinger.y = (e.boundingBox.y + e.boundingBox.height / 2) / layout.screen_h;
  SDL_PushEvent(&ev);
}

static void test_keys(void) {
  static const char *spec;
  static bool init;
  if (!init) { init = true; spec = getenv("ORACLES_TEST_KEYS"); }
  test_tick++;
  for (const char *p = spec; p && *p;) {
    char name[32];
    unsigned long long at;
    int len = 0;
    if (!test_key_tick(p, &at, name, &len)) break;
    if (at == test_tick && name[0] == '@') {            // "@+back", "@-back": a gamepad's button goes down, up
      SDL_Event ev = {.type = name[1] == '+' ? SDL_EVENT_GAMEPAD_BUTTON_DOWN : SDL_EVENT_GAMEPAD_BUTTON_UP};
      ev.gbutton.button = (uint8_t)SDL_GetGamepadButtonFromString(name + 2);
      ev.gbutton.down = name[1] == '+';
      SDL_PushEvent(&ev);
    } else if (at == test_tick && name[0] == '~') {     // "~leftx=32000": a stick
      char axis[16];
      int value = 0;
      if (sscanf(name + 1, "%15[a-z]=%d", axis, &value) == 2) {
        SDL_Event ev = {.type = SDL_EVENT_GAMEPAD_AXIS_MOTION};
        ev.gaxis.axis = (uint8_t)SDL_GetGamepadAxisFromString(axis);
        ev.gaxis.value = (int16_t)value;
        SDL_PushEvent(&ev);
      }
    } else if ((at == test_tick || at + 1 == test_tick) && name[0] == '#') test_touch(name + 1, at == test_tick);
    else if ((at == test_tick || at + 1 == test_tick) && name[0] == '^') test_tap(name + 1, at == test_tick);
    else if (at == test_tick || at + 1 == test_tick) {
      SDL_Event ev = {0};
      ev.type = at == test_tick ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
      ev.key.scancode = SDL_GetScancodeFromName(name);
      ev.key.down = at == test_tick;
      SDL_PushEvent(&ev);
    }
    p += len;
    if (*p == ',') p++;
  }
}

// Two players over the network (net/net.h): the connection is looked after from every loop, menus
// included, so the other player is not dropped while this one is in one.
static SDL_AtomicInt stun_state;        // 0 idle, 1 looking up, 2 found (in stun_at), 3 not found
static NetAddress stun_at[NET_STUNS];
static int stun_found;

static int SDLCALL stun_lookup(void *arg) {
  (void)arg;
  static const struct { const char *name; uint16_t port; } hosts[] = {{"stun.l.google.com", 19302}, {"stun.cloudflare.com", 3478}, {"stun.sipgate.net", 3478}};
  // ORACLES_STUN="ip:port,ip:port": others, for tests
  const char *own = SDL_getenv("ORACLES_STUN");
  stun_found = 0;
  char one[32];
  for (const char *p = own; p && *p && stun_found < NET_STUNS; p += strcspn(p, ","), p += *p == ',') {
    snprintf(one, sizeof one, "%.*s", (int)strcspn(p, ","), p);
    if (lobby_parse(one, &stun_at[stun_found].ip, &stun_at[stun_found].port)) stun_found++;
  }
  for (size_t i = 0; !own && i < sizeof hosts / sizeof *hosts && stun_found < NET_STUNS; i++) {
    uint32_t ip;
    if (!net_resolve(hosts[i].name, &ip) || (stun_found && stun_at[0].ip == ip)) continue;
    stun_at[stun_found++] = (NetAddress){ip, hosts[i].port};
  }
  SDL_SetAtomicInt(&stun_state, stun_found ? 2 : 3);
  return 0;
}

// Our address seen from the internet, for this socket: at once, or when the names are looked up (multiplayer_tick).
static bool stun_due;
static void stun_begin(void) {
  stun_due = true;
  int st = SDL_GetAtomicInt(&stun_state);
  if (st == 1 || st == 2) return;
  SDL_SetAtomicInt(&stun_state, 1);
  SDL_Thread *th = SDL_CreateThread(stun_lookup, "stun", NULL);
  if (th) SDL_DetachThread(th); else SDL_SetAtomicInt(&stun_state, 3);
}

// What the setup page (F6) was left at, kept in setup.txt with this player's own number for the hosts he joins.
static struct { RandoMode mode; int players; uint32_t options; uint8_t start, damage, rules; bool fast, upnp, keep_intro, shared_bosses, boss_bar; char seed[RANDO_SEED_MAX + 1]; uint32_t id; bool pvp; } setup = {RANDO_OFF, 1, RANDO_RULES | RANDO_CROSS | RANDO_CHESTS | RANDO_DUNGEONS | RANDO_GIFTS | RANDO_STORES | RANDO_PRICES | RANDO_SWORD, 0, 1, 0, false, true, false, true, true, "", 0};     // start: the world to begin in, 1: Seasons

static const char *nat_name(NatKind k) {
  const char *const names[] = {TR("unbekannt", "unknown"), TR("kein NAT", "no NAT"), "Cone-NAT", TR("symmetrisches NAT", "symmetric NAT"), TR("UDP gesperrt", "UDP blocked")};
  return names[k];
}

// The rules that are on, each after a comma.
static const char *rules_text(int rules) {
  static char out[120];
  static const char *const names[2][4] = {{"Heldenmodus", "Seelenband", "Chaos-Truhen", "Musik mischen"}, {"hero mode", "shared hearts", "chaos chests", "music shuffle"}};
  out[0] = 0;
  for (int i = 0; i < 4; i++) if (rules >> i & 1) { size_t n = strlen(out); snprintf(out + n, sizeof out - n, ", %s", names[menu_english][i]); }
  return out;
}

// While this computer hosts, the router is asked to let its port through (net/upnp.h). That takes seconds, so a
// thread does it; it also asks again in time and takes the port back at the end.
enum { ROUTER_IDLE, ROUTER_ASKED, ROUTER_OPEN, ROUTER_NO };
static struct { SDL_AtomicInt want, state, running; UpnpPort port; uint32_t lan_ip; uint16_t refused; } router;

static int SDLCALL router_thread(void *arg) {
  int port = (int)(intptr_t)arg;
  UpnpPort p;
  bool open = upnp_open(&p, router.lan_ip, (uint16_t)port);
  if (open) {
    router.port = p;                    // before the state that says it is there
    fprintf(stderr, "multiplayer: the router forwards UDP port %d to this computer (UPnP)\n", p.outside_port);
  } else fprintf(stderr, "multiplayer: no automatic port forwarding (UPnP) here\n");
  SDL_SetAtomicInt(&router.state, open ? ROUTER_OPEN : ROUTER_NO);
  uint64_t due = SDL_GetTicks() + UPNP_LEASE * 500u;
  while (open && SDL_GetAtomicInt(&router.want) == port) {
    SDL_Delay(100);
    if (SDL_GetTicks() < due) continue;
    due = SDL_GetTicks() + UPNP_LEASE * (upnp_renew(&p) ? 500u : 50u);
  }
  if (open) upnp_close(&p);
  SDL_SetAtomicInt(&router.running, 0);
  return 0;
}

static void router_tick(const NetInfo *n) {
  int want = setup.upnp && n->player == 1 && n->status != NET_FAILED && n->status != NET_OFF && n->lan_ip ? n->port : 0;
  SDL_SetAtomicInt(&router.want, want);
  if (SDL_GetAtomicInt(&router.running)) return;
  if (SDL_GetAtomicInt(&router.state) == ROUTER_NO && want == router.refused) return;           // once is enough, until the lobby closes
  SDL_SetAtomicInt(&router.state, ROUTER_IDLE);
  router.refused = 0;
  if (!want) return;
  router.lan_ip = n->lan_ip;
  router.refused = (uint16_t)want;
  SDL_SetAtomicInt(&router.state, ROUTER_ASKED);
  SDL_SetAtomicInt(&router.running, 1);
  SDL_Thread *th = SDL_CreateThread(router_thread, "router", (void *)(intptr_t)want);
  if (th) SDL_DetachThread(th);
  else { SDL_SetAtomicInt(&router.running, 0); SDL_SetAtomicInt(&router.state, ROUTER_NO); }
}

// At the end: gives the port back, if that is quick.
static void router_quit(void) {
  SDL_SetAtomicInt(&router.want, 0);
  for (int i = 0; i < 30 && SDL_GetAtomicInt(&router.running) && SDL_GetAtomicInt(&router.state) == ROUTER_OPEN; i++) SDL_Delay(50);
}

// The lobby code for the internet; "" while the address is not known.
static void internet_code(const NetInfo *n, char code[LOBBY_CODE_SIZE]) {
  bool open = SDL_GetAtomicInt(&router.state) == ROUTER_OPEN;
  uint32_t ip = n->public_ip ? n->public_ip : open && !net_private(router.port.public_ip) ? router.port.public_ip : 0;
  // the port the router opened for good, if that is the way in; else the one it gave this socket
  bool straight = open && (!router.port.public_ip || router.port.public_ip == ip);
  code[0] = 0;
  if (ip) lobby_encode(ip, straight ? router.port.outside_port : n->public_port ? n->public_port : n->port, code);
}

// The code that was given out. It stays while the lobby is open, as the friends have it, even when the address changes: the
// meeting place goes by it, and there they get the newest address.
static char invite[LOBBY_CODE_SIZE];
static uint64_t invite_from;            // when the lobby was opened
static void invite_tick(const NetInfo *n, uint64_t now) {
  if (n->player != 1 || n->status == NET_FAILED) { invite[0] = 0; invite_from = 0; return; }
  if (!invite_from) invite_from = now ? now : 1;
  if (invite[0]) return;
  uint64_t t = now - invite_from;
  bool asked = setup.upnp && t < 500, router_busy = asked || SDL_GetAtomicInt(&router.state) == ROUTER_ASKED;
  if ((n->nat == NAT_UNKNOWN && t < 5000) || (router_busy && t < 7000)) return;
  internet_code(n, invite);
  if (invite[0]) fprintf(stderr, "multiplayer: lobby code %s (internet), NAT: %s\n", invite, nat_name(n->nat));
}

// Another set of saves to go on with: a randomizer run, or the usual ones (mode RANDO_OFF). The main
// loop ends the game for it and starts again there.
static struct { bool pending; RandoRun run; } run_request;

static bool begin_elsewhere(int start);
static void run_ask(const RandoRun *run) {
  // the normal game has nothing to change but the world to begin in, while there is nothing to go on with
  if (run->mode == RANDO_OFF && !rando_on() ? !begin_elsewhere(run->start) : rando_same(run, rando_run())) return;
  run_request.run = *run;
  run_request.pending = true;
}

static void setup_store(void) {
  char path[1100];
  snprintf(path, sizeof path, "%ssetup.txt", app_cache);
  FILE *f = fopen(path, "w");
  if (!f) { fprintf(stderr, "could not write %s\n", path); return; }
  fprintf(f, "%d %d %u %u %s\n", (int)setup.mode | setup.start << 4 | (setup.damage - 1) << 5 | setup.fast << 7 | !setup.upnp << 8 | 1 << 9 | setup.keep_intro << 10 | !setup.shared_bosses << 11 | 1 << 12 | !setup.boss_bar << 13 | setup.rules << 14, setup.players, (unsigned)setup.options, (unsigned)setup.id, setup.seed);
  if (setup.pvp) fprintf(f, "\npvp 1\n");              // a line of its own: older versions read only the first
  fclose(f);
}

// False when there is none yet.
static bool setup_load(void) {
  char path[1100], seed[RANDO_SEED_MAX + 1] = "";
  int mode, players;
  unsigned id = 0, options;
  snprintf(path, sizeof path, "%ssetup.txt", app_cache);
  FILE *f = fopen(path, "r");
  int n = f ? fscanf(f, "%d %d %u %u %16s", &mode, &players, &options, &id, seed) : 0;
  if (f) {
    char line[80];
    while (fgets(line, sizeof line, f)) if (!strncmp(line, "pvp 1", 5)) setup.pvp = true;
    fclose(f);
  }
  if (n >= 4 && id && mode >= 0 && (mode & 15) <= RANDO_RUSH && mode >> 18 == 0 && players >= 1 && players <= NET_PLAYERS) {
    setup.mode = (RandoMode)(mode & 15);
    setup.start = (uint8_t)(mode >> 4 & 1);
    setup.damage = (uint8_t)((mode >> 5 & 3) + 1);
    setup.fast = mode >> 7 & 1;
    setup.upnp = !(mode >> 8 & 1);
    setup.keep_intro = mode >> 10 & 1;
    setup.players = players;
    setup.shared_bosses = !(mode >> 11 & 1);
    setup.boss_bar = !(mode >> 13 & 1);
    setup.rules = (uint8_t)(mode >> 14 & RULES_ALL);
    setup.options = (options & RANDO_OPTIONS) | RANDO_RULES;
    if (rando_goal_of(setup.options) > GOAL_RANDOM) setup.options &= ~(uint32_t)RANDO_GOAL;
    if (setup.mode == RANDO_RIVALS) setup.options |= RANDO_RACE;
    if (!(mode >> 12 & 1)) setup.options |= RANDO_CROSS;         // written before there was such a thing
    setup.id = id;
    difficulty_set(setup.damage, setup.fast, setup.shared_bosses, setup.boss_bar, setup.rules);
    if (n < 5 || !rando_clean_seed(seed, setup.seed)) setup.seed[0] = 0;
    // written before the shops' ordinary goods could be mixed: they are from the next new seed on
    if (!(mode >> 9 & 1) && !setup.seed[0] && setup.options & RANDO_GIFTS) setup.options |= RANDO_STORES;
    return true;
  }
  while (!setup.id) setup.id = (uint32_t)((SDL_GetPerformanceCounter() ^ (uint64_t)time(NULL) << 20) * 0x9e3779b97f4a7c15u >> 32);
  setup_store();
  return false;
}

// The host's list of who has which number, beside the saves it is about.
static char ids_path[1200];
static uint32_t ids_kept[NET_PLAYERS + 1];

static void names_load(void);
static void ids_load(const char *cache, const char *run) {
  memset(ids_kept, 0, sizeof ids_kept);
  snprintf(ids_path, sizeof ids_path, "%s%splayers.txt", cache, run);
  FILE *f = fopen(ids_path, "r");
  int p;
  unsigned id;
  while (f && fscanf(f, "%d %u", &p, &id) == 2) if (p >= 2 && p <= NET_PLAYERS) ids_kept[p] = id;
  if (f) fclose(f);
  net_set_ids(ids_kept);
  names_load();
  char path[1300];
  snprintf(path, sizeof path, "%s%sfinale.txt", cache, run);
  finale_load(path);
}

static void ids_store(void) {
  if (!memcmp(ids_kept, net_ids(), sizeof ids_kept)) return;
  memcpy(ids_kept, net_ids(), sizeof ids_kept);
  FILE *f = fopen(ids_path, "w");
  if (!f) return;
  for (int p = 2; p <= NET_PLAYERS; p++) if (ids_kept[p]) fprintf(f, "%d %u\n", p, (unsigned)ids_kept[p]);
  fclose(f);
}

// The players' names, as far as they are known: from our own save file, and from the others while they are
// connected. Kept beside the list of numbers, for the text boxes when someone is not here.
static struct { uint8_t letters[5]; int as; char kept[NET_PLAYERS + 1][20]; char typed[20]; } own;     // letters: Link's, in the game's; as: our number; typed: in the lobby

static void names_path(char *path, size_t size) {
  size_t n = strlen(ids_path);
  snprintf(path, size, "%.*snames.txt", (int)(n > 11 ? n - 11 : 0), ids_path);           // instead of players.txt
}
// The run's spoiler file, again when a name in it is learned.
static void spoiler_store(void) {
  size_t n = strlen(ids_path);
  char path[1300];
  if (!rando_on() || n < 11 || rando_run()->options & RANDO_RACE) return;
  snprintf(path, sizeof path, "%.*sspoiler.txt", (int)(n - 11), ids_path);
  if (!rando_spoiler(path)) fprintf(stderr, "could not write %s\n", path);
}
static void names_store(void) {
  char path[1300];
  bool same = true;
  for (int p = 1; p <= NET_PLAYERS; p++) {
    const char *name = coop_known_name(p);
    same &= !strcmp(name, own.kept[p]);
    snprintf(own.kept[p], sizeof own.kept[p], "%s", name);
  }
  if (same || !ids_path[0]) return;
  spoiler_store();
  names_path(path, sizeof path);
  FILE *f = fopen(path, "w");
  if (!f) return;
  for (int p = 1; p <= NET_PLAYERS; p++) if (own.kept[p][0]) fprintf(f, "%d %s\n", p, own.kept[p]);
  fclose(f);
}
// The name typed in the lobby, for all games on this computer: name.txt.
static void typed_store(void) {
  char path[1300];
  snprintf(path, sizeof path, "%sname.txt", app_cache);
  FILE *f = fopen(path, "w");
  if (!f) { fprintf(stderr, "could not write %s\n", path); return; }
  fprintf(f, "%s\n", own.typed);
  fclose(f);
}
static void typed_load(void) {
  char path[1300], line[40] = "";
  uint8_t letters[NET_NAME];
  snprintf(path, sizeof path, "%sname.txt", app_cache);
  FILE *f = fopen(path, "r");
  if (!f) return;
  if (fgets(line, sizeof line, f)) {
    line[strcspn(line, "\r\n")] = 0;
    progress_letters(line, letters, NET_NAME);                  // as much as fits
    progress_name(letters, NET_NAME, own.typed, sizeof own.typed);
  }
  fclose(f);
}
// What we are called: as typed, else as Link in the save file. "" when neither is known.
static void my_name(char out[20]) {
  if (own.typed[0]) snprintf(out, 20, "%s", own.typed);
  else progress_name(own.letters, sizeof own.letters, out, 20);
}
static bool has_name(void) {
  char name[20];
  my_name(name);
  return name[0];
}
static void name_to_send(uint8_t letters[NET_NAME]) {
  char name[20];
  my_name(name);
  progress_letters(name[0] ? name : coop_known_name(own.as ? own.as : 1), letters, NET_NAME);
}

static void names_load(void) {
  char path[1300], line[40];
  names_path(path, sizeof path);
  for (int p = 1; p <= NET_PLAYERS; p++) { coop_set_name(p, ""); own.kept[p][0] = 0; }
  FILE *f = fopen(path, "r");
  while (f && fgets(line, sizeof line, f)) {
    line[strcspn(line, "\r\n")] = 0;
    int p = line[0] - '0';
    if (p < 1 || p > NET_PLAYERS || line[1] != ' ') continue;
    snprintf(own.kept[p], sizeof own.kept[p], "%.19s", line + 2);
    coop_set_name(p, own.kept[p]);
  }
  if (f) fclose(f);
}
// Every tick: ours under our number, and theirs as they arrive.
static void names_tick(void) {
  int me = gPlayer ? gPlayer : 1;
  char name[20];
  if (own.as && own.as != me) coop_set_name(own.as, "");
  own.as = me;
  my_name(name);
  if (name[0]) coop_set_name(me, name);
  for (int p = 1; p <= NET_PLAYERS; p++) {
    if (p == me || !gRemote[p].there) continue;
    progress_name(gRemote[p].now.name, NET_NAME, name, sizeof name);
    if (name[0]) coop_set_name(p, name);
  }
  names_store();
}

static bool both_cached(const char *cache) { return cached(cache, rom_id(cache, true)) && cached(cache, rom_id(cache, false)); }

static uint64_t net_seed(void) { return SDL_GetPerformanceCounter() ^ (uint64_t)time(NULL) << 32 ^ (uint64_t)(uintptr_t)&coop_local; }

static bool multiplayer_host(uint16_t port, int players) {
  bool ok = net_host(port, net_seed(), players);
  const NetInfo *n = net_info();
  if (!ok) { fprintf(stderr, "multiplayer: %s\n", n->error); return false; }
  char code[LOBBY_CODE_SIZE] = "?";
  if (n->lan_ip) lobby_encode(n->lan_ip, n->port, code);
  fprintf(stderr, "multiplayer: hosting for %d players on UDP port %d, lobby code %s (same network)\n", n->players, n->port, code);
  invite[0] = 0;
  stun_begin();
  return true;
}

static struct { char code[LOBBY_CODE_SIZE]; bool first; uint64_t since; } joining;     // code: the host's, when he is not in this network; first: never connected yet

static bool multiplayer_join(const char *code) {
  uint32_t ip;
  uint16_t port;
  if (!lobby_parse(code, &ip, &port)) { fprintf(stderr, "multiplayer: \"%s\" is not a lobby code\n", code); return false; }
  if (!net_join(ip, port, net_seed(), setup.id)) { fprintf(stderr, "multiplayer: %s\n", net_info()->error); return false; }
  joining.code[0] = 0;
  joining.first = true;
  joining.since = SDL_GetTicks();
  if (!net_private(ip)) {               // from another home: both have to send first
    lobby_encode(ip, port, joining.code);
    stun_begin();
  }
  fprintf(stderr, "multiplayer: joining %u.%u.%u.%u:%u\n", (unsigned)(ip >> 24), (unsigned)(ip >> 16 & 255), (unsigned)(ip >> 8 & 255), (unsigned)(ip & 255), port);
  return true;
}

static bool worlds_shared(void);
static bool rivals(void);
static struct { bool open, invited; int choice; } start;          // the start page (run_start)
// A joiner whose packets do not get through: gives up with what was found out about the two routers.
static void joining_tick(const NetInfo *n, uint64_t now) {
  const Meeting *m = meeting();
  char why[400] = "";
  if (n->nat == NAT_BLOCKED && now - joining.since > 15000)
    snprintf(why, sizeof why, TR("Keine Verbindung: UDP ist hier gesperrt. Kein STUN-Server antwortet. Das liegt an einer Firewall, einem VPN oder dem Netz (Firma, Schule, Hotel). Erlaube Oracles.exe in der Windows-Firewall oder nimm ein anderes Netz, zum Beispiel einen Handy-Hotspot.", "No connection: UDP is blocked here. No STUN server answers. That is a firewall, a VPN or the network (company, school, hotel). Allow Oracles.exe in the Windows firewall or use another network, a phone hotspot for example."));
  else if (m->stage == MEET_WAITING && now - m->since > 45000)
    snprintf(why, sizeof why, TR("Der Host meldet sich nicht. Hat er die Lobby noch offen? Lass dir den Internet-Code neu geben, er ändert sich bei jedem Hosten. Dein Anschluss: %s.", "The host does not answer. Is his lobby still open? Ask for the internet code again, it changes each time. Your connection: %s."), nat_name(n->nat));
  else if (m->stage == MEET_ANSWERED && now - m->since > 25000) {
    bool strict = n->nat == NAT_SYMMETRIC || m->other_nat == NAT_SYMMETRIC;
    snprintf(why, sizeof why, TR("Keine direkte Verbindung möglich. Dein Anschluss: %s. Host: %s. %s", "No direct connection possible. Your connection: %s. Host: %s. %s"), nat_name(n->nat), nat_name(m->other_nat),
             strict ? TR("Ein symmetrisches NAT (oft Mobilfunk, manche DS-Lite-Anschlüsse) lässt sich nicht durchtunneln. Es hilft: der andere hostet, einer nimmt ein anderes Netz, oder beide nutzen ein VPN wie Tailscale und den Code fürs selbe Netzwerk.", "A symmetric NAT (often mobile networks, some DS-Lite lines) can't be tunnelled. What helps: the other one hosts, one of you uses another network, or both use a VPN like Tailscale and the code for the same network.")
                    : TR("Der Host ist da, aber es kommt nichts durch. Prüft auf beiden Seiten Windows-Firewall und Virenschutz, oder lasst den anderen hosten.", "The host is there but nothing gets through. Check the Windows firewall and virus scanner on both sides, or let the other one host."));
  }
  if (why[0]) net_give_up(why);
}

// The menus' language: what was chosen last with the DE | EN switch, else German on a German system and English on any other.
static void menu_language_path(char *path, size_t size) { snprintf(path, size, "%slanguage.txt", app_cache); }
static void menu_language_set(bool english) {
  char path[1100];
  menu_english = english;
  menu_language_path(path, sizeof path);
  FILE *f = fopen(path, "w");
  if (f) { fputs(english ? "en\n" : "de\n", f); fclose(f); }
}
static void menu_language_load(void) {
  char path[1100], was[8] = "";
  menu_language_path(path, sizeof path);
  FILE *f = fopen(path, "r");
  if (f) { if (!fgets(was, sizeof was, f)) was[0] = 0; fclose(f); }
  if (strncmp(was, "de", 2) && strncmp(was, "en", 2)) {
    was[0] = 0;
    int n = 0;
    SDL_Locale **all = SDL_GetPreferredLocales(&n);
    if (all && n && all[0]->language) snprintf(was, sizeof was, "%.3s", all[0]->language);
    SDL_free(all);
  }
  menu_english = strcmp(was, "de") && strncmp(was, "de\n", 3) && strncmp(was, "de\r", 3);
}

static void multiplayer_tick(void) {
  static NetStatus was;
  static uint32_t together;
  const NetInfo *n = net_info();
  uint64_t now = SDL_GetTicks();
  if (stun_due && SDL_GetAtomicInt(&stun_state) >= 2) {
    stun_due = false;
    if (SDL_GetAtomicInt(&stun_state) == 2) net_ask_public(stun_at, stun_found);
  }
  net_tick(now ? now : 1);
  router_tick(n);
  invite_tick(n, now);
  int here = 0;
  for (int p = 2; p <= NET_PLAYERS; p++) here += n->there[p];
  bool wanting = n->player != 1 && n->status == NET_JOINING && joining.code[0];
  meeting_tick(wanting ? joining.code : n->player == 1 && here < n->players - 1 ? invite : "", now);
  if (wanting && joining.first) joining_tick(n, now);
  if (n->status == NET_CONNECTED) joining.first = false;
  if (n->status != was) {
    const char *msg = n->status == NET_CONNECTED ? NULL : n->status == NET_FAILED ? n->error : was == NET_CONNECTED && n->player != 1 ? (n->status == NET_OFF ? TR("Mehrspieler beendet", "Multiplayer ended") : TR("Verbindung verloren. Neuer Versuch...", "Connection lost. Trying again...")) : NULL;
    if (msg) {
      char brief[80];                   // the menu has all of it
      snprintf(brief, sizeof brief, "%.*s", (int)strcspn(msg, "."), msg);
      show_status(brief);
      fprintf(stderr, "multiplayer: %s\n", msg);
    }
    was = n->status;
  }
  if (n->player == 1) ids_store();
  static bool there[NET_PLAYERS + 1];
  static uint64_t hello[NET_PLAYERS + 1];
  bool came = false;
  char msg[80] = "";
  gPlayer = n->status == NET_CONNECTED || n->player == 1 ? n->player : rando_on() ? rando_run()->player : 0;
  for (int p = 1; p <= NET_PLAYERS; p++) {
    RemotePlayer *r = &gRemote[p];
    r->there = n->there[p];
    if (!r->there) memset(&r->now, 0, sizeof r->now);
    if (r->there == there[p]) continue;
    there[p] = r->there;
    came |= r->there;
    if (r->there) hello[p] = now + 2500;
    else if (p != 1 && n->status != NET_OFF && n->status != NET_FAILED) snprintf(msg, sizeof msg, TR("%s ist weg", "%s is gone"), coop_name(p, !menu_english));
  }
  // who came is told once his name is here, which is with his first packets
  for (int p = 1; p <= NET_PLAYERS && !msg[0]; p++) {
    if (!hello[p]) continue;
    if (!gRemote[p].there) { hello[p] = 0; continue; }
    if (!gRemote[p].now.name[0] && now < hello[p]) continue;
    names_tick();
    hello[p] = 0;
    snprintf(msg, sizeof msg, p == 1 ? TR("Verbunden mit %s", "Connected to %s") : TR("%s ist da", "%s is here"), coop_name(p, !menu_english));
  }
  if (msg[0]) { show_status(msg); fprintf(stderr, "multiplayer: %s\n", msg); }
  PlayerState s;
  int from;
  while (net_take_remote(&s, &from)) coop_remote_arrived(from, &s, now);
  names_tick();
  // friendly fire: each decides for himself while he is no guest, and a guest hears it from the host
  static bool was_guest;
  bool is_guest = n->player > 1 && n->status == NET_CONNECTED;
  if (!is_guest) coop_pvp_set(setup.pvp); else if (!was_guest) coop_pvp_set(false);
  was_guest = is_guest;
  if (coop_pvp_net(n->player == 1 && n->status != NET_OFF && n->status != NET_FAILED, is_guest, came)) {
    if (!rivals() && !rush_on()) show_status(coop_pvp_chosen() ? TR("Der Host hat Friendly Fire eingeschaltet", "The host has turned friendly fire on") : TR("Der Host hat Friendly Fire ausgeschaltet", "The host has turned friendly fire off"));
    fprintf(stderr, "multiplayer: friendly fire %s\n", coop_pvp_chosen() ? "on" : "off");
  }
  // the host tells everyone what is played, and again when that changes or someone comes in
  static uint32_t told;
  static bool to_tell;
  static Difficulty told_hard;
  if (n->player != 1 || !coop_anyone()) { told = 0; to_tell = true; }
  else if (start.open) to_tell |= came;           // the lobby fills before the host begins: nothing is told until he does
  else if (!run_request.pending) {
    if (came || told != rando_id() || told_hard.damage != gDifficulty.damage || told_hard.fast != gDifficulty.fast || told_hard.shared_bosses != gDifficulty.shared_bosses || told_hard.boss_bar != gDifficulty.boss_bar || told_hard.rules != gDifficulty.rules) { told = rando_id(); told_hard = gDifficulty; to_tell = true; }
    RandoRun mine = *rando_run();
    if (!rando_on()) mine.start = setup.start;
    mine.damage = gDifficulty.damage;
    mine.fast = gDifficulty.fast;
    mine.shared_bosses = gDifficulty.shared_bosses;
    mine.no_boss_bar = !gDifficulty.boss_bar;
    mine.rules = gDifficulty.rules;
    if (to_tell && rando_invite(&mine)) to_tell = false;
  }
  // which last bosses are beaten: everybody tells it when he learns of one, and when someone comes in
  static int told_finale;
  int finale = finale_won(false) | finale_won(true) << 1;
  if (came) told_finale = 0;
  if (coop_anyone() && finale != told_finale && worlds_shared() && !run_request.pending && rando_tell_finale()) told_finale = finale;
  uint32_t with = 0;
  for (int p = 1; p <= NET_PLAYERS; p++) if (gRemote[p].there && rando_on() && gRemote[p].now.run == rando_id()) with |= 1u << p;
  if (!run_request.pending) { race_net(with); rush_net(with); rando_net(with); }
  RandoRun run;
  while (!run_request.pending && rando_invited(&run)) {
    if (n->status != NET_CONNECTED || n->player == 1) continue;
    run.player = n->player;
    if (run.mode != RANDO_OFF && run.player > run.players) continue;
    setup.start = run.start;            // his game: the host chooses where it begins, and how hard it is
    if (run.damage != gDifficulty.damage || run.fast != gDifficulty.fast || run.shared_bosses != gDifficulty.shared_bosses || run.no_boss_bar == gDifficulty.boss_bar || run.rules != gDifficulty.rules) {
      difficulty_set(run.damage, run.fast, run.shared_bosses, !run.no_boss_bar, run.rules);
      setup.rules = run.rules;
      setup.shared_bosses = run.shared_bosses;
      setup.boss_bar = !run.no_boss_bar;
      setup.damage = run.damage;
      setup.fast = run.fast;
      char hard[220];
      snprintf(hard, sizeof hard, TR("Vom Host: Schaden %dx, Gegner %s, Bosse %s, Leiste %s%s", "From the host: damage %dx, enemies %s, bosses %s, bar %s%s"), run.damage, run.fast ? TR("schnell", "fast") : "normal", run.shared_bosses ? TR("gemeinsam", "shared") : TR("einzeln", "apart"), run.no_boss_bar ? TR("aus", "off") : TR("an", "on"), rules_text(run.rules));
      show_status(hard);
      fprintf(stderr, "multiplayer: damage x%d, enemies %s, bosses %s, bar %s\n", run.damage, run.fast ? "fast" : "normal", run.shared_bosses ? "shared" : "apart", run.no_boss_bar ? "off" : "on");
      spoiler_store();
    }
    if (run.mode != RANDO_OFF && !both_cached(app_cache)) { show_status(TR("Der Host spielt den Randomizer. Dafür brauchst du beide Spiele", "The host plays the randomizer. You need both games for that")); continue; }
    run_ask(&run);
    start.invited = true;
  }
  for (int p = 1; p <= NET_PLAYERS; p++) {
    if (coop_together(&coop_local, p) == (together >> p & 1)) continue;
    together ^= 1u << p;
    fprintf(stderr, "multiplayer: %s player %d (%s, room %x:%02x)\n", together >> p & 1 ? "in the same room as" : "away from", p,
            coop_local.seasons ? "Seasons" : "Ages", coop_local.group, coop_local.room);
  }
}

// The worlds are one for all: nobody plays a run of his own, or it is one with everybody's progress shared.
static bool worlds_shared(void) {
  if (rando_on() && rando_run()->mode != RANDO_SHARED) return false;
  for (int p = 1; p <= NET_PLAYERS; p++) if (gRemote[p].there && gRemote[p].now.in_game && gRemote[p].now.run != rando_id()) return false;
  return true;
}

// The trip through Vasu's shop: the traveller's question, the other world, and the shop there.
static struct {
  bool stepped;                 // Link just stepped on it
  int leaving;                  // frames until the worlds change, -1: no trip begun
  bool arriving;                // the other world is the active one, but he is not in its shop yet
  int blank;                    // frames the picture has been kept white while the other world's file opens
  bool trip;                    // not to the shop but through a dungeon's entrance (rando_trip)
} portal = {.leaving = -1};
enum { PORTAL_FRAMES = 40, TRIP_FRAMES = 4, BLANK_FRAMES = 180 };

// --- the race on screen -----------------------------------------------------------------------------

static struct { uint64_t results_until; } race_ui;
static bool rivals(void) { return rando_on() && rando_run()->mode == RANDO_RIVALS; }
// A line for each player, the first at the top; the strings stay until the next call.
static int race_lines(const char *lines[NET_PLAYERS], bool all) {
  static char text[NET_PLAYERS][90];
  RaceResult r[NET_PLAYERS];
  int n = race_results(r), k = 0;
  for (int i = 0; i < n; i++) {
    char t[16];
    if (r[i].end == RACE_RUNS && !all) continue;
    race_text(r[i].ms, t);
    const char *name = coop_name(r[i].player, !menu_english);
    if (r[i].end == RACE_DONE) snprintf(text[k], sizeof text[k], TR("%d. Platz   %s   %s", "%d. place   %s   %s"), r[i].place, name, t);
    else if (r[i].end == RACE_GAVE_UP) snprintf(text[k], sizeof text[k], TR("%s   aufgegeben nach %s", "%s   gave up after %s"), name, t);
    else snprintf(text[k], sizeof text[k], TR("%s   noch unterwegs", "%s   still on the way"), name);
    lines[k] = text[k];
    k++;
  }
  return k;
}
// --- what there is to tell of a run at its end -------------------------------------------------------

static struct { uint64_t until; int end, checks, all, shared; uint64_t ms; char path[1300]; } summary;
enum { SUMMARY_LINES = 13, SUMMARY_LOST = -1 };         // SUMMARY_LOST: the boss rush ended before its end
static bool summary_shown(void) { return playing && !ui_layer && SDL_GetTicks() < summary.until; }
static const char *run_kind(void) {
  static const char *const kinds[2][6] = {{"Normales Spiel", "Solo-Randomizer", "Koop-Randomizer", "Multiworld", "Rennen gegeneinander", "Boss-Rush"}, {"Normal game", "Solo randomizer", "Co-op randomizer", "Multiworld", "Versus race", "Boss rush"}};
  return !strncmp(rando_run()->seed, "DAILY-", 6) && rando_run()->mode == RANDO_SOLO ? "Daily Seed" : kinds[menu_english][rando_run()->mode];
}
// The setup code of the run that is played.
static const char *run_code(void) {
  static char code[SETUP_CODE_MAX];
  RandoRun q = *rando_run();
  q.damage = gDifficulty.damage;
  q.fast = gDifficulty.fast;
  q.shared_bosses = gDifficulty.shared_bosses;
  q.no_boss_bar = !gDifficulty.boss_bar;
  q.rules = gDifficulty.rules;
  setup_code_write(&q, code);
  return code;
}
static bool board_draw(const GuiFrame *f) {            // whether there was something to say: a message goes elsewhere then
  RushBoard b;
  if (!paused_game.gb || ui_layer || summary_shown() || !rush_board(!menu_english, &b)) return false;
  gui_reward(b.title, b.name, b.line, b.hint, b.status, &gui_t, f);
  return true;
}
static int summary_lines(const char *lines[SUMMARY_LINES], bool ranks) {
  static char text[SUMMARY_LINES][120];
  const Stats *s = stats();
  char t[16];
  int n = 0;
  if (ranks && race_on() && rando_run()->players > 1) {
    const char *who[NET_PLAYERS];
    int k = race_lines(who, true);
    for (int i = 0; i < k; i++) lines[n++] = who[i];
  }
#define LINE(...) (snprintf(text[n], sizeof text[n], __VA_ARGS__), lines[n] = text[n], n++)
  race_text(summary.ms, t);
  if (summary.end == SUMMARY_LOST && rush_at() < RUSH_FIGHTS) LINE(TR("Besiegt in Kampf %d von %d: %s", "Fell in fight %d of %d: %s"), rush_at() + 1, RUSH_FIGHTS, rush_name(rush_at()));
  LINE(TR("Spielzeit   %s", "Time   %s"), t);
  if (rush_on()) LINE(TR("Bosse   %d von %d", "Bosses   %d of %d"), rush_at() + (summary.end == STATS_TRUE && rush_at() < RUSH_FIGHTS), RUSH_FIGHTS);
  else if (summary.all) LINE(TR("Fundorte   %d von %d", "Places   %d of %d"), summary.checks, summary.all);
  if (rush_chooses()) { char build[110]; rush_build(!menu_english, build, sizeof build); LINE("%s", build); }
  if (rush_on()) { if (!rush_chooses() || s->players > 1) LINE(TR("Tode   %d", "Deaths   %d"), s->deaths); }
  else LINE(TR("Tode   %d      Truhen   %d", "Deaths   %d      Chests   %d"), s->deaths, s->chests);
  if (s->players > 1 && !rush_on()) LINE(TR("Von Mitspielern gefunden   %d", "Found by the others   %d"), summary.shared);
  if (s->chaos) LINE(TR("Chaos-Truhen   %d", "Chaos chests   %d"), s->chaos);
  if (rando_on()) LINE("%s   %s   %s", run_kind(), rando_run()->seed, rando_hash());
  if (rando_on()) LINE("%s", run_code());
#undef LINE
  return n;
}
static void summary_draw(const GuiFrame *f) {
  const char *lines[SUMMARY_LINES];
  gui_race_results(summary.end == STATS_TRUE ? TR("GESCHAFFT! Hyrule ist gerettet", "DONE! Hyrule is saved") : TR("GESCHAFFT! Das Land ist frei", "DONE! The land is free"), lines, summary_lines(lines, true), &gui_t, f);
}
static void summary_now(GB *gb, int end) {
  enum { SHOWN_MS = 30000 };
  summary.end = end;
  summary.until = SDL_GetTicks() + SHOWN_MS;
  summary.ms = race_on() ? race_ms() : stats()->ms;
  if (!rando_on()) {                    // a normal file has a clock of its own, which goes with it
    uint32_t frames = 0;
    for (int i = 3; i >= 0; i--) frames = frames << 8 | mem_rd(gb, (uint16_t)(wPlaytimeCounter + i));
    summary.ms = (uint64_t)frames * 1000 / 60;
  }
  summary.shared = rando_on() ? rando_shared_finds() : stats()->shared;
  summary.checks = summary.all = 0;
  if (rando_on() && !rush_on()) for (int g = 0; g < 2; g++) { int found, all; rando_checks(g, &found, &all); summary.checks += found; summary.all += all; }
  const char *lines[SUMMARY_LINES];
  int n = summary_lines(lines, end != SUMMARY_LOST);
  FILE *f = summary.path[0] ? fopen(summary.path, "w") : NULL;
  if (!f) { fprintf(stderr, "could not write %s\n", summary.path); return; }
  char when[40];
  time_t now = time(NULL);
  strftime(when, sizeof when, "%Y-%m-%d %H:%M", localtime(&now));
  fprintf(f, TR("ORACLE OF AGES + SEASONS: ABSCHLUSS\n\n%s%s, beendet am %s, Version %s\n\n", "ORACLE OF AGES + SEASONS: SUMMARY\n\n%s%s, finished on %s, version %s\n\n"), end == SUMMARY_LOST ? "Game Over, " : "", run_kind(), when, COOP_VERSION);
  for (int i = 0; i < n; i++) fprintf(f, "%s\n", lines[i]);
  fprintf(f, TR("Schaden   %dx%s\n", "Damage   %dx%s\n"), gDifficulty.damage, rules_text(gDifficulty.rules));
  fclose(f);
  fprintf(stderr, "summary: %s\n", summary.path);
}

static void race_told(void) {
  enum { SHOWN_MS = 15000 };
  const char *said = race_message(!menu_english);
  if (!said) return;
  show_status(said);
  if (race_state() == RACE_DONE) race_ui.results_until = SDL_GetTicks() + SHOWN_MS;
}
static void race_says_no(void) { show_status(TR("Im Rennmodus gesperrt", "Closed in race mode")); }
static bool race_shown(void) { return race_on() && playing && !ui_layer; }
static void race_draw(const GuiFrame *f) {
  char t[16], code[40];
  race_text(race_ms(), t);
  snprintf(code, sizeof code, "Race %s", rando_hash());
  gui_race_clock(t, code, race_state() == RACE_DONE, &gui_t, f);
  if (SDL_GetTicks() >= race_ui.results_until || summary.until > SDL_GetTicks()) return;
  const char *lines[NET_PLAYERS];
  gui_race_results(TR("ZIEL! Das Rennen ist geschafft", "FINISHED! The race is run"), lines, race_lines(lines, true), &gui_t, f);
}
// The pause menu's part of it.
static void race_pause_fill(PauseMenu *m) {
  static char head[60], code[60];
  const char *lines[NET_PLAYERS];
  char t[16];
  memset(m->lines, 0, sizeof m->lines);
  m->race = race_locked();
  m->rush = rush_lasts();
  if (!race_on()) return;
  race_text(race_ms(), t);
  snprintf(head, sizeof head, "%s", t);
  snprintf(code, sizeof code, TR("Seed-Code %s", "Seed code %s"), rando_hash());
  m->lines[0] = head;
  m->lines[1] = code;
  int n = race_lines(lines, rando_run()->players > 1);
  for (int i = 0; i < n && i < 3; i++) m->lines[2 + i] = lines[i];
}

// After each frame of the game: gives way to the other Links, and notes where ours is for them.
static void send_local(void) { coop_local.hero = (uint8_t)hero_chosen(); net_set_local(&coop_local); }
// Whose bar of life is ours, too: all who play the same.
static uint32_t hearts_with(void) {
  uint32_t with = 0;
  NetStatus st = net_info()->status;
  if (st == NET_OFF || st == NET_FAILED || rivals()) return 0;
  for (int p = 1; p <= NET_PLAYERS; p++) if (gRemote[p].there && gRemote[p].now.in_game && gRemote[p].now.run == rando_id()) with |= 1u << p;
  return with;
}
static bool two_worlds;                 // both games are loaded
static void extras_frame(GB *gb) {
  uint32_t with = hearts_with();
  int here = 1;
  for (int p = 1; p <= NET_PLAYERS; p++) here += with >> p & 1;
  stats_players(here);
  rules_frame(gb, with, two_worlds && !rush_on() && portal.leaving < 0 && !portal.arriving);
  if (rules_wants_trip()) portal.stepped = true;
  rush_frame(gb);
  if (rush_wants_trip()) portal.stepped = portal.trip = true;
  int end = stats_frame(gb);
  if (rush_through() && !end) end = STATS_TRUE;         // he lay there when the others won
  if (end) summary_now(gb, end);
  feats_frame(gb, end);
  const char *line = rush_message(!menu_english);
  if (line || (line = rules_message(!menu_english))) { show_status(line); toast_until += 1500; }
  int feat = SDL_GetTicks() >= toast_until ? feat_news() : -1;
  if (feat >= 0) {
    enum { SND_FILLED_HEART = 0x8b };
    char got[160];
    snprintf(got, sizeof got, TR("Erfolg: %s%s", "Achievement: %s%s"), feat_texts[feat].name[menu_english], feat_texts[feat].hero ? TR(" (neue Tunika!)", " (a new tunic!)") : "");
    show_status(got);
    toast_until += 3000;
    coop_sound(gb, SND_FILLED_HEART);
  }
}

static void coop_frame(GB *gb) {
  static bool on;
  if (portal.leaving < 0 && portal_frame(gb) && !rush_on()) portal.stepped = true;
  rando_frame(gb);
  finale_frame(gb);
  race_frame(gb);
  race_told();
  extras_frame(gb);
  const char *said = finale_message(!menu_english);
  if (said) show_status(said);
  heroes_watch(gb);
  for (int g = 0; g < 2; g++) if (finale_won(g)) heroes_won(g);
  PodiumLook rewards[3];                // a new character is told of once the reward is chosen: the box would lie over the pictures
  if (SDL_GetTicks() >= unlocked.until && !rush_podiums(gb, rewards) && (unlocked.hero = hero_news()) >= 0) {
    enum { SND_GETITEM = 0x4c };
    coop_sound(gb, SND_GETITEM);
    unlocked.since = SDL_GetTicks();
    unlocked.until = unlocked.since + UNLOCK_MS;
    unlocked.language = W8(wActiveLanguage) < 5 ? W8(wActiveLanguage) : 0;
  }
  heroes_frame(gb);
  doors_frame(gb);
  rival_now = rival_look(gb);
  cross_frame(gb, rando_on() && rando_run()->options & RANDO_CROSS);
  const char *flute = flutes_message();
  if (flute) show_status(flute);
  coop_dress(gb);
  if (loadout_file_running(gb)) boss_parts_hold(gb);
  own_boss_bar_frame(gb, (uint32_t)game_seasons << 16 | (uint32_t)W8(wActiveGroup) << 8 | W8(wActiveRoom), loadout_file_running(gb) && mem_rd(gb, wThreadStateBuffer + 14) == 2);
  NetStatus st = net_info()->status;
  if (st == NET_OFF || st == NET_FAILED) {
    if (threads_parked(gb)) coop_carry_let_be(gb);
    if (on) { coop_world_clear(); coop_hook_stop(); coop_carry_stop(); coop_pvp_stop(); coop_share_clear(); coop_boss_clear(); features.treasure_given = NULL; }
    on = false;
    return;
  }
  on = true;
  coop_read_local(gb, &coop_local);
  bool carried = coop_carry_frame(gb, &coop_local, !rivals(), worlds_shared(), SDL_GetTicks());
  coop_pvp_frame(gb, &coop_local, !rivals(), SDL_GetTicks());
  if (!carried && (rivals() || !coop_hook_frame(gb, &coop_local, SDL_GetTicks()))) coop_push(gb, &coop_local, SDL_GetTicks());
  if (worlds_shared()) coop_world_frame(gb, &coop_local); else { coop_world_reset(); features.treasure_given = NULL; }
  coop_share_frame(gb, SDL_GetTicks());
  checkpoint_frame(gb, &coop_local, worlds_shared(), SDL_GetTicks());
  story_frame(gb, worlds_shared());
  coop_boss_frame(gb, &coop_local, gDifficulty.shared_bosses && !rivals());
  int who = coop_share_pinged();
  if (who && !(gPing[who].at.seasons == coop_local.seasons && gPing[who].at.group == coop_local.group && gPing[who].at.room == coop_local.room)) {
    char where[40], line[80];
    place_text(&gPing[who].at, where, sizeof where);
    snprintf(line, sizeof line, TR("%s ruft: %s (Karte zeigt wo)", "%s calls: %s (see the map)"), coop_name(who, !menu_english), where);
    show_status(line);
  }
  const char *fight = coop_pvp_message(!menu_english);
  if (fight) show_status(fight);
  const char *gift = coop_share_message();
  if (gift) show_status(gift);
  const char *news = coop_world_message();
  if (news) { show_status(news); fprintf(stderr, "multiplayer: %s\n", news); }
  name_to_send(coop_local.name);
  send_local();
}

static void coop_leave_game(void) {
  coop_world_reset();
  memset(&coop_local, 0, sizeof coop_local);
  name_to_send(coop_local.name);
  send_local();
}

// F11 / Cmd+F toggles fullscreen and remembers it
static bool window_key(SDL_Window *win, const SDL_KeyboardEvent *key) {
  if (!oracles_window_key(win, key)) return false;
  if (!key->repeat) { settings.fullscreen = !settings.fullscreen; settings_store(); }
  return true;
}

// Presses in the menus. A press counts once: what a worn contact, a controller that Windows shows twice, or one that also types
// keys adds within NAV_LOCK does nothing, nor does what was pressed for the page before. An up or down that is held goes on by itself.
enum { NAV_LOCK = 180, NAV_HOLD = 420, NAV_EVERY = 110, NAV_BUTTONS = 16 };
static struct {
  uint64_t at[NAV_BUTTONS], any_at;     // the last press that counted
  uint64_t closed_until, next;
  int held, last;               // held: the UiButton that repeats, -1: none
  int key, pad, axis;           // what holds it, else -1
} nav = {.held = -1, .last = -1, .key = -1, .pad = -1, .axis = -1};

// Times of the tests are in ticks, far closer together than a hand's. ORACLES_TEST_NAV has the locks on for them too.
static bool nav_free(void) {
  static int is = -1;
  if (is < 0) is = SDL_getenv("ORACLES_TEST_KEYS") && !SDL_getenv("ORACLES_TEST_NAV");
  return is;
}
// Another page or menu: what is still down belongs to the one before.
static void nav_page(void) {
  nav.held = -1;
  nav.closed_until = SDL_GetTicks() + NAV_LOCK;
}
static bool nav_press(const SDL_Event *ev, UiButton b) {
  if (nav_free()) return true;
  uint64_t now = SDL_GetTicks();
  bool arrow = b == UI_UP || b == UI_DOWN || b == UI_LEFT || b == UI_RIGHT, stick = ev->type == SDL_EVENT_GAMEPAD_AXIS_MOTION;
  if (now < nav.closed_until || (nav.at[b] && now - nav.at[b] < NAV_LOCK)) return false;
  // a stick pushed slantwise is one direction, not two
  if (stick && nav.last >= 0 && nav.last != (int)b && now - nav.any_at < NAV_LOCK) return false;
  nav.at[b] = now;
  if (arrow) { nav.any_at = now; nav.last = b; }
  nav.held = b == UI_UP || b == UI_DOWN ? (int)b : -1;
  nav.next = now + NAV_HOLD;
  nav.key = ev->type == SDL_EVENT_KEY_DOWN ? (int)ev->key.scancode : -1;
  nav.pad = ev->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN ? ev->gbutton.button : -1;
  nav.axis = stick ? ev->gaxis.axis : -1;
  return true;
}
static void nav_event(const SDL_Event *ev) {
  bool let_go = ev->type == SDL_EVENT_GAMEPAD_REMOVED || ev->type == SDL_EVENT_WINDOW_FOCUS_LOST ||
                (ev->type == SDL_EVENT_KEY_UP && (int)ev->key.scancode == nav.key) ||
                (ev->type == SDL_EVENT_GAMEPAD_BUTTON_UP && ev->gbutton.button == nav.pad) ||
                (ev->type == SDL_EVENT_GAMEPAD_AXIS_MOTION && ev->gaxis.axis == nav.axis && ev->gaxis.value > -12000 && ev->gaxis.value < 12000);
  if (let_go) nav.held = -1;
}
static void nav_tick(void) {
  uint64_t now = SDL_GetTicks();
  if (nav.held < 0 || !ui_layer || now < nav.next) return;
  nav.next = now + NAV_EVERY;
  push_button(nav.held);
}

static bool menu_event(const SDL_Event *ev, UiButton *b);
static bool menu_button(const SDL_Event *ev, UiButton *b) {
  if (gui_button_event && ev->type == gui_button_event) { *b = (UiButton)ev->user.code; return true; }
  if (ev->type == SDL_EVENT_KEY_DOWN && ev->key.repeat) return false;
  if (!menu_event(ev, b)) return false;
  return touch_pressed || nav_press(ev, *b);
}
static bool menu_event(const SDL_Event *ev, UiButton *b) {
  static const UiButton touch_buttons[ACTIONS] = {
    [ACT_UP] = UI_UP, [ACT_DOWN] = UI_DOWN, [ACT_LEFT] = UI_LEFT, [ACT_RIGHT] = UI_RIGHT,
    [ACT_A] = UI_ACCEPT, [ACT_START] = UI_ACCEPT, [ACT_B] = UI_BACK, [ACT_PAUSE] = UI_BACK,
  };
  for (int a = 0; a < ACTIONS; a++)
    if ((touch_pressed >> a & 1) && (a <= ACT_START || a == ACT_PAUSE)) { *b = touch_buttons[a]; return true; }
  if (ev->type == SDL_EVENT_KEY_DOWN) {
    switch (ev->key.scancode) {
    case SDL_SCANCODE_AC_BACK: *b = UI_BACK; return true;
    case SDL_SCANCODE_UP: *b = UI_UP; return true;
    case SDL_SCANCODE_DOWN: *b = UI_DOWN; return true;
    case SDL_SCANCODE_LEFT: *b = UI_LEFT; return true;
    case SDL_SCANCODE_RIGHT: *b = UI_RIGHT; return true;
    case SDL_SCANCODE_X: case SDL_SCANCODE_RETURN: case SDL_SCANCODE_KP_ENTER: case SDL_SCANCODE_SPACE: *b = UI_ACCEPT; return true;
    case SDL_SCANCODE_Z: case SDL_SCANCODE_ESCAPE: case SDL_SCANCODE_BACKSPACE: *b = UI_BACK; return true;
    default: return false;
    }
  }
  if (ev->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) {
    switch (ev->gbutton.button) {
    case SDL_GAMEPAD_BUTTON_DPAD_UP: *b = UI_UP; return true;
    case SDL_GAMEPAD_BUTTON_DPAD_DOWN: *b = UI_DOWN; return true;
    case SDL_GAMEPAD_BUTTON_DPAD_LEFT: *b = UI_LEFT; return true;
    case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: *b = UI_RIGHT; return true;
    case SDL_GAMEPAD_BUTTON_SOUTH: case SDL_GAMEPAD_BUTTON_START: *b = UI_ACCEPT; return true;
    case PAD_ANDROID_BACK: case SDL_GAMEPAD_BUTTON_EAST: case SDL_GAMEPAD_BUTTON_WEST: *b = UI_BACK; return true;
    default: return false;
    }
  }
  if (ev->type == SDL_EVENT_GAMEPAD_AXIS_MOTION && stick_pressed) {
    *b = stick_pressed & JOY_UP ? UI_UP : stick_pressed & JOY_DOWN ? UI_DOWN : stick_pressed & JOY_LEFT ? UI_LEFT : UI_RIGHT;
    return true;
  }
  return false;
}

static struct { SlotsMenu *menu; int tap; uint32_t stamp; } slots_ui;
static void slots_layer(const GuiFrame *f) { slots_ui.tap = gui_slots(slots_ui.menu, &gui_t, f, slots_ui.stamp); }

static int pick_slot_page(SDL_Window *win, SDL_Renderer *ren, SDL_Texture *tex, SlotsMenu *m, const uint8_t *game_rgb) {
  static uint8_t black[FB_W * FB_H * 3];
  slots_ui.menu = m;
  slots_ui.stamp++;
  for (;;) {
    test_keys();
    SDL_Event ev;
    while (poll_event(&ev)) {
      if (ev.type == SDL_EVENT_QUIT) return -2;
      if (ev.type == SDL_EVENT_KEY_DOWN && window_key(win, &ev.key)) continue;
      UiButton b;
      if (!menu_button(&ev, &b) || (ev.type == SDL_EVENT_KEY_DOWN && ev.key.repeat)) continue;
      int slot;
      MenuAction a = slots_press(m, b, &slot);
      if (a == MENU_PICK) return slot;
      if (a == MENU_BACK) return -1;
    }
    slots_ui.tap = GUI_NONE;
    present(ren, tex, game_rgb ? game_rgb : black);
    push_button(slots_ui.tap == GUI_BACK ? UI_BACK : slots_ui.tap >= 0 ? UI_ACCEPT : GUI_NONE);
    oracles_frame_wait();
  }
}

// A modal slot list; returns the slot, -1 for back, or -2 when the window is closed.
static int pick_slot(SDL_Window *win, SDL_Renderer *ren, SDL_Texture *tex, SlotsMenu *m, const uint8_t *game_rgb) {
  UiScope was = ui_enter(slots_layer, true);
  int slot = pick_slot_page(win, ren, tex, m, game_rgb);
  ui_leave(was);
  return slot;
}

static struct { ControlsMenu *menu; int tap, page; } controls_ui;
static void controls_layer(const GuiFrame *f) {
  controls_ui.tap = gui_controls(controls_ui.menu, &settings.bindings, key_name, pad_name, &gui_t, f, &controls_ui.page);
}

static bool run_controls_page(SDL_Window *win, SDL_Renderer *ren, SDL_Texture *tex, const uint8_t *game_rgb) {
  ControlsMenu m;
  controls_open(&m);
  controls_ui.menu = &m;
  m.pad_page = SDL_HasGamepad();
  for (;;) {
    test_keys();
    SDL_Event ev;
    while (poll_event(&ev)) {
      if (ev.type == SDL_EVENT_QUIT) return false;
      if (m.waiting) {
        if (ev.type == SDL_EVENT_KEY_DOWN && !ev.key.repeat) controls_capture_key(&m, &settings.bindings, (int)ev.key.scancode);
        else if (ev.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) controls_capture_pad(&m, &settings.bindings, ev.gbutton.button);
        else if (axis_down != NO_BINDING) {
          controls_capture_pad(&m, &settings.bindings, axis_down);
        }
        if (!m.waiting) settings_store();
        continue;
      }
      if (ev.type == SDL_EVENT_KEY_DOWN && window_key(win, &ev.key)) continue;
      UiButton b;
      if (!menu_button(&ev, &b) || (ev.type == SDL_EVENT_KEY_DOWN && ev.key.repeat)) continue;
      if (controls_press(&m, &settings.bindings, b) == MENU_BACK) { settings_store(); return true; }
      settings_store();
    }
    controls_ui.tap = controls_ui.page = GUI_NONE;
    present(ren, tex, game_rgb ? game_rgb : page_black);
    if (controls_ui.tap == GUI_BACK && m.waiting) m.waiting = false;      // a finger can't press a key: Back cancels
    else if (controls_ui.tap == GUI_BACK) push_button(UI_BACK);
    else if (controls_ui.tap >= 0) push_button(UI_ACCEPT);
    else if (controls_ui.page >= 0 && controls_ui.page != m.pad_page) push_button(UI_RIGHT);
    oracles_frame_wait();
  }
}

static bool run_controls(SDL_Window *win, SDL_Renderer *ren, SDL_Texture *tex, const uint8_t *game_rgb) {
  UiScope was = ui_enter(controls_layer, true);
  bool r = run_controls_page(win, ren, tex, game_rgb);
  ui_leave(was);
  return r;
}

static bool run_sync(SDL_Window *win, SDL_Renderer *ren, SDL_Texture *tex, const uint8_t *game_rgb);

static void wait_tick(SDL_Renderer *ren, SDL_Texture *tex, const uint8_t *rgb, bool *quit);

// A newer release, looked for once at start by a thread. ORACLES_TEST_RELEASE=<url> asks that URL
// instead of GitHub (even on a build without a version), and links and the restart are printed
// instead of opened and done.
static UpdateRelease update_rel;
static SDL_AtomicInt update_found;
static bool update_restart;

static const char *update_test(void) { return getenv("ORACLES_TEST_RELEASE"); }

// Running as an AppImage (the file itself, which the download replaces), else NULL.
static const char *update_appimage(void) {
#if !defined(_WIN32) && !defined(__ANDROID__)
  return getenv("APPIMAGE");
#else
  return NULL;
#endif
}

static int SDLCALL update_thread(void *data) {
  (void)data;
  char api[256];
  if (update_test()) snprintf(api, sizeof api, "%s", update_test());
  else snprintf(api, sizeof api, "https://api.github.com/repos/%s/releases/latest", ORACLES_RELEASES);
  const char *asset = update_appimage() ? "Oracles-linux-x86_64.AppImage" : RELEASE_ASSET;
  if (update_check(api, ORACLES_VERSION, asset, &update_rel)) SDL_SetAtomicInt(&update_found, 1);
  return 0;
}

static void update_start(void) {
  if (ORACLES_VERSION[0] || update_test()) SDL_DetachThread(SDL_CreateThread(update_thread, "update", NULL));
}

// The Version row's values, and the notice once the thread has found a release.
static void update_show(void) {
  snprintf(settings.version, sizeof settings.version, "%s", ORACLES_VERSION[0] ? ORACLES_VERSION : COOP_VERSION);
  if (SDL_GetAtomicInt(&update_found)) snprintf(settings.update, sizeof settings.update, "%.15s", update_rel.tag + (update_rel.tag[0] == 'v'));
}

static void update_poll(void) {
  if (!settings.update[0] && SDL_GetAtomicInt(&update_found)) update_show();
}

#ifndef _WIN32
static struct { HttpResponse res; SDL_AtomicInt done; } update_dl;

static int SDLCALL update_download_thread(void *data) {
  (void)data;
  http_download(update_rel.url, &update_dl.res);
  SDL_SetAtomicInt(&update_dl.done, 1);
  return 0;
}

// Downloads the release's AppImage over the running one, the wait shown meanwhile. On success the
// app quits and main starts the new file.
static bool update_appimage_install(SDL_Renderer *ren, SDL_Texture *tex, const uint8_t *rgb, const char *path) {
  static char msg[40];
  snprintf(msg, sizeof msg, "Updating to %s", settings.update);
  SDL_SetAtomicInt(&update_dl.done, 0);
  SDL_Thread *t = SDL_CreateThread(update_download_thread, "download", NULL);
  if (!t) return false;
  bool quit = false;
  waiting = msg;
  while (!SDL_GetAtomicInt(&update_dl.done)) wait_tick(ren, tex, rgb, &quit);
  waiting = NULL;
  SDL_WaitThread(t, NULL);
  HttpResponse *res = &update_dl.res;
  char err[64] = "";
  bool ok = res->status == 200 && update_install(path, res->body, res->size, update_rel.sha256, err, sizeof err);
  if (!ok && !err[0]) snprintf(err, sizeof err, "%s", res->error[0] ? res->error : "download failed");
  http_response_free(res);
  if (!ok) {
    fprintf(stderr, "update failed: %s\n", err);
    char line[40];
    snprintf(line, sizeof line, "Update failed: %s", err);
    show_status(line);
  }
  update_restart = ok;
  if (ok || quit) SDL_PushEvent(&(SDL_Event){.type = SDL_EVENT_QUIT});
  return ok;
}
#endif

// The notice and the Version row: an AppImage updates itself; anything else (or an AppImage that
// could not) opens this system's file in the release.
static void update_open(SDL_Renderer *ren, SDL_Texture *tex, const uint8_t *rgb) {
#ifndef _WIN32
  const char *appimage = update_appimage();
  if (appimage && update_rel.url[0] && update_rel.sha256[0] && update_appimage_install(ren, tex, rgb, appimage)) return;
#endif
  char url[300];
  if (update_rel.url[0] && (update_test() || !strncmp(update_rel.url, "https://github.com/", 19))) snprintf(url, sizeof url, "%s", update_rel.url);
  else snprintf(url, sizeof url, "https://github.com/%s/releases/tag/%s", ORACLES_RELEASES, update_rel.tag);
  if (update_test()) fprintf(stderr, "open %s\n", url);
  else if (!SDL_OpenURL(url)) fprintf(stderr, "could not open %s: %s\n", url, SDL_GetError());
}

static void copy_error_log(void) {
  error_log_refresh();
  if (!settings.error_log) { show_status(TR("Kein Fehlerprotokoll vorhanden", "No error log available")); return; }
  if (SDL_SetClipboardText(error_report)) show_status(TR("Fehlerprotokoll kopiert", "Error log copied"));
  else {
    fprintf(stderr, "copy error log: %s\n", SDL_GetError());
    show_status(TR("Das Fehlerprotokoll ließ sich nicht kopieren", "Couldn't copy the error log"));
  }
}

static struct { int sel, tap; } error_ui;
static void error_layer(const GuiFrame *f) {
  error_ui.tap = gui_error(&error_ui.sel, ORACLES_RELEASES[0] != 0, settings.error_log, &gui_t, f);
}

static bool run_error(SDL_Window *win, SDL_Renderer *ren, SDL_Texture *tex) {
  static const uint8_t rgb[FB_W * FB_H * 3];
  error_log_refresh();
  error_ui.sel = settings.error_log ? ERROR_COPY : ERROR_ISSUE;
  UiScope was = ui_enter(error_layer, true);
  bool done = false, quit = false;
  while (!done && !quit) {
    test_keys();
    SDL_Event ev;
    while (poll_event(&ev)) {
      if (ev.type == SDL_EVENT_QUIT) { quit = true; break; }
      if (ev.type == SDL_EVENT_KEY_DOWN && window_key(win, &ev.key)) continue;
      UiButton b;
      if (!menu_button(&ev, &b)) continue;
      if (b == UI_BACK) { done = true; break; }
      if (b == UI_UP || b == UI_DOWN) {
        int dir = b == UI_UP ? -1 : 1;
        do error_ui.sel = (error_ui.sel + dir + ERROR_ACTIONS) % ERROR_ACTIONS;
        while (error_ui.sel == ERROR_COPY && !settings.error_log);
      }
      if (b != UI_ACCEPT) continue;
      if (error_ui.sel == ERROR_BACK) { done = true; break; }
      if (error_ui.sel == ERROR_COPY) copy_error_log();
      if (error_ui.sel == ERROR_ISSUE && ORACLES_RELEASES[0] && !SDL_OpenURL("https://github.com/" ORACLES_RELEASES "/issues/new"))
        show_status(TR("GitHub ließ sich nicht öffnen", "Couldn't open GitHub"));
    }
    if (done || quit) break;
    error_ui.tap = GUI_NONE;
    present(ren, tex, rgb);
    if (error_ui.tap >= 0) { error_ui.sel = error_ui.tap; push_button(UI_ACCEPT); }
    oracles_frame_wait();
  }
  ui_leave(was);
  return !quit;
}

static struct { int tap, selected; bool playing; char status[128]; ModInfo info[2]; ModInstalled installed[MODS_MAX]; int installed_count; } mods_ui;
static void mods_layer(const GuiFrame *f) {
  bool enabled[] = {settings.essence_tracker, settings.d1_randomizer};
  mods_ui.tap = gui_mods(mods_ui.info, enabled, mods_ui.selected, mods_ui.playing, mods_ui.installed, mods_ui.installed_count, mods_ui.status, &gui_t, f);
}

static bool run_mods(SDL_Window *win, SDL_Renderer *ren, SDL_Texture *tex, const uint8_t *game_rgb) {
  static const uint8_t black[FB_W * FB_H * 3];
  mods_ui.info[0] = mods_official_tracker_info();
  mods_ui.info[1] = mods_official_randomizer_info();
  mods_ui.selected = 0;
  mods_ui.playing = game_rgb != NULL;
  char dir[1200];
  snprintf(dir, sizeof dir, "%smods", app_cache);
  mods_ui.installed_count = mods_scan_installed(dir, mods_ui.installed, MODS_MAX);
  mods_ui.status[0] = 0;
  for (int i = 0; i < mods_count(); i++)
    if ((!strcmp(mods_id(i), "essence-tracker") || !strcmp(mods_id(i), "d1-randomizer")) && !mods_enabled(i))
      snprintf(mods_ui.status, sizeof mods_ui.status, "%s", mods_error(i));
  UiScope was = ui_enter(mods_layer, true);
  bool done = false, quit = false;
  while (!done && !quit) {
    test_keys();
    SDL_Event ev;
    while (poll_event(&ev)) {
      if (ev.type == SDL_EVENT_QUIT) { quit = true; break; }
      if (ev.type == SDL_EVENT_KEY_DOWN && window_key(win, &ev.key)) continue;
      UiButton b;
      if (!menu_button(&ev, &b)) continue;
      if (b == UI_BACK) { done = true; break; }
      if (b == UI_UP || b == UI_DOWN) mods_ui.selected = 1 - mods_ui.selected;
      if (b == UI_ACCEPT || b == UI_LEFT || b == UI_RIGHT) {
        if (mods_ui.selected == 0) settings.essence_tracker = !settings.essence_tracker;
        else settings.d1_randomizer = !settings.d1_randomizer;
        settings_store();
      }
    }
    if (done || quit) break;
    mods_ui.tap = GUI_NONE;
    present(ren, tex, game_rgb ? game_rgb : black);
    if (mods_ui.tap == GUI_BACK) push_button(UI_BACK);
    else if (mods_ui.tap >= 0 && mods_ui.tap < 2) { mods_ui.selected = mods_ui.tap; push_button(UI_ACCEPT); }
    oracles_frame_wait();
  }
  ui_leave(was);
  return !quit;
}

static struct { SettingsMenu *menu; GuiSettingsTap tap; bool back; } settings_ui;
static void settings_layer(const GuiFrame *f) { settings_ui.back = gui_settings(settings_ui.menu, &settings, settings.sync_label, &gui_t, f, &settings_ui.tap); }

// A settings tap: a volume bar sets the volume through the same Right press a key would give.
static void push_settings_tap(const GuiSettingsTap *tap) {
  if (tap->volume >= 1) { settings.volume = tap->volume - 1; push_button(UI_RIGHT); }
  else if (tap->row >= 0) push_button(tap->button);
}

static AchievementMenu achievement_menu;

static void achievement_layer(const GuiFrame *f) {
  achievement_menu.tap = gui_achievements(&achievement_menu, &gui_t, f);
}

static bool run_achievements(SDL_Window *win, SDL_Renderer *ren, SDL_Texture *tex, const uint8_t *rgb, bool account) {
  UiScope was = ui_enter(achievement_layer, true);
  AchievementMenu *m = &achievement_menu;
  *m = (AchievementMenu){.account = account, .input.editing = -1, .tap = GUI_NONE, .renderer = ren};
  bool quit = false, done = false;
  while (!done && !quit) {
    test_keys();
    SDL_Event ev;
    while (poll_event(&ev)) {
      if (ev.type == SDL_EVENT_QUIT) { quit = true; break; }
      if (ra_input(&m->input, win, &ev)) {
        m->sel = SDL_max(0, m->input.editing);
        continue;
      }
      UiButton b;
      if (!menu_button(&ev, &b) || (ev.type == SDL_EVENT_KEY_DOWN && ev.key.repeat)) continue;
      bool signed_in = ra_username() != NULL;
      int count = !signed_in ? 3 : account ? 1 : ra_list()->count;
      if (b == UI_BACK) { done = true; break; }
      if (ra_busy()) continue;
      if (b == UI_UP || b == UI_DOWN) {
        ra_edit(&m->input, win, -1);
        if (count) m->sel = (m->sel + (b == UI_DOWN ? 1 : count-1)) % count;
      } else if (b == UI_ACCEPT) {
        if (!signed_in && m->sel < 2) ra_edit(&m->input, win, m->sel);
        else if (!signed_in) {
          ra_submit(&m->input, win);
          m->sel = SDL_max(0, m->input.editing);
        } else if (account) ra_logout();
        else if (ra_can_retry()) ra_retry();
      }
    }
    if (quit || done) break;
    if ((ra_busy() || ra_username()) && m->input.editing >= 0) {
      ra_edit(&m->input, win, -1);
      SDL_memset(&m->input, 0, sizeof m->input);
      m->input.editing = -1;
    }
    present(ren, tex, rgb);
    if (m->tap == GUI_BACK) push_button(UI_BACK);
    else if (m->tap >= 0) { m->sel = m->tap; push_button(UI_ACCEPT); }
    oracles_frame_wait();
  }
  ra_edit(&m->input, win, -1);
  SDL_memset(m, 0, sizeof *m);
  ui_leave(was);
  return !quit;
}

static bool run_settings_page(SDL_Window *win, SDL_Renderer *ren, SDL_Texture *tex, const uint8_t *game_rgb, SDL_AudioStream *audio) {
  SettingsMenu m;
  settings_menu_open(&m, ON_PHONE);
  settings_ui.menu = &m;
  error_log_refresh();
  for (;;) {
    test_keys();
    update_poll();
    SDL_Event ev;
    while (poll_event(&ev)) {
      if (ev.type == SDL_EVENT_QUIT) return false;
      if (ev.type == SDL_EVENT_KEY_DOWN && window_key(win, &ev.key)) continue;
      UiButton b;
      if (!menu_button(&ev, &b)) continue;
      SettingsRow row;
      WidescreenMode was_wide = settings.widescreen;
      bool was_full = settings.fullscreen, was_portable = settings.portable;
      MenuAction a = settings_press(&m, &settings, b, &row);
      if (m.other_language) { m.other_language = false; menu_language_set(!menu_english); }
      if (settings.portable != was_portable) portable_switched();
      if (a == MENU_BACK) { settings_store(); return true; }
      if (a == MENU_PICK && row == SET_MODS && !run_mods(win, ren, tex, game_rgb)) return false;
      if (a == MENU_PICK && row == SET_CONTROLS && !run_controls(win, ren, tex, game_rgb)) return false;
      if (a == MENU_PICK && row == SET_ACHIEVEMENTS && !run_achievements(win, ren, tex, game_rgb, true)) return false;
      if (a == MENU_PICK && row == SET_SYNC && !run_sync(win, ren, tex, game_rgb)) return false;
      if (a == MENU_PICK && row == SET_VERSION) update_open(ren, tex, game_rgb);
      if (a == MENU_PICK && row == SET_ERROR_LOG) copy_error_log();
      if (settings.fullscreen != was_full) apply_window_settings(win);
      if (settings.widescreen != was_wide) fit_window_to_picture(win);
      if (audio) SDL_SetAudioStreamGain(audio, volume_gain(false));
      apply_game_settings(win);
      settings_store();
    }
    settings_ui.back = false;
    settings_ui.tap.row = settings_ui.tap.volume = GUI_NONE;
    present(ren, tex, game_rgb);
    if (settings_ui.back) push_button(UI_BACK);
    else push_settings_tap(&settings_ui.tap);
    oracles_frame_wait();
  }
}

static bool run_settings(SDL_Window *win, SDL_Renderer *ren, SDL_Texture *tex, const uint8_t *game_rgb, SDL_AudioStream *audio) {
  UiScope was = ui_enter(settings_layer, true);
  bool ok = run_settings_page(win, ren, tex, game_rgb, audio);
  ui_leave(was);
  return ok;
}

// Save sync (server in its own repository, save-sync-server): this device's code and server, and
// what the last sync did.
static SyncConfig sync_cfg;
static char sync_status_line[24];
static bool both_worlds;        // the other game is loaded beside it, so its files don't either

static void sync_label_update(void) {
  if (sync_cfg.code[0]) snprintf(settings.sync_label, sizeof settings.sync_label, "..%s", sync_cfg.code + 12);
  else settings.sync_label[0] = 0;
}

// settings.ini as it is on disk (at start, and after a sync brought another device's)
static void settings_reload(SDL_Window *win) {
  settings_default(&settings);
  size_t n;
  char *text = (char *)oracles_read_file(settings_path, &n);
  char *z = text ? realloc(text, n + 1) : NULL;
  if (z) { z[n] = 0; settings_parse(&settings, z); free(z); } else free(text);
  sync_label_update();
  update_show();
  error_log_refresh();
  settings.portable = portable_marked();
  apply_window_settings(win);
  apply_game_settings(win);
}

// One frame of the wait over what is on screen, before a call that blocks (it stays up through it).
static void wait_shown(SDL_Renderer *ren, SDL_Texture *tex, const uint8_t *rgb, const char *msg) {
  waiting = msg;
  present(ren, tex, rgb);
}

// One frame of a sync wait: input is dropped, but closing the window is kept for after.
static void wait_tick(SDL_Renderer *ren, SDL_Texture *tex, const uint8_t *rgb, bool *quit) {
  test_keys();
  SDL_Event ev;
  while (poll_event(&ev))
    if (ev.type == SDL_EVENT_QUIT) *quit = true;
  present(ren, tex, rgb);
  oracles_frame_wait();
}

// Waits over the open page until the sync thread has finished one sync of `game` (HTTP gives up
// after 30 seconds).
static bool sync_blocking(SDL_Renderer *ren, SDL_Texture *tex, const uint8_t *rgb, const char *game, SyncResult *r) {
  if (!sync_cfg.code[0]) return false;
  SyncResult earlier;
  bool quit = false;
  waiting = "Syncing";
  while (sync_busy()) wait_tick(ren, tex, rgb, &quit);
  sync_poll(&earlier);
  bool started = sync_start(&sync_cfg, app_cache, game);
  while (started && !sync_poll(r)) wait_tick(ren, tex, rgb, &quit);
  waiting = NULL;
  if (quit) SDL_PushEvent(&(SDL_Event){.type = SDL_EVENT_QUIT});
  return started;
}

static void side_fill(ConflictSide *side, const char *label, const char *game, const char *name, const uint8_t *data, size_t n, const uint8_t *thumb, size_t tn) {
  snprintf(side->label, sizeof side->label, "%s", label);
  if (!data) { side->missing = true; return; }
  if (!strcmp(name, "sram.sav")) { side->has_files = true; ui_read_files(data, n, is_ages(game), side->files); }
  if (thumb && tn == sizeof side->thumb) { side->has_thumb = true; memcpy(side->thumb, thumb, tn); }
}

// Each file that changed here and on the server: the player keeps one side. Returns false on quit.
static struct { ConflictView *view; int tap; } conflict_ui;
static void conflict_layer(const GuiFrame *f) { conflict_ui.tap = gui_conflict(conflict_ui.view, &gui_t, f); }

static bool run_conflicts_page(SDL_Renderer *ren, SDL_Texture *tex, const SyncResult *r) {
  static ConflictView v;
  conflict_ui.view = &v;
  for (int i = 0; i < r->choices; i++) {
    const SyncChoice *ch = &r->choice[i];
    bool state = !strncmp(ch->name, "state_", 6);
    char path[1300], thumb_name[40];
    snprintf(thumb_name, sizeof thumb_name, "%s.thumb", ch->name);
    size_t n = 0, tn = 0, rn = 0, rtn = 0;
    snprintf(path, sizeof path, "%s%s/%s", app_cache, ch->game, ch->name);
    uint8_t *mine = oracles_read_file(path, &n), *mine_thumb = NULL;
    if (state) { snprintf(path, sizeof path, "%s%s/%s", app_cache, ch->game, thumb_name); mine_thumb = oracles_read_file(path, &tn); }
    uint8_t *theirs = sync_fetch(&sync_cfg, ch->game, ch->name, &rn);
    uint8_t *theirs_thumb = state ? sync_fetch(&sync_cfg, ch->game, thumb_name, &rtn) : NULL;
    memset(&v, 0, sizeof v);
    const char *what = !strcmp(ch->name, "sram.sav") ? "save files" : !strcmp(ch->name, "state_auto") ? "resume" : NULL;
    if (what) snprintf(v.what, sizeof v.what, "%s %s", is_ages(ch->game) ? "Ages" : "Seasons", what);
    else snprintf(v.what, sizeof v.what, "%s slot %c", is_ages(ch->game) ? "Ages" : "Seasons", ch->name[6]);
    side_fill(&v.side[0], "This device", ch->game, ch->name, mine, n, mine_thumb, tn);
    v.side[0].time = (int64_t)ch->local_mtime * SDL_NS_PER_SECOND;
    side_fill(&v.side[1], ch->remote.device[0] ? ch->remote.device : "Other device", ch->game, ch->name, theirs, rn, theirs_thumb, rtn);
    v.side[1].time = (int64_t)ch->remote.updated * SDL_NS_PER_SECOND;
    free(mine); free(mine_thumb); free(theirs); free(theirs_thumb);
    test_mark("conflict");
    for (bool decided = false; !decided;) {
      test_keys();
      SDL_Event ev;
      while (poll_event(&ev)) {
        if (ev.type == SDL_EVENT_QUIT) return false;
        UiButton b;
        if (!menu_button(&ev, &b) || (ev.type == SDL_EVENT_KEY_DOWN && ev.key.repeat)) continue;
        MenuAction a = conflict_press(&v, b);
        if (a == MENU_BACK) decided = true;
        if (a == MENU_PICK) {
          wait_shown(ren, tex, page_black, "Syncing");
          bool kept = sync_resolve(&sync_cfg, app_cache, ch, v.sel == 0);
          waiting = NULL;
          show_status(kept ? "Kept" : "Sync failed");
          decided = true;
        }
      }
      conflict_ui.tap = GUI_NONE;
      present(ren, tex, page_black);
      push_button(conflict_ui.tap == GUI_BACK ? UI_BACK : conflict_ui.tap >= 0 ? UI_ACCEPT : GUI_NONE);
      oracles_frame_wait();
    }
  }
  return true;
}

static bool run_conflicts(SDL_Renderer *ren, SDL_Texture *tex, const SyncResult *r) {
  UiScope was = ui_enter(conflict_layer, true);
  bool ok = run_conflicts_page(ren, tex, r);
  ui_leave(was);
  return ok;
}

// Toasts the outcome, loads settings that came from elsewhere, and asks about conflicts.
static bool sync_finished(SDL_Window *win, SDL_Renderer *ren, SDL_Texture *tex, const SyncResult *r) {
  if (r->settings_changed) settings_reload(win);
  SDL_DateTime dt;
  SDL_Time now;
  bool clock = SDL_GetCurrentTime(&now) && SDL_TimeToDateTime(now, &dt, true);
  if (!r->ok) {
    fprintf(stderr, "sync failed: %s\n", r->error);
    snprintf(sync_status_line, sizeof sync_status_line, "Sync failed");
    if (sync_failures() == 1) show_status("Sync failed");         // not again for every retry
    return true;
  }
  if (r->error[0]) fprintf(stderr, "sync: %s\n", r->error);
  else test_mark("synced");
  if (clock) snprintf(sync_status_line, sizeof sync_status_line, "Synced at %02d:%02d", dt.hour, dt.minute);
  if (r->uploaded || r->downloaded) show_status("Synced");
  return !r->choices || run_conflicts(ren, tex, r);
}

// The sync page: the code, a new account, entering a code from another device, sync now, off.
static struct { SyncMenu *menu; CodeEntry *code; bool reveal; int tap; } sync_ui;
static void sync_layer(const GuiFrame *f) {
  if (sync_ui.code) sync_ui.tap = gui_code(sync_ui.code, &gui_t, f);
  else sync_ui.tap = gui_sync(sync_ui.menu, &gui_t, f, &sync_ui.reveal);
}

static bool run_sync_page(SDL_Window *win, SDL_Renderer *ren, SDL_Texture *tex, const uint8_t *game_rgb) {
  SyncMenu m;
  sync_ui.menu = &m;
  sync_ui.code = NULL;
  sync_ui.reveal = false;
  if (!game_rgb) game_rgb = page_black;
  char code[20] = "";
  // what SYNC NOW covers: every game, or during play every game but the running one
  const char *scope = !playing ? SYNC_ALL_GAMES : both_worlds ? NULL : rom_id(app_cache, !is_ages(playing));
#define REOPEN() do { code[0] = 0; if (sync_cfg.code[0]) sync_format_code(sync_cfg.code, code); \
    syncmenu_open(&m, sync_cfg.code[0] != 0, code, sync_status_line); } while (0)
  REOPEN();
  for (;;) {
    test_keys();
    SDL_Event ev;
    while (poll_event(&ev)) {
      if (ev.type == SDL_EVENT_QUIT) return false;
      if (ev.type == SDL_EVENT_KEY_DOWN && window_key(win, &ev.key)) continue;
      UiButton b;
      if (!menu_button(&ev, &b) || (ev.type == SDL_EVENT_KEY_DOWN && ev.key.repeat)) continue;
      SyncRow row;
      MenuAction a = syncmenu_press(&m, b, &row);
      if (a == MENU_BACK) return true;
      if (a != MENU_PICK) continue;
      bool new_code = false;
      if (row == SYNCROW_CREATE) {
        char nc[17], err[128];
        wait_shown(ren, tex, game_rgb, "Creating a code");
        bool made = sync_create_account(sync_cfg.url, nc, err, sizeof err);
        waiting = NULL;
        if (made) { memcpy(sync_cfg.code, nc, 17); new_code = true; }
        else { fprintf(stderr, "sync: %s\n", err); show_status("Couldn't create a code"); }
      } else if (row == SYNCROW_ENTER) {
        CodeEntry e;
        codeentry_open(&e, sync_cfg.code);
        sync_ui.code = &e;
        // typing: the phone's number pad, or the keyboard's digits; each fills the box and moves on
        SDL_PropertiesID props = SDL_CreateProperties();
        SDL_SetNumberProperty(props, SDL_PROP_TEXTINPUT_TYPE_NUMBER, SDL_TEXTINPUT_TYPE_NUMBER);
        SDL_StartTextInputWithProperties(win, props);
        bool quit = false;
        for (bool done = false; !done && !quit;) {
          test_keys();
          while (poll_event(&ev)) {
            if (ev.type == SDL_EVENT_QUIT) { quit = true; break; }
            if (ev.type == SDL_EVENT_TEXT_INPUT) {
              for (const char *c = ev.text.text; *c; c++)
                if (*c >= '0' && *c <= '9') { e.digits[e.pos] = *c; if (e.pos < 15) e.pos++; }
              continue;
            }
            if (!menu_button(&ev, &b) || (ev.type == SDL_EVENT_KEY_DOWN && ev.key.repeat)) continue;
            MenuAction ea = codeentry_press(&e, b);
            if (ea == MENU_BACK) done = true;
            if (ea == MENU_PICK) { memcpy(sync_cfg.code, e.digits, 17); new_code = done = true; }
          }
          sync_ui.tap = GUI_NONE;
          present(ren, tex, game_rgb);
          push_button(sync_ui.tap == GUI_BACK ? UI_BACK : sync_ui.tap == GUI_CONNECT ? UI_ACCEPT : GUI_NONE);
          oracles_frame_wait();
        }
        SDL_StopTextInput(win);
        SDL_DestroyProperties(props);
        sync_ui.code = NULL;
        if (quit) return false;
      } else if (row == SYNCROW_OFF) {
        sync_cfg.code[0] = 0;
        sync_config_store(&sync_cfg, app_cache);
        sync_label_update();
      }
      if (new_code) { sync_config_store(&sync_cfg, app_cache); sync_label_update(); }
      if (row == SYNCROW_NOW || new_code) {
        SyncResult r;
        if (sync_blocking(ren, tex, game_rgb, scope, &r) && !sync_finished(win, ren, tex, &r)) return false;
      }
      REOPEN();
    }
    sync_ui.tap = GUI_NONE;
    present(ren, tex, game_rgb);
    push_button(sync_ui.tap == GUI_BACK ? UI_BACK : sync_ui.tap >= 0 ? UI_ACCEPT : GUI_NONE);
    oracles_frame_wait();
  }
#undef REOPEN
}

static bool run_sync(SDL_Window *win, SDL_Renderer *ren, SDL_Texture *tex, const uint8_t *game_rgb) {
  UiScope was = ui_enter(sync_layer, true);
  bool r = run_sync_page(win, ren, tex, game_rgb);
  ui_leave(was);
  return r;
}

// The main menu's states: each game's four slots and its resume state, with their pictures.
static void home_scan(Home *h, const char *cache) {
  launcher_load(&h->l, cache);
  for (int g = 0; g < UI_GAMES; g++) {
    char dir[1100];
    snprintf(dir, sizeof dir, "%s%s", cache, rom_id(cache, g == UI_GAME_AGES));
    for (int i = 0; i < HOME_SLOTS; i++) slot_read(&h->slots[g][i], dir, i);
    slot_read(&h->resume[g], dir, SLOT_AUTO);
  }
  h->stamp++;
}

static struct { Home *home; SettingsMenu *settings; int button; GuiSettingsTap tap; } home_ui;
static void home_layer(const GuiFrame *f) {
  home_ui.button = gui_home(home_ui.home, &gui_t, f, home_ui.settings, &settings, settings.sync_label, &home_ui.tap);
}

// Both cartridges have 8 KiB of battery RAM. Read one extra byte so a state, oversized
// file or short read is rejected even when a document provider cannot report its size.
#define SAVE_BYTES 0x2000
static bool read_image(const char *path, void *data, size_t size) {
  SDL_IOStream *io = SDL_IOFromFile(path, "rb");
  if (!io) return false;
  uint8_t extra;
  bool ok = SDL_ReadIO(io, data, size) == size && SDL_ReadIO(io, &extra, 1) == 0 &&
            SDL_GetIOStatus(io) == SDL_IO_STATUS_EOF;
  return SDL_CloseIO(io) && ok;
}

static bool write_image(const char *path, const void *data, size_t size) {
  SDL_IOStream *io = SDL_IOFromFile(path, "wb");
  if (!io) return false;
  bool ok = SDL_WriteIO(io, data, size) == size && SDL_FlushIO(io);
  return SDL_CloseIO(io) && ok;
}

// Finish the new image alongside the destination before replacing the previous file.
static bool replace_image(const char *path, const void *data, size_t size) {
  char tmp[1400];
  snprintf(tmp, sizeof tmp, "%s.tmp", path);
  if (write_image(tmp, data, size) && SDL_RenamePath(tmp, path)) return true;
  SDL_RemovePath(tmp);
  return false;
}

static bool confirm_import(SDL_Window *win, const char *title, const char *text, const char *accept) {
  SDL_MessageBoxButtonData buttons[] = {
    {SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT | SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, 0, "Cancel"}, {0, 1, accept}
  };
  SDL_MessageBoxData box = {.window = win, .title = title, .message = text, .numbuttons = 2, .buttons = buttons};
  int selected;
  return SDL_ShowMessageBox(&box, &selected) && selected == 1;
}

static bool confirm_save_import(SDL_Window *win, bool ages, bool restore) {
  char text[230];
  snprintf(text, sizeof text, "%s all three in-game save slots for Oracle of %s? %s",
           restore ? "Restore" : "Replace", ages ? "Ages" : "Seasons",
           restore ? "This brings back the save from before your last import." :
                     "If you already have a save, you can restore it from this menu.");
  return confirm_import(win, restore ? "Restore previous save" : "Import save", text, restore ? "Restore" : "Import");
}

static void transfer_save(SDL_Window *win, const char *cache, const char *game, LaunchAction action) {
  static const SDL_DialogFileFilter filter = {"Game Boy Color save", "sav"};
  bool ages = is_ages(game), restore = action == LAUNCH_RESTORE;
  char path[1300], backup[1300], name[64];
  snprintf(path, sizeof path, "%s%s/sram.sav", cache, game);
  snprintf(backup, sizeof backup, "%s%s/sram.before-import.sav", cache, game);
  uint8_t data[SAVE_BYTES], previous[SAVE_BYTES];
  UiFileInfo slots[UI_FILES];
  if (action == LAUNCH_EXPORT) {
    if (!read_image(path, data, sizeof data) || !ui_read_files(data, sizeof data, ages, slots)) {
      show_status(TR("Kein Spielstand zum Exportieren", "No saved game to export")); return;
    }
    snprintf(name, sizeof name, "Oracle of %s%s.sav", ages ? "Ages" : "Seasons", strstr(game, "-eu") ? " (Europe)" : "");
    const char *dest = pick_file(win, &filter, name);
    if (dest) show_status(write_image(dest, data, sizeof data) ? "Save exported" : "Couldn't write the export");
    return;
  }
  const char *source = restore ? backup : pick_file(win, &filter, NULL);
  if (!source) return;
  if (!read_image(source, data, sizeof data)) { show_status("Couldn't read an 8 KiB save"); return; }
  if (!restore && !ui_read_files(data, sizeof data, ages, slots)) {
    show_status(ages ? "No valid Ages save slots" : "No valid Seasons save slots"); return;
  }
  bool exists = file_exists(path);
  if (exists && !read_image(path, previous, sizeof previous)) { show_status("Couldn't read the current save"); return; }
  if (exists && !memcmp(data, previous, sizeof data)) { show_status("This save is already installed"); return; }
  if (!confirm_save_import(win, ages, restore)) return;
  if (!restore && exists && !replace_image(backup, previous, sizeof previous)) { show_status("Couldn't back up the current save"); return; }
  if (!replace_image(path, data, sizeof data)) { show_status("Couldn't replace the current save"); return; }
  show_status(restore ? "Previous save restored" : "Save imported");
}

// A transfer identifies the ROM variant and includes the slot preview. The digest covers
// everything before it; trailing C struct padding is never part of the file format.
typedef struct {
  char magic[8], game[16];
  BootState state;
  uint8_t thumb[UI_H * UI_W * 3], digest[20];
} StateTransfer;
#define TRANSFER_BYTES (offsetof(StateTransfer, digest) + 20)

static bool pack_slot(StateTransfer *t, const char *dir, const char *game, int slot) {
  char path[1300];
  slot_path(path, sizeof path, dir, slot, "");
  if (!read_image(path, &t->state, sizeof t->state) || !oracles_state_header_valid(&t->state.header)) return false;
  memcpy(t->magic, "ORCLXFR1", sizeof t->magic);
  SDL_zeroa(t->game);
  SDL_strlcpy(t->game, game, sizeof t->game);
  oracles_detach_state(&t->state.gb);
  slot_path(path, sizeof path, dir, slot, ".thumb");
  if (!read_image(path, t->thumb, sizeof t->thumb)) framebuffer_to_rgb(t->state.gb.framebuffer, t->thumb);
  sha1((const uint8_t *)t, offsetof(StateTransfer, digest), t->digest);
  return true;
}

static const char *read_state_transfer(StateTransfer *t, const char *path, const char *game) {
  if (!read_image(path, t, TRANSFER_BYTES) || memcmp(t->magic, "ORCLXFR1", 8) ||
      !oracles_state_header_valid(&t->state.header)) return "Incompatible save state";
  uint8_t digest[20];
  sha1((const uint8_t *)t, offsetof(StateTransfer, digest), digest);
  if (memcmp(digest, t->digest, sizeof digest)) return "Damaged save state";
  if (strncmp(t->game, game, sizeof t->game)) return "State is for another game or region";
  if (t->state.gb.eram_size != SAVE_BYTES) return "Invalid cartridge RAM size";
  return NULL;
}

static bool backup_state(const char *dir, const char *game, int slot, const char *backup) {
  StateTransfer *old = malloc(sizeof *old);
  bool ok = old && pack_slot(old, dir, game, slot) && replace_image(backup, old, TRANSFER_BYTES);
  free(old);
  return ok;
}

static const char *transfer_slot(SDL_Window *win, const char *dir, const char *game, int slot,
                                 SlotMode mode, StateTransfer *t) {
  static const SDL_DialogFileFilter filter = {"Oracles save state", "orstate"};
  char path[1300], backup[1300], name[96];
  slot_path(path, sizeof path, dir, slot, "");
  slot_path(backup, sizeof backup, dir, slot, ".before-import");
  if (mode == SLOT_EXPORT) {
    if (!pack_slot(t, dir, game, slot)) return "Couldn't read this save state";
    char label[16] = "Resume";
    if (slot != SLOT_AUTO) snprintf(label, sizeof label, "Slot %d", slot + 1);
    snprintf(name, sizeof name, "Oracle of %s%s - %s.orstate", is_ages(game) ? "Ages" : "Seasons",
             strstr(game, "-eu") ? " (Europe)" : "", label);
    const char *dest = pick_file(win, &filter, name);
    if (!dest) return NULL;
    return write_image(dest, t, TRANSFER_BYTES) ? "Save state exported" : "Couldn't write the export";
  }
  bool restore = mode == SLOT_RESTORE;
  const char *source = restore ? backup : pick_file(win, &filter, NULL);
  if (!source) return NULL;
  const char *error = read_state_transfer(t, source, game);
  if (error) return error;
  if (file_exists(path)) {
    char message[180];
    snprintf(message, sizeof message, "Replace the state in slot %d? %s", slot + 1,
             restore ? "This brings back the state from before your last import." :
                       "You can restore its previous state from the Save files menu.");
    if (!confirm_import(win, restore ? "Restore previous state" : "Import save state", message, restore ? "Restore" : "Import")) return NULL;
    if (!restore && !backup_state(dir, game, slot, backup)) return "Couldn't back up the current state";
  }
  if (!replace_image(path, &t->state, sizeof t->state)) return "Couldn't replace the save state";
  slot_path(path, sizeof path, dir, slot, ".thumb");
  if (!replace_image(path, t->thumb, sizeof t->thumb)) {
    SDL_RemovePath(path);
    return "State saved without its preview";
  }
  return restore ? "Previous state restored" : "Save state imported";
}

static bool transfer_state(SDL_Window *win, SDL_Renderer *ren, SDL_Texture *tex, const char *cache,
                           const char *game, SlotMode mode, const uint8_t *rgb) {
  static SlotsMenu menu;
  char dir[1100], path[1300];
  snprintf(dir, sizeof dir, "%s%s", cache, game);
  StateTransfer *t = malloc(sizeof *t);
  if (!t) { show_status("Out of memory"); return true; }
  slots_scan(&menu, dir);
  if (mode == SLOT_EXPORT) slot_read(&menu.slots[SLOT_AUTO], dir, SLOT_AUTO);
  if (mode == SLOT_RESTORE) {
    for (int i = 0; i < UI_SLOTS; i++) {
      UiSlot *slot = &menu.slots[i];
      slot_path(path, sizeof path, dir, i, ".before-import");
      SDL_PathInfo info;
      slot->used = SDL_GetPathInfo(path, &info) && !read_state_transfer(t, path, game);
      if (slot->used) { slot->time = info.modify_time; memcpy(slot->thumb, t->thumb, sizeof slot->thumb); }
    }
  }
  slots_open(&menu, mode);
  int slot = pick_slot(win, ren, tex, &menu, rgb);
  if (slot >= 0) {
    const char *message = transfer_slot(win, dir, game, slot, mode, t);
    if (message) show_status(message);
  }
  free(t);
  return slot != -2;
}

// Runs the main menu until a game is chosen (true) or the player quits (false).
static bool run_multiplayer(SDL_Window *win, SDL_Renderer *ren, SDL_Texture *tex, const uint8_t *game_rgb);

static bool left_home;                  // the launcher was left with Back, not the window closed
static bool run_home(SDL_Window *win, SDL_Renderer *ren, SDL_Texture *tex, const char *cache, char *game_out, int *file_out, bool *file_used, int *slot_out) {
  static Home h;
  static uint8_t rgb[UI_W * UI_H * 3];          // under the page; also what the sync wait shows
  // No ROM yet is not a special case: the menu opens as usual and its Add ROM row asks for one,
  // rather than a file dialog appearing over nothing on first launch.
  home_scan(&h, cache);
  error_log_refresh();
  home_init(&h, UI_GAME_SEASONS);
  static SettingsMenu settings_menu;
  settings_menu_open(&settings_menu, ON_PHONE);
  home_ui.home = &h;
  home_ui.settings = &settings_menu;
  if (sync_cfg.code[0] && !sync_busy()) sync_start(&sync_cfg, cache, SYNC_ALL_GAMES);
  for (;;) {
    test_keys();
    SyncResult synced;
    if (sync_poll(&synced)) {
      if (!sync_finished(win, ren, tex, &synced)) return false;
      home_scan(&h, cache);
    }
    if (sync_cfg.code[0] && sync_should_retry()) sync_start(&sync_cfg, cache, SYNC_ALL_GAMES);
    update_poll();
    SDL_Event ev;
    while (poll_event(&ev)) {
      if (ev.type == SDL_EVENT_QUIT) return false;
      if (ev.type == SDL_EVENT_KEY_DOWN && window_key(win, &ev.key)) continue;
      if (ev.type == SDL_EVENT_KEY_DOWN && ev.key.scancode == SDL_SCANCODE_F6 && !ev.key.repeat) {
        if (!run_multiplayer(win, ren, tex, NULL)) return false;
        if (run_request.pending) return true;
        continue;
      }
      UiButton b;
      if (!menu_button(&ev, &b) || (ev.type == SDL_EVENT_KEY_DOWN && ev.key.repeat)) continue;
      LaunchResult r = home_press(&h, b);
      if (r.action == LAUNCH_QUIT) { left_home = true; return false; }
      if (r.action == LAUNCH_SETTINGS) {
        SettingsRow row;
        WidescreenMode was_wide = settings.widescreen;
        bool was_full = settings.fullscreen, was_portable = settings.portable;
        MenuAction sa = settings_press(&settings_menu, &settings, r.button, &row);
        if (settings_menu.other_language) { settings_menu.other_language = false; menu_language_set(!menu_english); }
        if (settings.portable != was_portable) portable_switched();
        if (sa == MENU_PICK && row == SET_MODS && !run_mods(win, ren, tex, NULL)) return false;
        if (sa == MENU_PICK && row == SET_CONTROLS && !run_controls(win, ren, tex, NULL)) return false;
        if (sa == MENU_PICK && row == SET_ACHIEVEMENTS && !run_achievements(win, ren, tex, NULL, true)) return false;
        if (sa == MENU_PICK && row == SET_SYNC) {
          if (!run_sync(win, ren, tex, NULL)) return false;
          home_scan(&h, cache);
        }
        if (sa == MENU_PICK && row == SET_VERSION) update_open(ren, tex, rgb);
        if (sa == MENU_PICK && row == SET_ERROR_LOG) copy_error_log();
        if (settings.fullscreen != was_full) apply_window_settings(win);
        if (settings.widescreen != was_wide) fit_window_to_picture(win);
        apply_game_settings(win);
        settings_store();
      }
      if (r.action >= LAUNCH_IMPORT && r.action <= LAUNCH_RESTORE_STATE) {
        // A background download may be replacing the same file. Finish it before the transfer.
        bool quit = false;
        if (sync_busy()) waiting = "Finishing sync";
        while (sync_busy() && !quit) wait_tick(ren, tex, rgb, &quit);
        waiting = NULL;
        if (quit || (sync_poll(&synced) && !sync_finished(win, ren, tex, &synced))) return false;
        const char *game = rom_id(cache, r.game == UI_GAME_AGES);
        if (r.action <= LAUNCH_RESTORE) transfer_save(win, cache, game, r.action);
        else {
          SlotMode mode = r.action == LAUNCH_IMPORT_STATE ? SLOT_IMPORT : r.action == LAUNCH_EXPORT_STATE ? SLOT_EXPORT : SLOT_RESTORE;
          if (!transfer_state(win, ren, tex, cache, game, mode, rgb)) return false;
        }
        home_scan(&h, cache);
      }
      if (r.action == LAUNCH_ADD_ROM) {
        char game[16];
        if (pick_rom(game, cache)) { home_scan(&h, cache); home_init(&h, is_ages(game) ? UI_GAME_AGES : UI_GAME_SEASONS); }
      }
      if (r.action == LAUNCH_PLAY && r.file == LAUNCH_SLOTS) {
        if (r.slot < 0) continue;
        *slot_out = r.slot;
      }
      if (r.action == LAUNCH_PLAY && sync_cfg.code[0]) {
        SyncResult pre;
        if (sync_blocking(ren, tex, rgb, rom_id(cache, r.game == UI_GAME_AGES), &pre) && !sync_finished(win, ren, tex, &pre)) return false;
        home_scan(&h, cache);
      }
      if (r.action == LAUNCH_PLAY) {
        strcpy(game_out, rom_id(cache, r.game == UI_GAME_AGES));
        *file_out = r.file;
        *file_used = r.file >= 0 && h.l.games[r.game].files[r.file].valid;
        return true;
      }
    }
    overlay_style(&h.l.games[h.l.game].theme);
    gui_theme(&gui_t, h.l.game == UI_GAME_AGES);
    home_ui.button = GUI_NONE;
    home_ui.tap.row = home_ui.tap.volume = GUI_NONE;
    present(ren, tex, rgb);
    if (home_ui.button == GUI_UPDATE) update_open(ren, tex, rgb);
    else if (home_ui.button >= 0) push_button(home_ui.button);
    else push_settings_tap(&home_ui.tap);
    oracles_frame_wait();
  }
}

static bool run_launcher(SDL_Window *win, SDL_Renderer *ren, SDL_Texture *tex, const char *cache, char *game_out, int *file_out, bool *file_used, int *slot_out) {
  UiScope was = ui_enter(home_layer, true);
  bool ok = run_home(win, ren, tex, cache, game_out, file_out, file_used, slot_out);
  ui_leave(was);
  return ok;
}

// Boots straight into a save file: presses Start until the file select screen is up, moves the
// cursor to the file, then A (the file) and A (the text-speed prompt). Driven by the game's own
// file-select state, so the same inputs a player would give; any key cancels it. The European
// releases open their language screen (file-select mode 8) before the file menu the first time
// they start: that choice is the player's, so the driver waits there at normal speed, the player's
// keys going to the game, and carries on once the file menu is up.
typedef enum { BOOT_OFF, BOOT_TO_FILE_SELECT, BOOT_MOVE, BOOT_SELECT, BOOT_TEXT_SPEED, BOOT_LANGUAGE } BootPhase;
typedef struct { BootPhase phase; int file; bool open_file; uint64_t since; bool create; } BootDriver;        // create: make the file first, with own.letters as its name

// wThreadStateBuffer+6/+7 ($c2e6/$c2e7) in both games: the intro stage and the title screen's state
#define INTRO_STAGE 0x2e6
#define INTRO_VAR 0x2e7
#define FS_MODE(gb) ((gb)->wram[0][wFileSelect_mode & 0xfff])
#define FS_MODE2(gb) ((gb)->wram[0][wFileSelect_mode2 & 0xfff])
#define FS_CURSOR(gb) ((gb)->wram[0][wFileSelect_cursorPos & 0xfff])
#define FS_MODE_LANGUAGE 8

static uint8_t boot_input(GB *gb, BootDriver *d, uint64_t frame) {
  bool pulse = (frame / 6) % 2 == 0;
  bool choosing = FS_MODE(gb) == 1 && FS_MODE2(gb) == 1;
  if (frame - d->since > 3600) { d->phase = BOOT_OFF; return 0; }
  switch (d->phase) {
  case BOOT_OFF: return 0;
  case BOOT_TO_FILE_SELECT:
    // Start until the title screen fades out (intro stage 3, title state 3); none after that, so no
    // press lands on the file select screen's first input frame
    if (gb->wram[0][INTRO_STAGE] == 3 && gb->wram[0][INTRO_VAR] == 3) { d->phase = BOOT_MOVE; return 0; }
    return pulse ? JOY_START : 0;
  case BOOT_MOVE:
    if (FS_MODE(gb) == FS_MODE_LANGUAGE && d->create) return pulse ? JOY_A : 0;          // the other world's is marked already
    if (FS_MODE(gb) == FS_MODE_LANGUAGE) { d->phase = BOOT_LANGUAGE; test_mark("language"); return 0; }
    if (!choosing) return 0;
    if (FS_CURSOR(gb) == d->file) { d->phase = d->open_file ? BOOT_SELECT : BOOT_OFF; return 0; }
    return pulse ? JOY_DOWN : 0;
  case BOOT_SELECT:
    if (d->create) {                    // an empty file: new game, then the name
      if (FS_MODE(gb) == 2 && FS_MODE2(gb) == 1) {
        uint8_t *name = &gb->wram[w4NameBuffer_BANK][w4NameBuffer & 0xfff];
        memcpy(name, own.letters, 5);
        name[5] = 0;
        FS_MODE2(gb) = 2;
        d->create = false;
        d->phase = BOOT_MOVE;
        return 0;
      }
      return FS_MODE(gb) == 2 ? 0 : pulse ? JOY_A : 0;
    }
    if (FS_MODE2(gb) == 2) { d->phase = BOOT_TEXT_SPEED; return 0; }
    if (FS_MODE(gb) != 1) { d->phase = BOOT_OFF; return 0; }
    return pulse ? JOY_A : 0;
  case BOOT_TEXT_SPEED:
    if (FS_MODE2(gb) != 2) { d->phase = BOOT_OFF; return 0; }
    return pulse ? JOY_A : 0;
  case BOOT_LANGUAGE:                     // the main loop runs these frames with the player's keys
    return 0;
  }
  return 0;
}

// Saving needs a frame whose threads are all parked at the top of their loops (threads_parked):
// Cmd+S and the pause menu wait for one, usually the same frame; a load then resumes them in C.
#define NO_SAVE UINT64_MAX
#define PARK_TIMEOUT 600

#define GB_FRAME_NS (FRAME_CYCLES * 1000000000ull / 4194304)
#define FF_MAX_LAG_NS 50000000


typedef enum { GAME_TO_LAUNCHER, GAME_QUIT, GAME_FAILED, GAME_STOPPED, GAME_CHANGE_RUN } GameEnd;
typedef enum { MODE_PLAY, MODE_PAUSING, MODE_PAUSED, MODE_QUITTING } GameMode;

typedef struct GameStart {
  const char *cache, *game;
  int start_file;               // 0..2, LAUNCH_TITLE, LAUNCH_RESUME, LAUNCH_SLOTS
  bool open_file;               // start_file holds a save: open it, not just highlight it
  int start_slot;               // with LAUNCH_SLOTS
  bool fresh;                   // a new game: not on with the other world's save either
  uint64_t max_frames;
  const char *run;              // folder for a randomizer run's own saves, below the cache with a slash at its end; NULL: the usual ones
} GameStart;

static const char *run_of(const GameStart *gs) { return gs->run ? gs->run : ""; }

// An unclean exit can leave an automatic state older than the battery save. Never
// restore that state's SRAM over the newer save, even if only unused bytes changed.
// Manual state slots are explicit rollbacks; automatic resume opens file selection.
static bool resume_start(GameStart *gs, const char *dir) {
  if (gs->start_file != LAUNCH_RESUME) return false;
  char path[1300];
  SDL_PathInfo state, save;
  slot_path(path, sizeof path, dir, SLOT_AUTO, "");
  if (!SDL_GetPathInfo(path, &state) || state.type != SDL_PATHTYPE_FILE) return false;
  snprintf(path, sizeof path, "%s/sram.sav", dir);
  if (!SDL_GetPathInfo(path, &save) || save.type != SDL_PATHTYPE_FILE ||
      save.modify_time <= state.modify_time) return false;
  gs->start_file = 0;
  gs->open_file = false;
  fprintf(stderr, "resume: SRAM is newer than automatic state; opening file selection\n");
  return true;
}

// Restrict the search to the selected ROM's folder. On equal dates prefer a state (auto, then
// the lowest manual slot), since it also captures unsaved progress. A bad newest state fails
// through slot_load as an explicit --state would; never silently resume an older playthrough.
static SDL_Time latest_time;     // of what latest_start found
static bool latest_start(GameStart *gs) {
  char dir[1100], path[1300];
  snprintf(dir, sizeof dir, "%s%s%s", gs->cache, run_of(gs), gs->game);
  migrate_state(dir);
  bool found = false;
  SDL_Time newest = 0;
  SDL_PathInfo info;
  for (int i = 0; i <= UI_SLOTS; i++) {
    int slot = i == 0 ? SLOT_AUTO : i - 1;
    slot_path(path, sizeof path, dir, slot, "");
    if (!SDL_GetPathInfo(path, &info) || info.type != SDL_PATHTYPE_FILE) continue;
    if (found && info.modify_time <= newest) continue;
    found = true;
    newest = info.modify_time;
    gs->start_file = slot == SLOT_AUTO ? LAUNCH_RESUME : LAUNCH_SLOTS;
    gs->start_slot = slot;
    gs->open_file = false;
  }
  snprintf(path, sizeof path, "%s/sram.sav", dir);
  size_t n = 0;
  uint8_t *sram = oracles_read_file(path, &n);
  SaveDate dates[UI_FILES];
  save_dates(path, sram, n, is_ages(gs->game), dates);
  free(sram);
  for (int i = 0; i < UI_FILES; i++) {
    if (!dates[i].hash[0]) continue;
    if (!found || dates[i].time > newest) {
      found = true;
      newest = dates[i].time;
      gs->start_file = i;
      gs->open_file = true;
    } else if (dates[i].time == newest && gs->start_file >= 0) gs->open_file = false;
  }
  if (!found) fprintf(stderr, "no save files or save states found for %s\n", gs->game);
  else if (gs->start_file >= 0) {
    if (gs->open_file) fprintf(stderr, "latest: starting save file %d\n", gs->start_file + 1);
    else fprintf(stderr, "latest: normal save slots have tied or unknown dates; opening file selection\n");
  }
  latest_time = newest;
  return found;
}

// The running game, for the background event watch.
typedef struct {
  GB *gb;
  const char *dir, *sav;
  uint8_t *paused_rgb;
  GameMode *mode;
  bool *parked, backgrounded;
  uint64_t *frames;
  const char *game;
} Session;
static Session session;

// Android stops the app inside the event pump that queues the background event, so it is handled in
// an event watch, on the main thread before the app stops: the game runs silently to a frame it can
// be saved at and writes the resume state and SRAM (Android may close it in the background); the
// game loop then opens the pause menu.
static bool SDLCALL on_app_event(void *data, SDL_Event *ev) {
  (void)data;
  if ((ev->type != SDL_EVENT_WILL_ENTER_BACKGROUND && ev->type != SDL_EVENT_TERMINATING) || !session.gb) return true;
  GB *gb = session.gb;
  if (gb->hung) return true;
  if (*session.mode == MODE_PLAY || *session.mode == MODE_PAUSING) {
    static int16_t samples[APU_RING * 2];
    release_item_buttons(gb);
    live_joy = 0;
    for (int i = 0; i < PARK_TIMEOUT && !gb->hung && !threads_parked(gb); i++) { features_frame(gb); gb_run_frame(gb); coop_frame(gb); ra_frame(); (*session.frames)++; }
    if (gb->hung) return true;
    apu_read_samples(&gb->apu, samples, APU_RING);
    *session.parked = threads_parked(gb);
    framebuffer_to_rgb(display_frame.framebuffer, session.paused_rgb);
    session.backgrounded = true;
  }
  if (*session.parked && (session.backgrounded || *session.mode == MODE_PAUSED)) slot_save(gb, session.dir, SLOT_AUTO, session.paused_rgb);
  save_sram(gb, session.sav);
  if (sync_cfg.code[0]) sync_start(&sync_cfg, app_cache, session.game);
  return true;
}

// A player who launches the AppImage from a desktop launcher never sees stderr, so an engine stop
// has to leave something behind: the address it stopped at is the whole diagnosis (issue #13 was
// `no code at 01:7b6e`), and without it a report can only say the window disappeared.
static void write_crash_log(const GB *gb, const char *dir, const char *game, bool ages, uint64_t frames) {
  char path[1300];
  snprintf(path, sizeof path, "%s/crash.log", dir);
  FILE *f = fopen(path, "a");
  if (!f) { fprintf(stderr, "could not write %s\n", path); return; }
  time_t now = time(NULL);
  char when[32] = "";
  struct tm tm;
#ifdef _WIN32
  if (gmtime_s(&tm, &now) == 0) strftime(when, sizeof when, "%Y-%m-%dT%H:%M:%SZ", &tm);
#else
  if (gmtime_r(&now, &tm)) strftime(when, sizeof when, "%Y-%m-%dT%H:%M:%SZ", &tm);
#endif
  // the room is what makes it reproducible; the two games keep it at different addresses
  unsigned group = gb->wram[0][(ages ? 0xcc2d : 0xcc49) - 0xc000];
  unsigned room  = gb->wram[0][(ages ? 0xcc30 : 0xcc4c) - 0xc000];
  unsigned cut   = gb->wram[0][0xcc04 - 0xc000];
  fprintf(f, "%s the engine stopped\n", when);
  fprintf(f, "  reason   %s\n", gb_stop_reason[0] ? gb_stop_reason : "(not recorded)");
  fprintf(f, "  game     %s\n", game);
  fprintf(f, "  version  %s, platform %s\n", COOP_VERSION, SDL_GetPlatform());
  fprintf(f, "  room     group %02x room %02x, cutscene %02x\n", group, room, cut);
  fprintf(f, "  cpu      pc %04x sp %04x bank %02x, frame %llu\n", gb->pc, gb->sp, gb->rom_bank,
          (unsigned long long)frames);
  fprintf(f, "  build    state format %08x\n", (unsigned)oracles_state_format());
  fclose(f);
  fprintf(stderr, "wrote %s\n", path);
}

static struct { int sel, tap; bool tunes; CheatRow rows[CHEAT_ROWS]; } cheats_ui;

static void cheats_layer(const GuiFrame *f) {
  cheats_ui.tap = gui_cheats(&cheats_ui.sel, cheats_ui.rows, cheats_ui.tunes, &gui_t, f);
}

static bool run_cheats(GB *gb, SDL_Window *win, SDL_Renderer *ren, SDL_Texture *tex, const uint8_t *rgb) {
  UiScope was = ui_enter(cheats_layer, true);
  cheats_ui.sel = 0;
  cheats_ui.tunes = false;
  int harp_row = 0;
  bool done = false, quit = false;
  while (!done && !quit) {
    test_keys();
    SDL_Event ev;
    while (poll_event(&ev)) {
      if (ev.type == SDL_EVENT_QUIT) { quit = true; break; }
      if (ev.type == SDL_EVENT_KEY_DOWN && window_key(win, &ev.key)) continue;
      UiButton b;
      if (!menu_button(&ev, &b) || (ev.type == SDL_EVENT_KEY_DOWN && ev.key.repeat)) continue;
      int count = cheats_ui.tunes ? HARP_TUNES : CHEAT_ROWS;
      if (b == UI_UP || b == UI_DOWN) cheats_ui.sel = (cheats_ui.sel + (b == UI_DOWN ? 1 : count - 1)) % count;
      if (b == UI_BACK) {
        if (!cheats_ui.tunes) { done = true; break; }
        cheats_ui.tunes = false;
        cheats_ui.sel = harp_row;
      } else if (b == UI_ACCEPT) {
        if (cheats_ui.tunes) {
          ra_cheated();
          cheat_apply(gb, CHEAT_HARP, cheats_ui.sel + 1);
          cheats_ui.tunes = false;
          cheats_ui.sel = harp_row;
        } else {
          Cheat cheat = cheat_for_row(game_seasons, cheats_ui.sel);
          if (cheat == CHEAT_HARP && cheat_row(gb, cheat).available) {
            harp_row = cheats_ui.sel;
            cheats_ui.tunes = true;
            int song = W8(wSelectedHarpSong);
            cheats_ui.sel = song >= 1 && song <= HARP_TUNES ? song - 1 : 0;
          } else if (cheat_row(gb, cheat).available) {
            ra_cheated();
            cheat_apply(gb, cheat, 0);
          }
        }
      }
    }
    if (done || quit) break;
    if (cheats_ui.tunes) {
      for (int i = 0; i < HARP_TUNES; i++)
        cheats_ui.rows[i] = (CheatRow){cheat_tunes[i], W8(wSelectedHarpSong) == i + 1 ? "Selected" : "", true, 0};
    } else {
      for (int i = 0; i < CHEAT_ROWS; i++) cheats_ui.rows[i] = cheat_row(gb, cheat_for_row(game_seasons, i));
    }
    present(ren, tex, rgb);
    if (cheats_ui.tap == GUI_BACK) push_button(UI_BACK);
    else if (cheats_ui.tap >= 0) push_button(UI_ACCEPT);
    oracles_frame_wait();
  }
  ui_leave(was);
  return !quit;
}

// The multiplayer page. While a code is typed, letters are letters and only Enter, Esc, Backspace
// and paste do anything else.
static struct { MultiplayerMenu m; int tap; } multi_ui;
static void multi_layer(const GuiFrame *f) { multi_ui.tap = gui_multiplayer(&multi_ui.m, f); }
enum { MULTI_SETUP, MULTI_JOIN, MULTI_COPY_LAN, MULTI_COPY_NET, MULTI_STOP, MULTI_CONNECT, MULTI_PASTE, MULTI_NAME, MULTI_ANSWER, MULTI_READY, MULTI_GIFT, GIFT_TO, GIFT_AMOUNT, GIFT_RUPEES, GIFT_NONE,
       SETUP_PRESET, SETUP_TABS, SETUP_MODE, SETUP_PLAYERS, SETUP_WORLD, SETUP_SEED, SETUP_DICE, SETUP_UPNP, SETUP_CODE,
       SETUP_CHESTS, SETUP_DUNGEONS, SETUP_SHOPS, SETUP_GIFTS, SETUP_BOSSES, SETUP_GASHA, SETUP_ENTRANCES, SETUP_BOSS_SWAP, SETUP_CROSS, SETUP_BAG, SETUP_SHARED, SETUP_FLUTES, SETUP_BAR,
       SETUP_SWORD, SETUP_INTRO, SETUP_DAMAGE, SETUP_SPEED, SETUP_TRADES, SETUP_RACE, SETUP_GOAL, SETUP_GOAL_N, SETUP_HERO, SETUP_HEARTS, SETUP_CHAOS, SETUP_MUSIC, SETUP_PVP, SETUP_COPY, SETUP_PASTE, SETUP_START, SETUP_AGAIN,
       SEED_OK, SEED_RANDOM, NAME_OK, NAME_LINK, ANSWER_OK, START_ROM, START_NORMAL, START_RANDO, START_NEW, START_FILES, START_QUIT, MULTI_HERO, START_MODS, START_DAILY, START_FEATS, MODS_FOLDER, MODS_TRACKER, RING_ALL, RING_NOTHING, HERO_PICK, MOD_PICK = HERO_PICK + HEROES, GIFT_RING = MOD_PICK + MODS_MAX, FEAT_PICK = GIFT_RING + 64, RING_SLOT = FEAT_PICK + FEATS, RING_PICK = RING_SLOT + RING_BOX, RUN_PICK = RING_PICK + RINGS_ALL, RUN_DROP = RUN_PICK + RUNS_MAX, ROW_ACTIONS = RUN_DROP + RUNS_MAX };        // GIFT_RING: and the ring's number
enum { PAGE_MULTI, PAGE_CODE, PAGE_SETUP, PAGE_SEED, PAGE_START, PAGE_NAME, PAGE_ANSWER, PAGE_GIFT, PAGE_HERO, PAGE_MODS, PAGE_FEATS, PAGE_RINGS, PAGE_RUNS };
static struct { int to, step, armed; } gift = {.armed = -1};     // to: a player's number; armed: the present that goes with the next press
static int hero_from;                   // the page before that of the characters
static int name_from, name_then;        // where the name was asked for, and what was to be done there
static int setup_tab;                    // the part of the setup that is open: game, pool, rules
static int multi_page, multi_first = PAGE_MULTI;     // multi_first: where the next visit begins
static bool last_run_load(const char *cache, RandoRun *run);

static const char *const mode_names[2][6] = {{"Normal", "Solo", "Koop", "Multiworld", "Gegeneinander", "Boss-Rush"}, {"Normal", "Solo", "Co-op", "Multiworld", "Versus race", "Boss rush"}};
#define short_modes mode_names[menu_english]

// The label of each row, and what the box beside it says while it is marked; in German and in English.
static const struct { const char *label[2], *about[2]; } row_text[ROW_ACTIONS] = {
  [MULTI_SETUP] = {{"Spiel einrichten", "Set up a game"}, {"Spielmodus, Seed, Randomizer und Schwierigkeit einstellen und eine Lobby öffnen.", "Choose the mode, the seed, the randomizer and the difficulty, and open a lobby."}},
  [MULTI_JOIN] = {{"Lobby beitreten", "Join a lobby"}, {"Gib den Lobby-Code deines Freundes ein. Spielmodus, Seed und Optionen kommen von ihm.", "Enter your friend's lobby code. Mode, seed and options come from him."}},
  [MULTI_COPY_LAN] = {{"Heimnetz", "Home network"}, {"Der Code für Mitspieler im selben Netzwerk. Auswählen kopiert ihn.", "The code for players in the same network. Select it to copy it."}},
  [MULTI_COPY_NET] = {{"Internet", "Internet"}, {"Der Code für Mitspieler übers Internet. Auswählen kopiert ihn. Gib ihn nur Freunden, er enthält deine Adresse.", "The code for players over the internet. Select it to copy it. Give it to friends only: it holds your address."}},
  [MULTI_STOP] = {{"Verbindung trennen", "Disconnect"}, {"Schließt die Lobby oder verlässt sie.", "Closes the lobby, or leaves it."}},
  [MULTI_CONNECT] = {{"Verbinden", "Connect"}, {"", ""}},
  [MULTI_PASTE] = {{"Einfügen", "Paste"}, {"", ""}},
  [MULTI_NAME] = {{"Dein Name", "Your name"}, {"So heißt du für alle Mitspieler: in Textboxen, Läden, Eulen-Hinweisen, auf der Karte und in Meldungen.", "What the others see: in text boxes, shops, owl hints, on the map and in messages."}},
  [MULTI_ANSWER] = {{"Antwort-Code eingeben", "Enter answer code"}, {"Nur nötig, wenn das Spiel deines Mitspielers einen Antwort-Code anzeigt.", "Only needed when the other player's game shows an answer code."}},
  [MULTI_READY] = {{"Ich bin bereit", "I am ready"}, {"Zeigt dem Host, dass es losgehen kann. Er startet das Spiel für alle.", "Tells the host that you are set. He starts the game for everybody."}},
  [MULTI_GIFT] = {{"Rubine & Ringe schenken", "Give rupees & rings"}, {"Gib einem Mitspieler Rubine oder einen deiner geschätzten Ringe ab.", "Give another player rupees or one of your appraised rings."}},
  [GIFT_TO] = {{"Für", "For"}, {"Wer das Geschenk bekommt. Er muss gerade im Spiel sein.", "Who gets it. He has to be in the game."}},
  [GIFT_AMOUNT] = {{"Betrag", "Amount"}, {"So viele Rubine gehen auf einmal hinüber.", "That many rupees go over at once."}},
  [GIFT_RUPEES] = {{"Rubine schenken", "Give rupees"}, {"Zum Verschenken zweimal auswählen. Was beim anderen nicht mehr in den Beutel passt, kommt zurück.", "Select it twice to give them. What does not fit the other's wallet comes back."}},
  [GIFT_NONE] = {{"Keine geschätzten Ringe", "No appraised rings"}, {"Vasu schätzt deine Ringe in seinem Laden. Danach kannst du sie hier verschenken.", "Vasu appraises your rings in his shop. After that you can give them away here."}},
  [SETUP_PRESET] = {{"Schnellauswahl", "Presets"}, {"", ""}},
  [SETUP_TABS] = {{"Bereiche", "Parts"}, {"Spiel & Lobby: Modus, Welt, Spieler, Seed und Codes. Randomizer-Pool: was gemischt wird. Komfort & Regeln: Schwierigkeit, Musik und Anzeige. Links/Rechts, L/R oder Q/E wechseln.",
    "Game & lobby: mode, world, players, seed and codes. Randomizer pool: what is mixed. Comfort & rules: difficulty, music and display. Left/Right, L/R or Q/E change between them."}},
  [SETUP_MODE] = {{"Modus", "Mode"}, {"", ""}},
  [SETUP_PLAYERS] = {{"Spieler", "Players"}, {"Wie viele mitspielen, du eingeschlossen. Ab zwei Spielern öffnest du zuerst eine Lobby und siehst, wer da ist.", "How many play, you included. From two on you first open a lobby and see who is there."}},
  [SETUP_WORLD] = {{"Startwelt", "First world"}, {"Ages beginnt in Labrynna bei Lynna-Stadt, Seasons in Holodrum bei Horon-Dorf. Gilt, solange es noch keinen Spielstand gibt. Nayru und Din in Vasus Ringladen (oder F5) bringen dich in die andere Welt.",
    "Ages begins in Labrynna near Lynna City, Seasons in Holodrum near Horon Village. It counts while there is no save yet. Nayru and Din in Vasu's ring shop (or F5) take you to the other world."}},
  [SETUP_SEED] = {{"Seed", "Seed"}, {"Der Startwert der Mischung. Derselbe Seed mit denselben Optionen versteckt immer alles gleich, also auch für Wettrennen. Ohne Eingabe wird einer ausgewürfelt.",
    "What the mix is made from. The same seed with the same options always hides everything alike, so it works for races, too. Left empty, one is rolled."}},
  [SETUP_DICE] = {{"Zufälliger Seed", "Random seed"}, {"Würfelt sofort einen neuen Seed aus.", "Rolls a new seed at once."}},
  [SETUP_UPNP] = {{"Router-Port öffnen", "Open router port"}, {"Bittet deinen Router beim Hosten (UPnP), einen Port für den Internet-Code durchzulassen, und schließt ihn danach wieder. Am Spiel selbst ändert das nichts.",
    "Asks your router (UPnP) to let a port through for the internet code while you host, and closes it afterwards. It changes nothing in the game."}},
  [SETUP_CODE] = {{"Lobby-Code", "Lobby code"}, {"Den Code gibt es, sobald du die Lobby geöffnet hast. Dann lässt er sich hier mit einem Klick kopieren.", "There is one as soon as the lobby is open. Then a click here copies it."}},
  [SETUP_CHESTS] = {{"Truhen & Oberwelt", "Chests & overworld"}, {"Mischt den Inhalt aller Truhen und alles, was offen herumliegt, vergraben ist oder nach einem Kampf herunterfällt, in Dungeons, Höhlen und auf der Oberwelt. Dabei sind Greifenfeder, Kraftarmband, Tauschhaken, Somaria-Stab, Magnethandschuhe, Schleuder, Bumerang, Ringe, Herzteile, Rubine und Gasha-Kerne.",
    "Mixes what is in all chests and what lies about, is buried or drops after a fight, in dungeons, caves and the overworld. Among it: Roc's Feather, Power Bracelet, Switch Hook, Cane of Somaria, Magnetic Gloves, Slingshot, Boomerang, rings, pieces of heart, rupees and Gasha seeds."}},
  [SETUP_DUNGEONS] = {{"Schlüssel & Karten", "Keys & maps"}, {"Mischt kleine Schlüssel, Boss-Schlüssel, Karten und Kompasse aller 16 Dungeons unter alle Fundorte. Jeder Schlüssel passt nur in seinen Dungeon, kann aber überall liegen, auch in der anderen Welt. Alle Türen bleiben schaffbar.",
    "Mixes small keys, boss keys, maps and compasses of all 16 dungeons among all places. A key only fits its own dungeon but can lie anywhere, in the other world, too. All doors can always be opened."}},
  [SETUP_SHOPS] = {{"Läden & Preise", "Shops & prices"}, {"Lynna-Laden, Horon-Laden, Syrups Hütte und der Markt von Subrosia: Der erste Kauf jeder Ware ist ein gemischter Fund und kostet 10 bis 300 Rubine (oder Erz). Danach gibt es dort wieder Herzen, Bomben, Schilde und Tränke wie im Original.",
    "Lynna shop, Horon shop, Syrup's hut and the market of Subrosia: the first of each of the goods is a mixed find for 10 to 300 rupees (or ore). After that they sell hearts, bombs, shields and potions as always."}},
  [SETUP_GIFTS] = {{"Geschenke & Minispiele", "Gifts & minigames"}, {"Mischt, was dir Leute geben oder beibringen: Saatbeutel vom Maku-Baum, Schaufel, Zoras Flossen, die drei Harfenlieder und die vier Jahreszeiten, dazu die besonderen Waren der Läden und die Gewinne der Minispiele.",
    "Mixes what people give or teach you: the Maku Tree's Seed Satchel, the Shovel, Zora's Flippers, the harp's three tunes and the four seasons, and also the shops' special goods and the minigames' prizes."}},
  [SETUP_BOSSES] = {{"Boss-Beute & Essenzen", "Boss drops & essences"}, {"Mischt die Herzcontainer der 16 Dungeon-Bosse und die acht Essenzen jeder Welt. Eine Essenz, die du woanders findest, zählt, sobald du am Ende ihres Dungeons warst.",
    "Mixes the heart containers of the 16 dungeon bosses and each world's eight essences. An essence found elsewhere counts once you have been at the end of its dungeon."}},
  [SETUP_GASHA] = {{"Gasha-Nüsse", "Gasha nuts"}, {"Die ersten fünf Gasha-Nüsse, die du in jeder Welt erntest, enthalten gemischte Funde statt Ring, Herzteil oder Rubinen. Nötiges liegt dort nie, sie sind reine Zugabe.",
    "The first five Gasha nuts you harvest in each world hold mixed finds instead of a ring, a piece of heart or rupees. Nothing you need is ever in them."}},
  [SETUP_ENTRANCES] = {{"Dungeon-Eingänge", "Dungeon entrances"}, {"Hinter jedem der 16 Eingänge kann jeder Dungeon liegen, auch einer der anderen Welt. Der Rückweg führt dich wieder vor den Eingang, durch den du kamst. Eine Reihenfolge, die sich schaffen lässt, gibt es immer.",
    "Any dungeon can lie behind each of the 16 entrances, one of the other world, too. The way out leads to the entrance you took. There is always an order that works."}},
  [SETUP_BOSS_SWAP] = {{"Endbosse", "Dungeon bosses"}, {"Tauscht Bosse innerhalb eines Spiels. Ages: Pumpkin Head (D1), Shadow Hag (D3), Eyesoar (D4) und Ramrock (D8). Seasons: Aquamentus (D1), Mothula (D3), Gohma (D4), Manhandla (D6), Gleeok (D7) und Medusa Head (D8). Bosse, die ihren Raum brauchen, bleiben.",
    "Swaps bosses within a game. Ages: Pumpkin Head (D1), Shadow Hag (D3), Eyesoar (D4) and Ramrock (D8). Seasons: Aquamentus (D1), Mothula (D3), Gohma (D4), Manhandla (D6), Gleeok (D7) and Medusa Head (D8). Bosses that need their room stay."}},
  [SETUP_CROSS] = {{"Cross-Items nutzbar", "Cross-world items"}, {"Funde der einen Welt lassen sich in der anderen benutzen: Tauschhaken, Somaria-Stab und Blasrohr in Holodrum; Magnethandschuhe, Schleuder und Greifenmantel in Labrynna. Dazu der magische Bumerang, die Harfe und der Jahreszeitenstab. Sie stehen rechts neben dem Item-Menü. Was beide Welten kennen, bleibt in seiner Welt.",
    "What you found in one world works in the other: Switch Hook, Cane of Somaria and Seed Shooter in Holodrum; Magnetic Gloves, Slingshot and Roc's Cape in Labrynna. So do the Magic Boomerang, the harp and the Rod of Seasons. They are to the right of the item menu. What both worlds have stays in its own."}},
  [SETUP_BAG] = {{"Gemeinsames Inventar", "Shared inventory"}, {"Was beide Spiele kennen, findest du nur einmal und hast es in beiden Welten: Saatbeutel, Bomben, Flossen, Feder, Armband, Schaufel, Bumerang. Zweite Funde sind die bessere Stufe. Schwert, Schlüssel und Lieder bleiben je Welt. Aus: Jede Welt braucht ihre eigenen.",
    "What both games know you find once and have in both worlds: satchel, bombs, flippers, feather, bracelet, shovel, boomerang. A second find is the better version. Sword, keys and tunes stay with their world. Off: each world needs its own."}},
  [SETUP_SHARED] = {{"Gemeinsame Bosskämpfe", "Shared boss HP"}, {"Stehen 2 oder 3 Spieler im selben Bossraum, teilen sie sich einen Lebensbalken: 1,75-fach zu zweit, 2,5-fach zu dritt. Jeder Treffer zählt für alle, und fällt der Boss, bekommt jeder Herzcontainer und Essenz. Gilt für Zwischen-, Dungeon- und Endbosse, auch im normalen Koop.",
    "When 2 or 3 players stand in the same boss room they share one health bar: 1.75 times for two, 2.5 times for three. Every hit counts for all, and when the boss falls everybody gets the heart container and the essence. For minibosses, bosses and last bosses, in normal co-op, too."}},
  [SETUP_FLUTES] = {{"Begleiter-Flöten", "Companion flutes"}, {"Einzeln im Pool: Die Flöten von Ricky, Dimitri und Moosh sind drei gemischte Funde und gelten in beiden Welten. Im Item-Menü wechselt Select auf der Flöte zwischen den gefundenen Begleitern. Standard: wie im Original.",
    "One by one in the pool: the flutes of Ricky, Dimitri and Moosh are three mixed finds and work in both worlds. In the item menu, Select on the flute changes between the companions found. Standard: as in the original."}},
  [SETUP_BAR] = {{"Boss-Lebensleiste anzeigen", "Show boss health bar"}, {"Zeigt bei Bosskämpfen unten im Bild, wie viel Leben der Gegner noch hat, allein und gemeinsam. Aus: wie im Original. Der Kampf bleibt gleich, und es gilt für alle Mitspieler.",
    "In boss fights, shows at the bottom of the picture how much health the enemy has left, alone and together. Off: as in the original. The fight stays the same, and it counts for all players."}},
  [SETUP_SWORD] = {{"Start-Schwert", "Begin with sword"}, {"Du beginnst in beiden Welten mit dem Holzschwert (Stufe 1) in der Hand. Aus: Du beginnst ohne, und beide ersten Schwerter liegen unter den Funden. Bis dahin helfen Glut-Kerne, Bomben, Kraftarmband und mehr weiter.",
    "You begin with the Wooden Sword (level 1) in both worlds. Off: you begin without, and both first swords lie among the finds. Until then ember seeds, bombs, the bracelet and more take you on."}},
  [SETUP_INTRO] = {{"Intro überspringen", "Skip the intro"}, {"Ein neuer Randomizer-Spielstand beginnt gleich vor Vasus Laden in Lynna-Stadt oder Horon-Dorf. Ausgeschaltet siehst du Impa, Nayru und Din wie im Original.",
    "A new randomizer file begins right in front of Vasu's shop in Lynna City or Horon Village. Switched off, you see Impa, Nayru and Din as in the original."}},
  [SETUP_DAMAGE] = {{"Gegner-Schaden", "Enemy damage"}, {"So oft zählt jeder Treffer, den Link abbekommt: von Gegnern, Bossen, Geschossen, Fallen und Stacheln. Bei 4x kostet ein halbes Herz zwei ganze. Gilt für alle Mitspieler, auch im normalen Spiel.",
    "How often each hit on Link counts: from enemies, bosses, shots, traps and spikes. At 4x half a heart costs two whole ones. For all players, in the normal game, too."}},
  [SETUP_SPEED] = {{"Gegner-Tempo", "Enemy speed"}, {"Schnell: Alle Gegner und Bosse bewegen sich, schießen und springen rund 45 % schneller. Link, Fallen, Rätsel und Musik bleiben, wie sie sind.",
    "Fast: all enemies and bosses move, shoot and jump about 45 % faster. Link, traps, puzzles and music stay as they are."}},
  [SETUP_TRADES] = {{"Tauschquest & freie Herzteile", "Trades & heart pieces"}, {"Mischt beide Tauschketten (Poe-Uhr bis Zerbrochenes Schwert, Cuccodex bis Grammofon) und alle freien Herzteile. Tauscher wollen ihr Ding wie im Original sehen, geben aber einen gemischten Fund her. Was du tauschst, behältst du.",
    "Mixes both trading sequences (Poe Clock to Broken Sword, Cuccodex to Phonograph) and all free pieces of heart. Traders still want to see their thing, but give a mixed find. What you trade you keep."}},
  [SETUP_RACE] = {{"Rennmodus", "Race mode"}, {"Stoppuhr vom ersten Schritt bis zum Sieg über Ganon, danach Rangliste. Aus sind: spoiler.txt, Speicherplätze, F5-Sprung, Notfall-Warp, Vorspulen, Cheats und Mods, die das Spiel ändern. Alle sehen denselben Seed-Code. Aufgeben hebt die Sperren auf.",
    "A clock from the first step until Ganon falls, then a ranking. Off are: spoiler.txt, save states, F5 jump, emergency warp, fast-forward, cheats and mods that change the game. All see the same seed code. Giving up lifts the locks."}},
  [SETUP_GOAL] = {{"Essenz-Ziel", "Essence goal"}, {"So viele Essenzen will der Maku-Baum für den Maku-Samen und damit das Finale. Pro Welt: 1 bis 8 in jeder. Gesamt: 1 bis 16 aus beiden zusammen. Zufällig: Der Seed lost 4 bis 14 aus. Tracker und Maku-Baum nennen die Zahl.",
    "So many essences the Maku Tree wants for the Maku Seed, and so for the finale. Per world: 1 to 8 in each. Total: 1 to 16 of both together. Random: the seed draws 4 to 14. The tracker and the Maku Tree tell the number."}},
  [SETUP_GOAL_N] = {{"Anzahl", "Number"}, {"Links und Rechts ändern die Zahl der Essenzen.", "Left and right change the number of essences."}},
  [SETUP_HERO] = {{"Heldenmodus", "Hero mode"}, {"Für Könner: Aus Gras, Krügen und Gegnern kommen keine Herzen mehr, und Herz-Ringe und gekaufte Herzen heilen nicht. Nur Feen und Tränke helfen. Jeder Treffer zählt doppelt, zusätzlich zum Gegner-Schaden.",
    "For experts: grass, pots and enemies drop no hearts, and heart rings and bought hearts don't heal. Only fairies and potions help. Every hit counts twice, on top of the enemy damage."}},
  [SETUP_HEARTS] = {{"Koop-Seelenband", "Shared hearts"}, {"Eine Lebensleiste für alle, die verbunden sind. Wird einer getroffen, verlieren alle. Heilt sich einer oder findet ein Herzteil, haben alle etwas davon. Fällt sie auf null, fallen alle.",
    "One bar of life for all who are connected. When one is hit, all lose. When one heals or finds a piece of heart, all gain. When it is empty, all fall."}},
  [SETUP_CHAOS] = {{"Chaos-Truhen", "Chaos chests"}, {"Etwa jede 10. bis 15. Truhe hat es in sich: Rubinregen, eine Fee, Windeseile, 8 Sekunden verkehrte Steuerung, ungebetener Besuch oder eine Reise in die andere Welt. Was in der Truhe liegt, bekommst du trotzdem.",
    "About every 10th to 15th chest has more in it: a rain of rupees, a fairy, great speed, 8 seconds of reversed controls, unasked company or a trip to the other world. You still get what is in the chest."}},
  [SETUP_PVP] = {{"Friendly Fire / PvP", "Friendly fire / PvP"}, {"Eure Waffen treffen euch gegenseitig: Schwert, Bomben, Glutkerne und Somaria-Stab kosten Herzen, Bumerang, Duft- und Arkanumkerne betäuben, Sturmkerne wirbeln weg. Harte Treffer und ein K.o. kosten Rubine, die am Boden liegen bleiben. Nur der Host schaltet um, jederzeit. Im Boss-Rush und beim Gegeneinander gesperrt.",
    "Your weapons hit each other: sword, bombs, Ember Seeds and the Cane of Somaria cost hearts, boomerang, Scent and Mystery Seeds stun, Gale Seeds blow away. Hard hits and a knockout cost rupees, which lie on the ground. Only the host switches it, at any time. Closed in the boss rush and the versus race."}},
  [SETUP_MUSIC] = {{"Musik mischen", "Music shuffle"}, {"Mischt die Musik beider Spiele: In Lynna-Stadt kann das Lied eines Dungeons aus Seasons laufen. Der Seed bestimmt, was wo spielt. Kurze Melodien und Szenen bleiben. Braucht beide Spiele.",
    "Shuffles the music of both games: a dungeon tune of Seasons may play in Lynna City. The seed decides what plays where. Jingles and scenes stay. Needs both games."}},
  [SETUP_COPY] = {{"Code kopieren", "Copy code"}, {"Legt Seed, Modus und alle Schalter als kurzen Code (ORC12-...) in die Zwischenablage. Wer ihn einfügt, spielt genau dasselbe. Ohne Seed wird erst einer gewürfelt.",
    "Puts the seed, the mode and all switches as a short code (ORC12-...) on the clipboard. Whoever pastes it plays exactly the same. Without a seed one is rolled first."}},
  [SETUP_PASTE] = {{"Code einfügen", "Paste code"}, {"Übernimmt einen kopierten Code (ORC12-...) mit Seed, Modus und allen Schaltern.", "Takes over a copied code (ORC12-...) with seed, mode and all switches."}},
  [START_DAILY] = {{"Daily Seed (Heute)", "Daily seed (today)"}, {"", ""}},
  [START_FEATS] = {{"Erfolge", "Achievements"}, {"Was du auf diesem Computer schon geschafft hast. Einige Erfolge öffnen neue Tunika-Farben für Link.", "What you have done on this computer. Some of them open new tunic colours for Link."}},
  [RING_ALL] = {{"Ringe schätzen lassen", "Appraise rings"}, {"Schätzt alle neuen Ringe, für die das Geld reicht. Wie bei Vasu kostet jeder 20 Rubine, und für einen, den du schon hast, gibt es 30 zurück.", "Appraises all new rings the money is enough for. As with Vasu each costs 20 rupees, and one you have already brings 30 back."}},
  [RING_NOTHING] = {{"Noch keine geschätzten Ringe", "No appraised rings yet"}, {"", ""}},
  [SETUP_START] = {{"Spiel starten", "Start the game"}, {"Los geht's.", "Here we go."}},
  [SETUP_AGAIN] = {{"Letzter Randomizer", "Last randomizer"}, {"Macht mit dem Randomizer weiter, der zuletzt gespielt wurde.", "Goes on with the randomizer that was played last."}},
  [SEED_OK] = {{"Übernehmen", "OK"}, {"", ""}},
  [SEED_RANDOM] = {{"Zufälliger Seed", "Random seed"}, {"", ""}},
  [NAME_OK] = {{"Übernehmen", "OK"}, {"", ""}},
  [NAME_LINK] = {{"Name aus dem Spielstand", "Name from the save"}, {"", ""}},
  [ANSWER_OK] = {{"Mitspieler hereinlassen", "Let the player in"}, {"", ""}},
  [START_ROM] = {{"ROM hinzufügen", "Add a ROM"}, {"Hier sind noch keine Spiele. Wähle dein eigenes ROM von Oracle of Ages oder Oracle of Seasons (USA oder Europa, .gbc oder .zip). Danach bist du wieder hier im Hub.",
    "There are no games here yet. Choose your own ROM of Oracle of Ages or Oracle of Seasons (USA or Europe, .gbc or .zip). After that you are back here."}},
  [START_NORMAL] = {{"Normales Spiel fortsetzen", "Continue normal game"}, {"Macht mit deinem letzten normalen Spielstand weiter.", "Goes on with your last normal save."}},
  [START_RANDO] = {{"Randomizer fortsetzen", "Continue randomizer"}, {"Zeigt alle begonnenen Durchgänge mit Modus, Seed, Fortschritt und Spielzeit. Such dir einen aus und spiel weiter. Gibt es nur einen, geht es sofort los.", "Shows all runs you have begun, with mode, seed, progress and time played. Choose one and go on. With only one it starts at once."}},
  [START_NEW] = {{"Neues Spiel & Randomizer", "New game & randomizer"}, {"Modus, Schnellauswahl und Optionen wählen, allein spielen oder eine Lobby öffnen. Vorhandene Spielstände bleiben erhalten.", "Choose mode, presets and options, play alone or open a lobby. Saves you have are kept."}},
  [START_FILES] = {{"Spielstände & Einstellungen", "Saves & settings"}, {"Spielstände, ROMs, Steuerung, Bild und Ton.", "Saves, ROMs, controls, picture and sound."}},
  [START_QUIT] = {{"Beenden", "Quit"}, {"Schließt das Programm.", "Closes the program."}},
  [MULTI_HERO] = {{"Charakter", "Character"}, {"Als wer du unterwegs bist. Nur das Aussehen ändert sich, und alle Mitspieler sehen es. Enter zeigt alle Charaktere.", "Who you go about as. Only the looks change, and everybody sees them. Enter shows all characters."}},
  [START_MODS] = {{"Mods", "Mods"}, {"Zeigt deine Mods, schaltet sie ein und aus und öffnet den Mods-Ordner. Im Mehrspieler sollten alle dieselben Mods benutzen.", "Shows your mods, switches them on and off and opens the mods folder. In multiplayer everybody should use the same mods."}},
  [MODS_FOLDER] = {{"Mods-Ordner öffnen", "Open the mods folder"}, {"Jeder Mod ist ein Unterordner mit mod.ini und main.lua. Lege ihn hier hinein, er zählt ab dem nächsten Spielstart. Nimm nur Mods, denen du vertraust. Im Mehrspieler sollten alle dieselben Mods benutzen.", "Every mod is a folder with mod.ini and main.lua. Put it in here, and it counts from the next start of a game. Only use mods you trust. In multiplayer everybody should use the same mods."}},
  [MODS_TRACKER] = {{"Essenzen-Anzeige", "Essence Tracker"}, {"Mitgeliefert: Acht kleine Punkte im Spielbild zeigen, welche Essenzen du schon hast.", "Comes with the program: eight small marks in the picture show which essences you have."}},
};
// Who can be chosen, and a hint at what opens the others: until then the menu does not say who they are.
static const struct { const char *name[2], *who[2], *how[2]; } heroes[HEROES] = {
  [HERO_LINK] = {{"Klassischer Link", "Classic Link"}, {"Der Held selbst, mit der Tunika in deiner Farbe.", "The hero himself, with the tunic in your colour."}},
  [HERO_NAYRU] = {{"Nayru", "Nayru"}, {"Orakel der Zeit", "Oracle of Ages"}},
  [HERO_DIN] = {{"Din", "Din"}, {"Orakel der Jahreszeiten", "Oracle of Seasons"}},
  [HERO_FARORE] = {{"Farore", "Farore"}, {"Orakel der Geheimnisse", "Oracle of Secrets"}},
  [HERO_ZELDA] = {{"Prinzessin Zelda", "Princess Zelda"}, {"Prinzessin von Hyrule", "Princess of Hyrule"}},
  [HERO_IMPA] = {{"Impa", "Impa"}, {"Zeldas Amme und Beschützerin", "Zelda's nurse and guardian"}},
  [HERO_SHADOW] = {{"Schatten-Link", "Shadow Link"}, {"Dein Schatten, mit jeder von Links Bewegungen", "Your shadow, with every move of Link's"}, {"Meistere die Dunkelheit in den Tiefen eines Dungeons.", "Master the darkness in the depths of a dungeon."}},
  [HERO_VERAN] = {{"Veran", "Veran"}, {"Die Zauberin der Schatten", "The Sorceress of Shadows"}, {"Besiege die Herrscherin der Schatten in Ages.", "Defeat the mistress of shadows in Ages."}},
  [HERO_ONOX] = {{"Onox", "Onox"}, {"Der General der Finsternis", "The General of Darkness"}, {"Bezwinge den General der Finsternis in Seasons.", "Overcome the general of darkness in Seasons."}},
  [HERO_TWINROVA] = {{"Twinrova", "Twinrova"}, {"Eine der Hexenschwestern", "One of the witch sisters"}, {"Vollende das wahre gemeinsame Finale.", "Complete the true shared finale."}},
  [HERO_GOLD] = {{"Link in Gold", "Link in gold"}, {"Die Tunika derer, die Ganon bezwungen haben.", "The tunic of those who beat Ganon."}, {"Erfolg \"Das wahre Finale\": Besiege Ganon.", "Achievement \"The true finale\": defeat Ganon."}},
  [HERO_BLACK] = {{"Link in Schwarz", "Link in black"}, {"Für alle, die im Heldenmodus bestanden haben.", "For those who came through hero mode."}, {"Erfolg \"Echter Held\": Schaffe einen Randomizer im Heldenmodus.", "Achievement \"A true hero\": finish a randomizer in hero mode."}},
  [HERO_VIOLET] = {{"Link in Violett", "Link in violet"}, {"Neunzehn Kämpfe, eine Farbe.", "Nineteen fights, one colour."}, {"Erfolg \"Einer nach dem anderen\": Schaffe den Boss-Rush.", "Achievement \"One after the other\": finish the boss rush."}},
  [HERO_WHITE] = {{"Link in Weiß", "Link in white"}, {"Ein ganzer Daily Seed an einem Stück Stoff.", "A whole daily seed in a piece of cloth."}, {"Erfolg \"Tagewerk\": Beende einen Daily Seed.", "Achievement \"A day's work\": finish a daily seed."}},
  [HERO_PINK] = {{"Link in Rosa", "Link in pink"}, {"Für Freunde, die sich ein Herz geteilt haben.", "For friends who shared a heart."}, {"Erfolg \"Ein Herz und eine Seele\": Schafft einen Durchgang mit Koop-Seelenband.", "Achievement \"One heart, one soul\": finish a run with shared hearts."}},
  [HERO_TEAL] = {{"Link in Türkis", "Link in turquoise"}, {"Zwischen den Welten zu Hause.", "At home between the worlds."}, {"Erfolg \"Weltenbummler\": Reise in einem Durchgang 20-mal in die andere Welt.", "Achievement \"Globetrotter\": travel to the other world 20 times in one run."}}};
static int hero_seen;                   // the one the page is about

static struct { ModInstalled mod[MODS_MAX]; int n; uint64_t looked; } folder;
static void mods_dir(char *path, size_t size) { snprintf(path, size, "%smods", app_cache); }
static int mods_active(void) {          // what the next game loads
  char dir[1200];
  if (!folder.looked || SDL_GetTicks() - folder.looked > 1000) {
    mods_dir(dir, sizeof dir);
    folder.n = mods_scan_installed(dir, folder.mod, MODS_MAX);
    if (folder.n < 0) folder.n = 0;
    folder.looked = SDL_GetTicks() + 1;
  }
  int n = settings.essence_tracker;
  for (int i = 0; i < folder.n; i++) n += !folder.mod[i].off;
  return n;
}
// The folder with a word on what goes in, and the example of MODDING.md, switched off. Once: whoever deletes the example is rid of it.
extern const unsigned char example_main_lua[], example_mod_ini[], example_off[];
extern const unsigned int example_main_lua_size, example_mod_ini_size, example_off_size;
static void mods_folder(const char *dir) {
  static const char about[] = "Mods: Lege jeden Mod als eigenen Ordner hier hinein (darin mod.ini und main.lua).\r\nEr wird beim naechsten Start eines Spiels geladen und laeuft nur auf deinem Computer. An und aus geht er im Start-Hub unter Mods.\r\n"
                              "example-hello ist ein kleines, ausgeschaltetes Beispiel. Die Anleitung steht in MODDING.md im Quellcode.\r\n\r\n"
                              "Mods: put each mod in here as a folder of its own (with mod.ini and main.lua).\r\nIt is loaded when a game starts, and runs on your computer only. The start hub switches it on and off under Mods.\r\n"
                              "example-hello is a small example, switched off. The manual is MODDING.md in the source code.\r\n";
  const struct { const char *name; const unsigned char *data; unsigned int size; } files[] = {{"off", example_off, example_off_size}, {"mod.ini", example_mod_ini, example_mod_ini_size}, {"main.lua", example_main_lua, example_main_lua_size}};
  char path[1400];
  SDL_CreateDirectory(dir);
  snprintf(path, sizeof path, "%s/LIESMICH-README.txt", dir);
  if (file_exists(path) || !write_file(path, (const uint8_t *)about, sizeof about - 1)) return;
  snprintf(path, sizeof path, "%s/example-hello", dir);
  SDL_PathInfo there;
  if (SDL_GetPathInfo(path, &there) || !SDL_CreateDirectory(path)) return;
  for (size_t i = 0; i < sizeof files / sizeof *files; i++) {
    snprintf(path, sizeof path, "%s/example-hello/%s", dir, files[i].name);
    if (!write_file(path, files[i].data, files[i].size)) return;            // "off" is the first: never on by itself
  }
  folder.looked = 0;
}
static void mods_open_folder(void) {
  char dir[1200], url[4000];
  mods_dir(dir, sizeof dir);
  mods_folder(dir);
  int n = snprintf(url, sizeof url, "file://%s", dir[0] == '/' ? "" : "/");
  for (const char *p = dir; *p && n + 4 < (int)sizeof url; p++) {
    uint8_t c = (uint8_t)(*p == '\\' ? '/' : *p);
    if (SDL_isalnum(c) || strchr("/:-_.~", c)) url[n++] = (char)c; else n += snprintf(url + n, sizeof url - (size_t)n, "%%%02X", c);
  }
  url[n] = 0;
  if (SDL_OpenURL(url)) return;
  fprintf(stderr, "could not open %s: %s\n", url, SDL_GetError());
  show_status(TR("Der Ordner ließ sich nicht öffnen. Er steht in log.txt", "The folder could not be opened. It is in log.txt"));
}

static const char *hero_named(int hero) { return hero_open(hero) || hero_is_tunic(hero) ? heroes[hero].name[menu_english] : "???"; }
static const char *row_label(int what) { return what >= RUN_DROP ? TR("Löschen", "Delete") : what >= RUN_PICK ? "" : what >= RING_PICK ? coop_ring_name(what - RING_PICK, !menu_english) : what >= RING_SLOT ? "" : what >= FEAT_PICK ? feat_texts[what - FEAT_PICK].name[menu_english] : what >= HERO_PICK && what < MOD_PICK ? hero_named(what - HERO_PICK) : what >= MOD_PICK && what < GIFT_RING ? folder.mod[what - MOD_PICK].info.name : row_text[what].label[menu_english]; }

// A character as the menu shows him. slot: which picture of the menu it is. The big ones take the whole box, the others the middle of it.
enum { HERO_ICONS = 72 };
static SDL_Texture *hero_picture(int slot, int hero, int direction, int step, bool shape, int tunic) {
  static uint8_t all[HERO_BOX * HERO_BOX * 4], part[HERO_BOX * HERO_BOX * 4];
  if (!hero_there(hero)) return NULL;
  int size = hero == HERO_VERAN || hero == HERO_TWINROVA ? 32 : 24, off = (HERO_BOX - size) / 2;
  hero_image(hero, direction, step, shape, tunic, all);
  for (int y = 0; y < size; y++) memcpy(part + y * size * 4, all + ((y + off) * HERO_BOX + off) * 4, (size_t)size * 4);
  return gui_picture(HERO_ICONS + slot, part, size, size, 0x5000u + (uint32_t)(hero * 16 + direction * 4 + step * 2 + shape) + (uint32_t)tunic * 256);
}
// Whoever was opened just now, in the game's language.
static void unlock_banner(const GuiFrame *f) {
  static const char *const title[5] = {"New character skin unlocked: %s!", "Nouveau skin débloqué : %s !", "Neuer Charakter-Skin freigeschaltet: %s!", "Nuova skin sbloccata: %s!", "¡Nuevo aspecto desbloqueado: %s!"};
  static const char *const says[5] = {"Now playable in the start hub.", "Jouable dès maintenant dans le menu de départ.", "Jetzt im Start-Hub spielbar.", "Ora giocabile dal menu iniziale.", "Ya se puede jugar desde el menú inicial."};
  char line[120];
  uint64_t since = SDL_GetTicks() - unlocked.since;
  snprintf(line, sizeof line, title[unlocked.language], heroes[unlocked.hero].name[unlocked.language != 2]);        // German, and one name for all the others
  gui_unlocked(line, says[unlocked.language], hero_picture(4, unlocked.hero, 2, (int)(since / 220 % 2), false, 0), since, UNLOCK_MS, &gui_t, f);
}
static void hero_show(MultiplayerMenu *m, int hero) {
  static const uint8_t turn[] = {2, 2, 3, 0, 1};
  uint64_t t = SDL_GetTicks();
  bool open_ = hero_open(hero);
  m->hero = hero_picture(0, hero, turn[t / 1600 % 5], (int)(t / 220 % 2), !open_ && !hero_is_tunic(hero), coop_palette(net_info()->player > 1 ? net_info()->player : 1));
  m->hero_name = hero_named(hero);
  m->hero_locked = !open_ || !m->hero;
  if (!open_) snprintf(m->hero_says, sizeof m->hero_says, "%s", heroes[hero].how[menu_english]);
  else snprintf(m->hero_says, sizeof m->hero_says, "%s", heroes[hero].who[menu_english]);
}
// The next one that can be played.
static void hero_step(int by) {
  int h = hero_chosen();
  for (int k = 0; k < HEROES; k++) { h = (h + by + HEROES) % HEROES; if (hero_open(h) && hero_there(h)) break; }
  hero_choose(h);
}

// A choice of the switches at once.
static const struct { const char *name[2], *about[2]; uint32_t options; bool shared; } presets[] = {
  {{"Standard", "Standard"}, {"Truhen, Dungeon-Schlüssel, Karten, Läden und Geschenke sind gemischt, dazu das Start-Schwert. Bosse, Essenzen, Gasha-Nüsse und Eingänge bleiben, wo sie sind.", "Chests, dungeon keys, maps, shops and gifts are mixed, and you begin with a sword. Bosses, essences, Gasha nuts and entrances stay where they are."}, RANDO_CHESTS | RANDO_DUNGEONS | RANDO_GIFTS | RANDO_STORES | RANDO_PRICES | RANDO_SWORD, false},
  {{"Chaos / Alles gemischt", "Chaos / everything"}, {"Alles, was sich mischen lässt: dazu Herzcontainer, Essenzen, Gasha-Nüsse, Dungeon-Eingänge und Endbosse.", "All there is to mix: heart containers, essences, Gasha nuts, dungeon entrances and bosses as well."}, RANDO_ALL, false},
  {{"Koop-Sprint", "Co-op sprint"}, {"Kurze Runde zu zweit oder zu dritt: Truhen und Geschenke gemischt, und was einer findet, bekommen alle.", "A short round for two or three: chests and gifts are mixed, and what one finds all get."}, RANDO_CHESTS | RANDO_GIFTS | RANDO_SWORD, true},
};
enum { PRESETS = sizeof presets / sizeof *presets, PRESET_CHAOS = 1 };
static int preset_at;                   // the one the cursor is on
static bool im_ready = true;            // as a guest in the hub

static bool guest(void) { return net_info()->player > 1 && net_info()->status != NET_FAILED; }
static bool hosting(void) { return net_info()->player == 1 && net_info()->status != NET_FAILED && net_info()->status != NET_OFF; }

// How many play with these settings: the number chosen, where the mode allows it.
static int setup_players(void) { return setup.mode == RANDO_RUSH ? setup.players : setup.mode == RANDO_SOLO ? 1 : setup.mode >= RANDO_SHARED && setup.players < 2 ? 2 : setup.players; }

static uint32_t setup_bits(int what) {
  switch (what) {
  case SETUP_CHESTS: return RANDO_CHESTS;
  case SETUP_DUNGEONS: return RANDO_DUNGEONS;
  case SETUP_SHOPS: return RANDO_STORES | RANDO_PRICES;
  case SETUP_GIFTS: return RANDO_GIFTS;
  case SETUP_BOSSES: return RANDO_BOSSES;
  case SETUP_GASHA: return RANDO_GASHA;
  case SETUP_ENTRANCES: return RANDO_ENTRANCES;
  case SETUP_BOSS_SWAP: return RANDO_BOSS_SWAP;
  case SETUP_SWORD: return RANDO_SWORD;
  case SETUP_CROSS: return RANDO_CROSS;
  case SETUP_FLUTES: return RANDO_FLUTES;
  case SETUP_BAG: return RANDO_BAG;
  case SETUP_TRADES: return RANDO_TRADES;
  case SETUP_RACE: return RANDO_RACE;
  default: return 0;
  }
}

static void seed_dice(char seed[RANDO_SEED_MAX + 1]) {
  static const char letters[] = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
  uint64_t v = net_seed() * 0x9e3779b97f4a7c15u;
  v ^= v >> 29;
  for (int i = 0; i < 8; i++, v >>= 5) seed[i] = letters[v & 31];
  seed[8] = 0;
}

// The other players who are here, by their place in the list.
static int gift_player(int k) {
  for (int p = 1; p <= NET_PLAYERS; p++) if (gRemote[p].there && !k--) return p;
  return 0;
}

// The goal as the setup shows it: which kind, and a number for two of them.
enum { GOAL_IS_ALL, GOAL_IS_EACH, GOAL_IS_TOTAL, GOAL_IS_RANDOM };
static int goal_kind(uint32_t options) { int g = rando_goal_of(options); return g == GOAL_ALL ? GOAL_IS_ALL : g <= GOAL_TOTAL ? GOAL_IS_EACH : g < GOAL_RANDOM ? GOAL_IS_TOTAL : GOAL_IS_RANDOM; }
static int goal_number(uint32_t options) { int g = rando_goal_of(options); return g == GOAL_ALL ? 8 : g <= GOAL_TOTAL ? g - GOAL_EACH : g < GOAL_RANDOM ? g - GOAL_TOTAL : 0; }
static int goal_most(int kind) { return kind == GOAL_IS_EACH ? 7 : kind == GOAL_IS_TOTAL ? 16 : 1; }            // eight of each is the standard
static void goal_set(int kind, int n) {
  int most = goal_most(kind);
  n = n < 1 ? most : n > most ? 1 : n;
  setup.options = (setup.options & ~(uint32_t)RANDO_GOAL) | rando_goal_bits(kind == GOAL_IS_ALL ? GOAL_ALL : kind == GOAL_IS_EACH ? GOAL_EACH + n : kind == GOAL_IS_TOTAL ? GOAL_TOTAL + n : GOAL_RANDOM);
}

// The whole page as a text, and back.
static void code_copy(void) {
  char code[SETUP_CODE_MAX];
  if (setup.mode != RANDO_OFF && !setup.seed[0]) seed_dice(setup.seed);
  RandoRun q = {.mode = setup.mode, .players = setup_players(), .player = 1, .options = setup.options, .start = setup.start, .damage = setup.damage, .fast = setup.fast, .keep_intro = setup.keep_intro, .shared_bosses = setup.shared_bosses, .no_boss_bar = !setup.boss_bar, .rules = setup.rules};
  snprintf(q.seed, sizeof q.seed, "%s", setup.mode == RANDO_OFF ? "" : setup.seed);
  setup_code_write(&q, code);
  if (SDL_SetClipboardText(code)) show_status(TR("Setup-Code kopiert", "Setup code copied"));
  fprintf(stderr, "setup code: %s\n", code);
}
static void code_paste(void) {
  char *clip = SDL_GetClipboardText();
  RandoRun q;
  if (!clip || !setup_code_read(clip, &q)) show_status(TR("In der Zwischenablage ist kein gültiger Setup-Code (ORC12-...)", "There is no valid setup code on the clipboard (ORC12-...)"));
  else {
    setup.mode = q.mode;
    setup.players = q.players;
    setup.options = (q.options & RANDO_OPTIONS) | RANDO_RULES;
    if (setup.mode == RANDO_RIVALS) setup.options |= RANDO_RACE;
    setup.start = q.start;
    setup.damage = q.damage;
    setup.fast = q.fast;
    setup.keep_intro = q.keep_intro;
    setup.shared_bosses = q.shared_bosses;
    setup.boss_bar = !q.no_boss_bar;
    setup.rules = q.rules;
    snprintf(setup.seed, sizeof setup.seed, "%s", q.seed);
    show_status(TR("Setup-Code übernommen", "Setup code taken over"));
  }
  SDL_free(clip);
}

// Choice k of a row, or a switch turned over.
static void setup_pick(int what, int k) {
  if (what == SETUP_TABS) { setup_tab = k; return; }
  switch (what) {
  case SETUP_PRESET:
    preset_at = k;
    setup.options = presets[k].options | RANDO_RULES | (setup.options & (RANDO_CROSS | RANDO_BAG | RANDO_RACE | RANDO_GOAL)) | (k == PRESET_CHAOS ? RANDO_FLUTES | RANDO_TRADES : 0);
    setup.keep_intro = false;
    if (presets[k].shared) { setup.mode = RANDO_SHARED; if (setup.players < 2) setup.players = 2; }
    else if (setup.mode == RANDO_OFF || setup.mode == RANDO_RUSH) setup.mode = setup.players > 1 ? RANDO_MULTI : RANDO_SOLO;
    break;
  case SETUP_MODE:
    setup.mode = (RandoMode)k;
    if (setup.mode == RANDO_RIVALS) setup.options |= RANDO_RACE;                // that is what it is
    break;
  case SETUP_PLAYERS:
    setup.players = k + 1;
    if (k && setup.mode == RANDO_SOLO) setup.mode = RANDO_SHARED;        // the modes and the numbers that go together
    if (!k && setup.mode >= RANDO_SHARED && setup.mode != RANDO_RUSH) setup.mode = RANDO_SOLO;
    break;
  case SETUP_WORLD: setup.start = (uint8_t)k; break;
  case SETUP_DAMAGE: setup.damage = (uint8_t)(k + 1); break;
  case SETUP_SPEED: setup.fast = k; break;
  case SETUP_UPNP: setup.upnp = !setup.upnp; break;
  case SETUP_INTRO: setup.keep_intro = !setup.keep_intro; break;
  case SETUP_SHARED: setup.shared_bosses = !setup.shared_bosses; break;
  case SETUP_BAR: setup.boss_bar = !setup.boss_bar; break;
  case SETUP_DICE: seed_dice(setup.seed); break;
  case SETUP_HERO: setup.rules ^= RULE_HERO; break;
  case SETUP_HEARTS: setup.rules ^= RULE_HEARTS; break;
  case SETUP_CHAOS: setup.rules ^= RULE_CHAOS; break;
  case SETUP_MUSIC: setup.rules ^= RULE_MUSIC; break;
  case SETUP_PVP:
    setup.pvp = !setup.pvp;
    setup_store();
    coop_pvp_set(setup.pvp);            // at once, in the middle of a game, too
    if (playing || hosting()) show_status(setup.pvp ? TR("Friendly Fire ist an", "Friendly fire is on") : TR("Friendly Fire ist aus", "Friendly fire is off"));
    fprintf(stderr, "multiplayer: friendly fire %s\n", setup.pvp ? "on" : "off");
    return;
  case SETUP_COPY: code_copy(); return;
  case SETUP_PASTE: code_paste(); break;
  case SETUP_FLUTES: setup.options = k ? setup.options | RANDO_FLUTES : setup.options & ~(uint32_t)RANDO_FLUTES; break;
  case SETUP_GOAL: goal_set(k, goal_kind(setup.options) == k ? goal_number(setup.options) : k == GOAL_IS_EACH ? 6 : 12); break;
  case SETUP_GOAL_N: goal_set(goal_kind(setup.options), goal_number(setup.options) % goal_most(goal_kind(setup.options)) + 1); break;
  case GIFT_TO: gift.to = gift_player(k); gift.armed = -1; return;
  case GIFT_AMOUNT: gift.step = k; gift.armed = -1; return;
  case GIFT_RUPEES: case GIFT_NONE: return;
  default: {
    uint32_t bits = setup_bits(what);
    if ((setup.options & bits) == bits) setup.options &= ~bits; else setup.options |= bits;
    if (what == SETUP_RACE && !(setup.options & RANDO_RACE) && setup.mode == RANDO_RIVALS) setup.mode = RANDO_MULTI;
  }
  }
  if (hosting() && start.open && setup_players() > 1) net_set_players(setup_players());
}

static MultiplayerRow *add_row(MultiplayerMenu *m, int action[MULTI_ROWS], int what, bool beside) {
  int i = m->rows++;
  action[i] = what;
  m->row[i] = (MultiplayerRow){.label = row_label(what), .enabled = true, .at = -1,
                               .line = !i ? 0 : m->row[i - 1].line + !beside, .col = beside && i ? m->row[i - 1].col + 1 : 0};
  return &m->row[i];
}
static MultiplayerRow *add_choice(MultiplayerMenu *m, int action[MULTI_ROWS], int what, bool beside, int n, const char *const names[], int at) {
  MultiplayerRow *r = add_row(m, action, what, beside);
  r->kind = ROW_CHOICE;
  r->choices = n;
  for (int k = 0; k < n; k++) r->choice[k] = names[k];
  r->at = r->marked = at;
  return r;
}
static MultiplayerRow *add_switch(MultiplayerMenu *m, int action[MULTI_ROWS], int what, bool beside, bool on) {
  MultiplayerRow *r = add_row(m, action, what, beside);
  r->kind = ROW_TOGGLE;
  r->on = on;
  return r;
}

static const char *shown_name(void) {
  static char name[24];
  my_name(name);
  if (!name[0]) snprintf(name, sizeof name, "%s", coop_known_name(own.as ? own.as : 1));
  if (!name[0]) snprintf(name, sizeof name, TR("Kein Name", "No name"));
  return name;
}

// What the start page goes by, looked up when it opens and after a ROM came: which games are here, and what can be gone
// on with, the last played first.
static struct { bool rom[2], normal, randomizer; char normal_text[64], rando_text[64]; bool rando_first; } resume;
static char cross_path[1300];           // what is in the hands, by world and hand
// The runs that were begun, as the list shows them (platform/runs.h).
static struct { RunEntry e[RUNS_MAX]; int n, armed; RandoRun chosen; bool any; } runs;
static void runs_look(void) {
  char id[2][16];
  for (int g = 0; g < 2; g++) snprintf(id[g], sizeof id[g], "%s", rom_id(app_cache, !g));
  runs.n = runs_list(app_cache, (const char *const[]){id[0], id[1]}, runs.e, RUNS_MAX);
  runs.armed = -1;
}
static const char *run_mode(const RunEntry *e) {
  static const char *const names[2][6] = {{"", "Solo", "Koop", "Multiworld", "Gegeneinander", "Boss-Rush"}, {"", "Solo", "Co-op", "Multiworld", "Versus", "Boss Rush"}};
  return e->daily ? "Daily Seed" : names[menu_english][e->run.mode];
}
static void run_rows(MultiplayerMenu *m, int action[MULTI_ROWS]) {
  static char label[RUNS_MAX][48];
  for (int i = 0; i < runs.n && m->rows + 1 < MULTI_ROWS; i++) {
    const RunEntry *e = &runs.e[i];
    MultiplayerRow *r = add_row(m, action, RUN_PICK + i, false);
    char when[24] = "?";
    time_t t = (time_t)e->when;
    if (e->when) strftime(when, sizeof when, TR("%d.%m.%Y %H:%M", "%Y-%m-%d %H:%M"), localtime(&t));
    if (e->run.players > 1) snprintf(label[i], sizeof label[i], TR("%s, %d Spieler", "%s, %d players"), run_mode(e), e->run.players);
    else snprintf(label[i], sizeof label[i], "%s", run_mode(e));
    r->label = label[i];
    r->done = e->finished;
    snprintf(r->value, sizeof r->value, "%s%s", e->run.seed, e->finished ? TR("  geschafft", "  done") : e->lost ? TR("  verloren", "  lost") : "");
    int minutes = (int)(e->ms / 60000), n = 0;
    if (e->run.mode == RANDO_RUSH) n = snprintf(r->sub, sizeof r->sub, TR("Kämpfe %d/%d", "Fights %d/%d"), e->found, e->all);
    else {
      n = snprintf(r->sub, sizeof r->sub, TR("Essenzen %d", "Essences %d"), e->essences);
      if (e->goal) n += snprintf(r->sub + n, sizeof r->sub - (size_t)n, "/%d", e->goal);
      n += snprintf(r->sub + n, sizeof r->sub - (size_t)n, TR("   Fundorte %d/%d", "   Checks %d/%d"), e->found, e->all);
    }
    snprintf(r->sub + n, sizeof r->sub - (size_t)n, TR("   %d:%02d Std.   %s", "   %d:%02d h   %s"), minutes / 60, minutes % 60, when);
    r = add_row(m, action, RUN_DROP + i, true);
    if (runs.armed == i) { r->label = TR("Sicher?", "Sure?"); r->strong = r->danger = true; }
  }
}
// Told from the page: a run is chosen (true: on with it), or deleted at the second press.
static bool run_picked(int what) {
  int i = what >= RUN_DROP ? what - RUN_DROP : what - RUN_PICK;
  if (i < 0 || i >= runs.n) return false;
  const RunEntry *e = &runs.e[i];
  if (what < RUN_DROP) {
    runs.armed = -1;
    if (e->lost) { show_status(TR("Dieser Boss-Rush ist verloren. Beginne einen neuen", "This boss rush is lost. Begin a new one")); return false; }
    runs.chosen = e->run;
    runs.any = true;
    return true;
  }
  if (runs.armed != i) { runs.armed = i; return false; }
  RandoRun last;
  char folder[RUN_NAME] = "", path[1100];
  snprintf(path, sizeof path, "%srandomizer.txt", app_cache);
  if (run_file_read(path, &last, NULL)) run_folder(&last, folder, sizeof folder);
  if (rando_on()) {                     // it may be this one that the lobby still holds
    char held[RUN_NAME];
    run_folder(rando_run(), held, sizeof held);
    if (!strcmp(held, e->folder)) { race_stop(); rando_stop(); cross_path[0] = 0; stats_load(""); }
  }
  bool ok = run_delete(app_cache, e->folder);
  fprintf(stderr, "runs: %s %s\n", ok ? "deleted" : "could not delete all of", e->folder);
  if (ok && !strcmp(folder, e->folder)) SDL_RemovePath(path);
  show_status(ok ? TR("Durchgang gelöscht", "Run deleted") : TR("Nicht alles ließ sich löschen", "Not all of it could be deleted"));
  runs_look();
  return false;
}
static void hero_row(MultiplayerMenu *m, int action[MULTI_ROWS], bool beside) {
  MultiplayerRow *r = add_row(m, action, MULTI_HERO, beside);
  int h = hero_chosen();
  snprintf(r->value, sizeof r->value, "%s", beside && h == HERO_LINK ? "Link" : beside && h == HERO_ZELDA ? "Zelda" : heroes[h].name[menu_english]);
  r->enabled = hero_there(HERO_LINK);
}
static void daily_today(RandoRun *q) {
  time_t now = time(NULL);
  const struct tm *d = localtime(&now);
  setup_daily(d->tm_year + 1900, d->tm_mon + 1, d->tm_mday, q);
}
static void start_rows(MultiplayerMenu *m, int action[MULTI_ROWS]) {
  const NetInfo *n = net_info();
  bool any = resume.rom[0] || resume.rom[1], on = n->status != NET_OFF && n->status != NET_FAILED, theirs = guest();
  MultiplayerRow *r;
  if (!resume.rom[0] || !resume.rom[1]) {
    r = add_row(m, action, START_ROM, false);
    snprintf(r->value, sizeof r->value, "%s", !any ? TR("Ages und Seasons", "Ages and Seasons") : resume.rom[0] ? TR("Seasons fehlt", "Seasons is missing") : TR("Ages fehlt", "Ages is missing"));
    r->strong = !any;
  }
  if (theirs) {
    r = add_switch(m, action, MULTI_READY, false, im_ready && any);
    r->enabled = n->status == NET_CONNECTED && any;
  } else {
    for (int k = 0; k < 2; k++) {
      if ((k == 0) == resume.rando_first ? resume.randomizer : false) snprintf((r = add_row(m, action, START_RANDO, false))->value, sizeof r->value, "%s", resume.rando_text);
      if ((k == 0) != resume.rando_first ? resume.normal : false) snprintf((r = add_row(m, action, START_NORMAL, false))->value, sizeof r->value, "%s", resume.normal_text);
    }
    r = add_row(m, action, START_NEW, false);
    r->enabled = any;
    if (hosting()) r->label = TR("Lobby & Spiel einrichten", "Lobby & game setup");
    else {
      RandoRun q;
      daily_today(&q);
      r = add_row(m, action, START_DAILY, false);
      r->enabled = resume.rom[0] && resume.rom[1];
      if (menu_english) snprintf(r->value, sizeof r->value, "%.4s-%.2s-%.2s", q.seed + 6, q.seed + 10, q.seed + 12);
      else snprintf(r->value, sizeof r->value, "%.2s.%.2s.%.4s", q.seed + 12, q.seed + 10, q.seed + 6);
    }
  }
  r = add_row(m, action, on ? MULTI_STOP : MULTI_JOIN, false);
  r->enabled = any || on;
  if (on) r->label = theirs ? TR("Lobby verlassen", "Leave lobby") : TR("Lobby schließen", "Close lobby");
  if (hosting()) add_row(m, action, MULTI_ANSWER, false);
  r = add_row(m, action, MULTI_NAME, false);
  snprintf(r->value, sizeof r->value, "%s", shown_name());
  hero_row(m, action, false);
  if (!theirs) {
    static char mods_label[40];
    snprintf(mods_label, sizeof mods_label, TR("Mods (%d aktiv)", "Mods (%d active)"), mods_active());
    add_row(m, action, START_MODS, false)->label = mods_label;
  }
  r = add_row(m, action, START_FEATS, false);
  snprintf(r->value, sizeof r->value, TR("%d von %d", "%d of %d"), feats_count(), FEATS);
  add_row(m, action, START_FILES, false);
  add_row(m, action, START_QUIT, false);
}

// The rings: what is in the box and on his finger, those nobody has looked at yet, and the rest.
static void ring_rows(MultiplayerMenu *m, int action[MULTI_ROWS]) {
  Rings g = rings_look(paused_game.gb);
  MultiplayerRow *r;
  static char slot_name[RING_BOX][40];
  for (int i = 0; i < g.slots; i++) {
    r = add_row(m, action, RING_SLOT + i, false);
    snprintf(slot_name[i], sizeof slot_name[i], "%s", g.box[i] == RING_NONE ? TR("leer", "empty") : coop_ring_name(g.box[i], !menu_english));
    r->label = slot_name[i];
    r->enabled = g.ready && g.box[i] != RING_NONE;
    if (g.box[i] != RING_NONE) snprintf(r->value, sizeof r->value, "%s", g.worn == g.box[i] ? TR("angelegt", "worn") : TR("in der Box", "in the box"));
    if (!i) r->section = TR("RING-BOX", "RING BOX");
  }
  r = add_row(m, action, RING_ALL, false);
  r->section = TR("NOCH NICHT GESCHÄTZT", "NOT APPRAISED YET");
  r->enabled = g.ready && g.waiting && g.rupees >= RING_PRICE;
  if (!g.waiting) snprintf(r->value, sizeof r->value, "%s", TR("keine neuen", "no new ones"));
  else snprintf(r->value, sizeof r->value, TR("%d Stück, du hast %d Rubine", "%d, you have %d rupees"), g.waiting, g.rupees);
  int n = 0;
  for (int i = 0; i < RINGS_ALL && m->rows < MULTI_ROWS; i++) {
    if (!(g.owned >> i & 1)) continue;
    r = add_row(m, action, RING_PICK + i, n & 1);
    r->enabled = g.ready && g.slots;
    for (int k = 0; k < g.slots; k++) if (g.box[k] == i) { r->done = true; snprintf(r->value, sizeof r->value, "%s", TR("in der Box", "in the box")); }
    if (!n++) r->section = TR("DEINE RINGE", "YOUR RINGS");
  }
  if (!n) { r = add_row(m, action, RING_NOTHING, false); r->section = TR("DEINE RINGE", "YOUR RINGS"); r->enabled = false; }
  if (!g.ready) snprintf(m->status, sizeof m->status, "%s", TR("Gerade geht es nicht. Versuche es, wenn Link frei herumläuft.", "Not now. Try again when Link can walk about."));
  m->fact = TR("Geschätzte Ringe", "Appraised rings");
  snprintf(m->places, sizeof m->places, TR("%d von 64", "%d of 64"), n);
}
static void ring_go(int what) {
  GB *gb = paused_game.gb;
  char line[160];
  if (what == RING_ALL) {
    int ring = 0, n = 0, again = 0;
    bool twice;
    while (rings_appraise(gb, &ring, &twice)) { n++; again += twice; }
    if (!n) return;
    if (n == 1) snprintf(line, sizeof line, again ? TR("%s, den hast du schon: 30 Rubine zurück", "%s, which you have already: 30 rupees back") : TR("Geschätzt: %s", "Appraised: %s"), coop_ring_name(ring, !menu_english));
    else snprintf(line, sizeof line, TR("%d Ringe geschätzt, davon %d neu", "%d rings appraised, %d of them new"), n, n - again);
    show_status(line);
  } else if (what >= RING_PICK) {
    if (!rings_pack(gb, what - RING_PICK)) show_status(TR("Die Ring-Box ist voll. Nimm erst einen heraus", "The ring box is full. Take one out first"));
  } else rings_wear(gb, what - RING_SLOT);
}

enum { GIFT_STEP = 50 };
static bool rivals(void);
static void gift_rows(MultiplayerMenu *m, int action[MULTI_ROWS]) {
  static char names[MULTI_CHOICES][24];
  static const char *shown[MULTI_CHOICES], *const amounts[] = {"50", "100", "150", "200"};
  int n = 0, at = 0, rupees, rings_n = 0;
  uint64_t rings;
  for (int p; n < NET_PLAYERS - 1 && (p = gift_player(n)); n++) {
    snprintf(names[n], sizeof names[n], "%s", coop_name(p, !menu_english));
    shown[n] = names[n];
    if (p == gift.to) at = n;
  }
  gift.to = gift_player(at);
  bool ready = coop_purse(paused_game.gb, &rupees, &rings) && gift.to && gRemote[gift.to].now.in_game;
  MultiplayerRow *r = add_choice(m, action, GIFT_TO, false, n, shown, at);
  r->enabled = n > 0;
  add_choice(m, action, GIFT_AMOUNT, false, 4, amounts, gift.step)->section = TR("RUBINE", "RUPEES");
  r = add_row(m, action, GIFT_RUPEES, false);
  r->enabled = ready && rupees >= (gift.step + 1) * GIFT_STEP;
  if (gift.armed == GIFT_RUPEES) snprintf(r->value, sizeof r->value, TR("Wirklich schenken?", "Really give?"));
  else snprintf(r->value, sizeof r->value, TR("du hast %d", "you have %d"), rupees);
  for (int i = 0; i < 64; i++) {
    if (!(rings >> i & 1)) continue;
    r = add_row(m, action, GIFT_RING + i, rings_n & 1);
    r->label = coop_ring_name(i, true);
    r->enabled = ready;
    if (gift.armed == GIFT_RING + i) snprintf(r->value, sizeof r->value, TR("Wirklich?", "Really?"));
    if (!rings_n++) r->section = TR("RINGE", "RINGS");
  }
  if (!rings_n) { r = add_row(m, action, GIFT_NONE, false); r->section = TR("RINGE", "RINGS"); r->enabled = false; }
  if (!n) snprintf(m->status, sizeof m->status, TR("Gerade ist kein Mitspieler verbunden.", "No other player is connected."));
  else if (gift.to && !gRemote[gift.to].now.in_game) snprintf(m->status, sizeof m->status, TR("%s ist gerade nicht im Spiel. Sobald sein Spiel läuft, kannst du schenken.", "%s is not in the game. You can give once his game runs."), coop_name(gift.to, !menu_english));
  else if (!ready) snprintf(m->status, sizeof m->status, TR("Gerade geht es nicht. Schließe das Menü, und versuche es, wenn Link frei herumläuft.", "Not now. Close the menu and try again when Link can walk about."));
}

// Enter on a present: asks once more, then it goes.
static void gift_go(int what) {
  if (gift.armed != what) { gift.armed = what; return; }
  gift.armed = -1;
  char line[80];
  int amount = (gift.step + 1) * GIFT_STEP;
  bool ok = what == GIFT_RUPEES ? coop_give_rupees(paused_game.gb, gift.to, amount) : coop_give_ring(paused_game.gb, gift.to, what - GIFT_RING);
  if (!ok) snprintf(line, sizeof line, TR("Das Geschenk ging nicht hinaus", "The present could not be sent"));
  else if (what == GIFT_RUPEES) snprintf(line, sizeof line, TR("%d Rubine an %s geschickt", "%d rupees sent to %s"), amount, coop_name(gift.to, !menu_english));
  else snprintf(line, sizeof line, TR("%s an %s geschickt", "%s sent to %s"), coop_ring_name(what - GIFT_RING, !menu_english), coop_name(gift.to, !menu_english));
  show_status(line);
  fprintf(stderr, "multiplayer: gift: %s\n", line);
}

// Who is there, and how the connection stands. wide: with all there is to say about it.
static void lobby_fill(MultiplayerMenu *m, bool wide) {
  const NetInfo *n = net_info();
  uint64_t now = SDL_GetTicks();
  bool host = hosting(), on = n->status != NET_OFF && n->status != NET_FAILED;
  int seats = host ? n->players : guest() ? NET_PLAYERS : setup_players(), here = 0;
  m->status[0] = 0;
  m->lobby = on || n->status == NET_FAILED || (multi_page == PAGE_SETUP && seats > 1);
  if (!m->lobby) return;
  for (int p = 1; p <= NET_PLAYERS; p++) {
    HubPlayer *q = &m->player[p - 1];
    const PlayerState *s = &gRemote[p].now;
    bool me = p == (guest() ? n->player : 1);
    *q = (HubPlayer){.me = me, .there = me || gRemote[p].there};
    if (q->there) q->face = hero_picture(p, me ? hero_chosen() : hero_there(s->hero) ? s->hero : HERO_LINK, 2, 0, false, coop_palette(p));
    q->shown = p <= seats && (on || multi_page == PAGE_SETUP) && (!guest() || q->there);
    if (n->status == NET_JOINING && !gRemote[p].there) q->shown = false;
    here += q->there && !me;
    if (me) {
      snprintf(q->name, sizeof q->name, "%s", shown_name());
      snprintf(q->doing, sizeof q->doing, p == 1 ? TR("Du, Host", "You, host") : TR("Du", "You"));
      q->ready = guest() && !playing ? im_ready : true;
    } else if (q->there) {
      snprintf(q->name, sizeof q->name, "%s", coop_name(p, !menu_english));
      size_t at = (size_t)snprintf(q->doing, sizeof q->doing, "%s", !s->in_game ? p == 1 ? TR("Host, im Hub", "Host, in the hub") : TR("im Hub", "in the hub") : playing && coop_together(&coop_local, p) ? TR("in deinem Raum", "in your room") : s->seasons ? "in Seasons" : "in Ages");
      if (n->ping_ms[p] >= 0) snprintf(q->doing + at, sizeof q->doing - at, ", %d ms", n->ping_ms[p]);
      q->ready = s->in_game || s->ready || p == 1;
    } else snprintf(q->name, sizeof q->name, "%s", host && coop_known_name(p)[0] ? coop_known_name(p) : TR("Platz frei", "Free"));
  }
  if (host) {
    static char badge[40];
    int missing = seats - 1 - here;
    m->badge = missing ? BADGE_WAIT : BADGE_ON;
    snprintf(badge, sizeof badge, missing ? TR("Offen, %d von %d da", "Open, %d of %d here") : TR("Alle da", "All here"), here + 1, seats);
    m->badge_text = badge;
    if (n->lan_ip) lobby_encode(n->lan_ip, n->port, m->lan_code);
    snprintf(m->net_code, sizeof m->net_code, "%s", invite[0] ? invite : now - invite_from < 8000 ? TR("wird ermittelt", "looking it up") : TR("nicht möglich", "not possible"));
    int asked = SDL_GetAtomicInt(&router.state);
    bool behind = asked == ROUTER_OPEN && router.port.public_ip && (net_private(router.port.public_ip) || (n->public_ip && n->public_ip != router.port.public_ip));
    bool straight = asked == ROUTER_OPEN && !behind;
    if (n->nat == NAT_BLOCKED && !straight) snprintf(m->status, sizeof m->status, TR("UDP ist gesperrt, kein STUN-Server antwortet. Erlaube Oracles in der Firewall oder nimm ein anderes Netz.", "UDP is blocked, no STUN server answers. Allow Oracles in the firewall or use another network."));
    else if (n->nat == NAT_SYMMETRIC && !straight) snprintf(m->status, sizeof m->status, TR("Symmetrisches NAT%s: Das Beitreten klappt damit nur manchmal. Lass besser jemand anderen hosten.", "Symmetric NAT%s: joining only works now and then. Better let someone else host."), behind ? TR(" (DS-Lite oder CGNAT)", " (DS-Lite or CGNAT)") : "");
    else if (meeting()->stage == MEET_NO_BOARD && !straight && missing) snprintf(m->status, sizeof m->status, TR("Der Treffpunkt im Internet ist nicht erreichbar. Lass dir den Antwort-Code des Mitspielers geben und tippe ihn unter Antwort-Code eingeben ein (%s).", "The meeting place on the internet can't be reached. Ask the other player for his answer code and type it in under Enter answer code (%s)."), playing ? "Pause > Mehrspieler" : "Startseite des Hubs");
    else if (wide && straight) snprintf(m->status, sizeof m->status, TR("Port %d ist im Router freigegeben. Freunde kommen mit dem Internet-Code direkt herein.", "Port %d is open in the router. Friends get straight in with the internet code."), router.port.outside_port);
    else if (wide && (n->nat == NAT_CONE || n->nat == NAT_NONE)) snprintf(m->status, sizeof m->status, TR("Dein Anschluss: %s. Freunde kommen ohne Portfreigabe herein.", "Your connection: %s. Friends get in without an open port."), nat_name(n->nat));
    else if (missing && !playing) snprintf(m->status, sizeof m->status, TR("Gib deinen Freunden den Code. Du siehst hier sofort, wer da ist.", "Give your friends the code. You see here at once who is there."));
  } else if (n->status == NET_JOINING) {
    int secs = (int)((now - joining.since) / 1000);
    const Meeting *meet = meeting();
    m->badge = BADGE_WAIT;
    m->badge_text = TR("Verbinde...", "Connecting...");
    if (!joining.code[0] || !joining.first) snprintf(m->status, sizeof m->status, TR("Verbinde seit %d s.", "Connecting for %d s."), secs);
    else if (meet->stage == MEET_NO_BOARD) {
      snprintf(m->status, sizeof m->status, TR("Der Treffpunkt im Internet ist nicht erreichbar. Gib dem Host deinen Antwort-Code, er tippt ihn unter Antwort-Code eingeben ein. (%d s)", "The meeting place on the internet can't be reached. Give the host your answer code, he types it in under Enter answer code. (%d s)"), secs);
      if (n->public_ip) lobby_encode(n->public_ip, n->public_port, m->net_code);
    } else snprintf(m->status, sizeof m->status, TR("%s (%d s) Dein Anschluss: %s.", "%s (%d s) Your connection: %s."), meet->stage == MEET_ANSWERED ? TR("Der Host ist da, beide Router werden geöffnet.", "The host is there, both routers are being opened.") : meet->stage == MEET_WAITING ? TR("Warte auf den Host.", "Waiting for the host.") : TR("Der Weg durch den Router wird gesucht.", "Looking for the way through the router."), secs, nat_name(n->nat));
  } else if (n->status == NET_CONNECTED) {
    m->badge = BADGE_ON;
    m->badge_text = TR("Verbunden", "Connected");
    if (start.open) snprintf(m->status, sizeof m->status, TR("Es geht los, sobald %s das Spiel startet.", "It begins as soon as %s starts the game."), coop_name(1, !menu_english));
  } else if (n->status == NET_FAILED) {
    m->badge = BADGE_BAD;
    m->badge_text = TR("Fehler", "Error");
    snprintf(m->status, sizeof m->status, "%s", n->error);
  } else {
    m->badge = BADGE_OFF;
    m->badge_text = TR("Noch zu", "Closed");
  }
}

// About how long a run takes, by what there is to look for. A rule of thumb.
static void run_length(const RandoRun *q, int places, int damage, bool fast, char *out, size_t size) {
  if (q->mode == RANDO_OFF) { snprintf(out, size, TR("25 bis 35 Std.", "25 to 35 h")); return; }
  float h = 5 + places * 0.028f;
  if (q->options & RANDO_ENTRANCES) h += 1;
  if (q->options & RANDO_BOSS_SWAP) h += 0.5f;
  if (!(q->options & RANDO_SWORD)) h += 0.3f;
  h += (damage - 1) * 0.7f + (fast ? 0.5f : 0);
  if (q->mode == RANDO_SHARED) h /= SDL_powf((float)q->players, 0.6f);
  if (q->mode == RANDO_MULTI) h *= 1.1f;
  snprintf(out, size, TR("%d bis %d Std.", "%d to %d h"), (int)SDL_roundf(h * 0.85f), (int)SDL_ceilf(h * 1.2f));
}

enum { SETUP_PARTS = 3 };
static void setup_rows(MultiplayerMenu *m, int action[MULTI_ROWS]) {
  static const char *const worlds_[] = {"Ages", "Seasons"}, *const counts[] = {"1", "2", "3"}, *const times[] = {"1x", "2x", "3x", "4x"}, *const speeds_[2][2] = {{"Normal", "Schnell"}, {"Normal", "Fast"}};
  const char *const *speeds = speeds_[menu_english];
  bool theirs = guest(), rando, intro = !setup.keep_intro;
  RandoRun now = *rando_run(), last;
  if (!theirs) { now.mode = setup.mode; now.players = setup_players(); now.options = setup.options; now.start = setup.start; }
  else intro = !now.keep_intro;
  bool rush = now.mode == RANDO_RUSH;
  int rules = theirs ? gDifficulty.rules : setup.rules;
  rando = now.mode != RANDO_OFF && !rush;
  int damage = theirs ? gDifficulty.damage : setup.damage, places = rando ? rando_count(theirs ? now.options : rando_new_options(now.options)) : 0;
  bool fast = theirs ? gDifficulty.fast : setup.fast;
  m->dashboard = true;
  m->hint = TR("Hoch/Runter: Zeile    Links/Rechts: ändern oder Spalte    Q/E oder L/R: Reiter    Enter/A: auswählen    Esc/B: zurück", "Up/Down: row    Left/Right: change or column    Q/E or L/R: tab    Enter/A: select    Esc/B: back");
  const char *names[PRESETS];
  int same = -1;
  for (int k = 0; k < PRESETS; k++) { names[k] = presets[k].name[menu_english]; if (rando && (now.options & RANDO_ALL) == presets[k].options && !(now.options & RANDO_TRADES) == (k != PRESET_CHAOS) && (!presets[k].shared || now.mode == RANDO_SHARED)) same = k; }
  MultiplayerRow *r = add_choice(m, action, SETUP_PRESET, false, PRESETS, names, same);
  r->kind = ROW_PRESETS;
  r->marked = preset_at;
  const char *const parts[SETUP_PARTS] = {TR("Spiel & Lobby", "Game & Lobby"), rando ? "Randomizer-Pool" : TR("Randomizer-Pool (aus)", "Randomizer-Pool (off)"), TR("Komfort & Regeln", "Comfort & Rules")};
  r = add_choice(m, action, SETUP_TABS, false, SETUP_PARTS, parts, setup_tab);
  r->kind = ROW_TABS;
  r->dim = rando ? 0 : 1 << 1;
  int from[SETUP_PARTS + 1] = {m->rows};          // the first row of each part
  r = add_choice(m, action, SETUP_MODE, false, 6, short_modes, now.mode);
  add_choice(m, action, SETUP_WORLD, false, 2, worlds_, rush ? 1 : now.start)->enabled = !rush;
  add_choice(m, action, SETUP_PLAYERS, true, 3, counts, (theirs && now.mode == RANDO_OFF ? NET_PLAYERS : now.players) - 1);
  r = add_row(m, action, SETUP_SEED, false);
  snprintf(r->value, sizeof r->value, "%s", !rando ? "-" : theirs ? now.seed : setup.seed[0] ? setup.seed : TR("Zufall", "Random"));
  if (strlen(r->value) > 14) snprintf(r->value + 12, sizeof r->value - 12, "...");
  r->enabled = rando;
  r = add_row(m, action, SETUP_DICE, true);
  r->enabled = rando;
  r->label = TR("Neu würfeln", "Roll anew");
  add_row(m, action, SETUP_COPY, true);
  add_row(m, action, SETUP_PASTE, true);
  r = add_row(m, action, MULTI_NAME, false);
  snprintf(r->value, sizeof r->value, "%s", shown_name());
  hero_row(m, action, true);
  r = add_switch(m, action, SETUP_UPNP, true, setup.upnp);
  r->enabled = setup_players() > 1;
  if (hosting()) {
    r = add_row(m, action, MULTI_COPY_NET, false);
    r->kind = ROW_CODE;
    r->enabled = invite[0] != 0;
    snprintf(r->value, sizeof r->value, "%s", m->net_code);
    r = add_row(m, action, MULTI_COPY_LAN, true);
    r->kind = ROW_CODE;
    r->enabled = m->lan_code[0] != 0;
    snprintf(r->value, sizeof r->value, "%s", m->lan_code[0] ? m->lan_code : TR("kein Netzwerk", "no network"));
  } else {
    r = add_row(m, action, SETUP_CODE, false);
    r->kind = ROW_CODE;
    r->enabled = false;
    snprintf(r->value, sizeof r->value, "%s", now.players > 1 ? TR("kommt mit dem Öffnen der Lobby", "comes with the lobby") : TR("ab 2 Spielern", "from 2 players on"));
  }
  from[1] = m->rows;
  for (int what = SETUP_CHESTS; what <= SETUP_BOSS_SWAP; what++) {
    uint32_t bits = setup_bits(what);
    r = add_switch(m, action, what, (what - SETUP_CHESTS) & 1, rando && (now.options & bits) == bits);
    if (rando && now.options & bits && !r->on) snprintf(r->value, sizeof r->value, TR("teilweise", "partly"));
    r->enabled = rando;
    if (what == SETUP_CHESTS && !rando) r->section = rush ? TR("AUS: IM BOSS-RUSH IST NICHTS GEMISCHT", "OFF: NOTHING IS MIXED IN THE BOSS RUSH") : TR("AUS: IM MODUS NORMAL IST NICHTS GEMISCHT", "OFF: NOTHING IS MIXED IN THE NORMAL MODE");
  }
  r = add_switch(m, action, SETUP_CROSS, false, rando && now.options & RANDO_CROSS);
  r->enabled = rando;
  add_switch(m, action, SETUP_BAG, true, rando && now.options & RANDO_BAG)->enabled = rando;
  const char *const flutes[] = {"Standard", TR("Einzeln", "Singly")};
  add_switch(m, action, SETUP_TRADES, false, rando && now.options & RANDO_TRADES)->enabled = rando;
  add_switch(m, action, SETUP_RACE, true, rando && now.options & RANDO_RACE)->enabled = rando;
  const char *const goals[] = {"Standard (8)", TR("Pro Welt", "Per world"), TR("Gesamt", "Total"), TR("Zufällig", "Random")};
  add_choice(m, action, SETUP_GOAL, false, 4, goals, rando ? goal_kind(now.options) : 0)->enabled = rando;
  r = add_row(m, action, SETUP_GOAL_N, false);
  int kind = goal_kind(now.options);
  r->enabled = rando && (kind == GOAL_IS_EACH || kind == GOAL_IS_TOTAL);
  if (!rando) snprintf(r->value, sizeof r->value, "-");
  else if (kind == GOAL_IS_RANDOM) snprintf(r->value, sizeof r->value, "%s", TR("4 bis 14, geheim", "4 to 14, secret"));
  else if (kind == GOAL_IS_ALL) snprintf(r->value, sizeof r->value, "%s", TR("8 pro Welt", "8 per world"));
  else snprintf(r->value, sizeof r->value, kind == GOAL_IS_EACH ? TR("<  %d von 8  >", "<  %d of 8  >") : TR("<  %d von 16  >", "<  %d of 16  >"), goal_number(now.options));
  add_choice(m, action, SETUP_FLUTES, true, 2, flutes, rando && now.options & RANDO_FLUTES)->enabled = rando;
  from[2] = m->rows;
  r = add_switch(m, action, SETUP_SWORD, false, rando && now.options & RANDO_SWORD);
  r->enabled = rando;
  add_switch(m, action, SETUP_INTRO, true, rando && intro)->enabled = rando;
  add_switch(m, action, SETUP_HERO, false, rules & RULE_HERO);
  add_switch(m, action, SETUP_HEARTS, true, rules & RULE_HEARTS && now.mode != RANDO_RIVALS)->enabled = now.mode != RANDO_RIVALS;
  add_switch(m, action, SETUP_CHAOS, false, rules & RULE_CHAOS && !rush)->enabled = !rush;
  add_switch(m, action, SETUP_MUSIC, true, rules & RULE_MUSIC);
  add_choice(m, action, SETUP_DAMAGE, false, DAMAGE_MAX, times, damage - 1);
  add_choice(m, action, SETUP_SPEED, true, 2, speeds, fast);
  add_switch(m, action, SETUP_SHARED, false, theirs ? gDifficulty.shared_bosses : setup.shared_bosses);
  add_switch(m, action, SETUP_BAR, true, theirs ? gDifficulty.boss_bar : setup.boss_bar);
  add_switch(m, action, SETUP_PVP, false, coop_pvp_chosen() && !rush && now.mode != RANDO_RIVALS)->enabled = !rush && now.mode != RANDO_RIVALS;
  from[SETUP_PARTS] = m->rows;
  int first = from[setup_tab], count = from[setup_tab + 1] - first, up = m->row[first].line - m->row[from[0]].line;
  for (int i = 0; i < count; i++) {               // only the part that is open
    m->row[from[0] + i] = m->row[first + i];
    m->row[from[0] + i].line -= up;
    action[from[0] + i] = action[first + i];
  }
  m->rows = from[0] + count;
  if (theirs) {
    for (int i = 0; i < m->rows; i++) if (action[i] != MULTI_NAME && action[i] != MULTI_HERO && action[i] != SETUP_TABS) m->row[i].enabled = false;
    snprintf(m->status, sizeof m->status, TR("%s legt den Spielmodus fest. Dein Spiel stellt sich von selbst um.", "%s decides on the mode. Your game follows by itself."), coop_name(1, !menu_english));
  } else {
    last_run_load(app_cache, &last);
    if (!start.open && !rando_on() && last.mode != RANDO_OFF) {
      r = add_row(m, action, SETUP_AGAIN, false);
      r->side = true;
      snprintf(r->value, sizeof r->value, "%s", last.seed);
    }
    r = add_row(m, action, SETUP_START, false);
    r->side = r->strong = true;
    if (start.open && setup_players() > 1 && !hosting()) r->label = TR("Lobby öffnen", "Open lobby");
    else if (!start.open) r->label = TR("Übernehmen und starten", "Apply and start");
  }
  if (rando) snprintf(m->places, sizeof m->places, now.mode == RANDO_MULTI ? TR("%d (je %d)", "%d (%d each)") : "%d", places * (now.mode == RANDO_MULTI ? now.players : 1), places);
  if (rush) {
    m->fact = TR("Kämpfe hintereinander", "Fights in a row");
    snprintf(m->places, sizeof m->places, "%d", RUSH_FIGHTS);
  } else run_length(&now, places, damage * (rules & RULE_HERO ? 2 : 1), fast, m->length, sizeof m->length);
}

static void multi_refresh(int action[MULTI_ROWS]) {
  MultiplayerMenu *m = &multi_ui.m;
  const NetInfo *n = net_info();
  // the row that is marked stays marked when others come or go above it
  static int page_was = -1, rows_was, action_was[MULTI_ROWS];
  int marked = page_was == multi_page && m->sel < rows_was ? action_was[m->sel] : -1;
  char asked[sizeof m->status];
  snprintf(asked, sizeof asked, "%s", m->status);               // what the pages with a keyboard say stays
  m->rows = 0;
  m->net_name = m->note_title = m->badge_text = NULL;
  m->lan_code[0] = m->net_code[0] = m->note[0] = m->status[0] = m->places[0] = m->length[0] = 0;
  m->lobby = m->dashboard = false;
  m->hero = NULL;
  m->fact = NULL;
  m->home = multi_page == PAGE_START;
  m->version = "v" COOP_VERSION;
  m->hint = TR("Hoch/Runter: wählen    Enter/A: auswählen    Esc/B: zurück", "Up/Down: choose    Enter/A: select    Esc/B: back");
  for (int g = 0; g < 2; g++) m->rom[g] = resume.rom[g];
  snprintf(m->name, sizeof m->name, "%s", shown_name());
  m->pad[0] = 0;
  int pads_n = 0;
  SDL_JoystickID *ids = SDL_GetGamepads(&pads_n);
  if (ids && pads_n) snprintf(m->pad, sizeof m->pad, pads_n > 1 ? TR("%d Controller", "%d controllers") : TR("Controller verbunden", "Controller connected"), pads_n);
  SDL_free(ids);
#define ADD(a) add_row(m, action, a, false)
  m->title = multi_page == PAGE_CODE ? TR("Lobby beitreten", "Join a lobby") : multi_page == PAGE_ANSWER ? TR("Antwort-Code", "Answer code") : multi_page == PAGE_MULTI ? TR("Mehrspieler", "Multiplayer") : multi_page == PAGE_SEED ? "Seed" : multi_page == PAGE_NAME ? TR("Dein Name", "Your name") : multi_page == PAGE_HERO ? TR("Charakter wählen", "Choose a character") : multi_page == PAGE_MODS ? "Mods" : multi_page == PAGE_FEATS ? TR("Erfolge", "Achievements") : multi_page == PAGE_RINGS ? TR("Ringe", "Rings") : multi_page == PAGE_RUNS ? TR("Randomizer fortsetzen", "Continue randomizer") : multi_page == PAGE_GIFT ? TR("Verschenken", "Give away") : multi_page == PAGE_START ? "Oracle of Ages + Seasons" : TR("Spiel & Randomizer", "Game & randomizer");
  if (multi_page == PAGE_SEED) {
    ADD(SEED_OK);
    add_row(m, action, SEED_RANDOM, true);
    add_row(m, action, MULTI_PASTE, true);
    snprintf(m->note, sizeof m->note, TR("Bis zu %d Buchstaben und Ziffern. Derselbe Seed mit denselben Optionen versteckt immer alles gleich.", "Up to %d letters and digits. The same seed with the same options always hides everything alike."), RANDO_SEED_MAX);
  } else if (multi_page == PAGE_NAME) {
    ADD(NAME_OK);
    if (own.typed[0]) add_row(m, action, NAME_LINK, true);
    snprintf(m->note, sizeof m->note, TR("Bis zu %d Zeichen. So heißt du für alle Mitspieler: in den Textboxen, in den Läden, in Meldungen und in der spoiler.txt.", "Up to %d characters. That is your name for everybody: in text boxes, shops, messages and in spoiler.txt."), NET_NAME);
  } else if (multi_page == PAGE_ANSWER) {
    ADD(ANSWER_OK);
    add_row(m, action, MULTI_PASTE, true);
    snprintf(m->note, sizeof m->note, TR("Nur nötig, wenn das Spiel deines Mitspielers einen Antwort-Code anzeigt. Danach hat er 25 Sekunden, um hereinzukommen; sonst noch einmal.", "Only needed when the other player's game shows an answer code. He then has 25 seconds to get in; else do it again."));
  } else if (multi_page == PAGE_CODE) {
    ADD(MULTI_CONNECT);
    add_row(m, action, MULTI_PASTE, true);
    snprintf(m->note, sizeof m->note, TR("Eine Adresse wie 192.168.0.5 geht auch. Spielmodus, Seed und Optionen kommen vom Host.", "An address like 192.168.0.5 works, too. Mode, seed and options come from the host."));
  } else if (multi_page == PAGE_START) {
    m->hint = TR("Hoch/Runter: wählen    Enter/A: auswählen    Ganz oben: Sprache    F11: Vollbild", "Up/Down: choose    Enter/A: select    At the top: language    F11: full screen");
    lobby_fill(m, false);
    start_rows(m, action);
  } else if (multi_page == PAGE_HERO) {
    m->hint = TR("Pfeile: ansehen    Enter/A: auswählen    Esc/B: zurück", "Arrows: look    Enter/A: choose    Esc/B: back");
    lobby_fill(m, false);
    m->status[0] = 0;
    for (int h = 0; h < HEROES; h++) {
      MultiplayerRow *r = add_row(m, action, HERO_PICK + h, h && h != HERO_SHADOW && h != HERO_GOLD && (h - (h >= HERO_GOLD ? HERO_GOLD : h >= HERO_SHADOW ? HERO_SHADOW : 0)) % 2);
      snprintf(r->value, sizeof r->value, "%s", h == hero_chosen() ? TR("gewählt", "chosen") : !hero_open(h) ? TR("gesperrt", "locked") : !hero_there(h) ? TR("ROM fehlt", "no ROM") : "");
      if (!h) r->section = TR("SOFORT SPIELBAR", "PLAYABLE AT ONCE");
      if (h == HERO_SHADOW) r->section = TR("ZUM FREISCHALTEN", "TO BE UNLOCKED");
      if (h == HERO_GOLD) r->section = TR("TUNIKA-FARBEN DURCH ERFOLGE", "TUNIC COLOURS FOR ACHIEVEMENTS");
    }
  } else if (multi_page == PAGE_MODS) {
    int active = mods_active();
    ADD(MODS_FOLDER);
    add_switch(m, action, MODS_TRACKER, false, settings.essence_tracker)->section = TR("MITGELIEFERT", "BUILT IN");
    for (int i = 0; i < folder.n; i++) {
      MultiplayerRow *r = add_switch(m, action, MOD_PICK + i, false, !folder.mod[i].off);
      const ModInfo *f = &folder.mod[i].info;
      snprintf(r->value, sizeof r->value, "%s%s", f->ages && f->seasons ? "Ages + Seasons" : f->ages ? "Ages" : "Seasons", f->changes_game ? TR(", ändert das Spiel", ", changes the game") : "");
      if (!i) r->section = TR("AUS DEM MODS-ORDNER", "FROM THE MODS FOLDER");
    }
    snprintf(m->places, sizeof m->places, "%d", active);
  } else if (multi_page == PAGE_FEATS) {
    for (int i = 0; i < FEATS; i++) {
      MultiplayerRow *r = add_row(m, action, FEAT_PICK + i, i & 1);
      snprintf(r->value, sizeof r->value, "%s", feat_done(i) ? TR("geschafft", "done") : "-");
      r->done = feat_done(i);
    }
    m->fact = TR("Geschafft", "Done");
    snprintf(m->places, sizeof m->places, TR("%d von %d", "%d of %d"), feats_count(), FEATS);
  } else if (multi_page == PAGE_RUNS) {
    m->hint = TR("Hoch/Runter: wählen    Enter/A: weiterspielen    Rechts: Löschen    Esc/B: zurück", "Up/Down: choose    Enter/A: go on    Right: delete    Esc/B: back");
    run_rows(m, action);
    m->fact = TR("Begonnene Durchgänge", "Runs begun");
    snprintf(m->places, sizeof m->places, "%d", runs.n);
  } else if (multi_page == PAGE_RINGS) {
    ring_rows(m, action);
  } else if (multi_page == PAGE_GIFT) {
    lobby_fill(m, false);
    m->status[0] = 0;
    gift_rows(m, action);
  } else if (multi_page == PAGE_SETUP) {
    lobby_fill(m, false);
    setup_rows(m, action);
  } else {
    lobby_fill(m, true);
    MultiplayerRow *r = ADD(MULTI_SETUP);
    if (guest()) r->label = TR("Spielmodus ansehen", "See the mode");
    else if (rando_on() || n->player == 1) r->label = TR("Spielmodus ändern", "Change the mode");
    snprintf(r->value, sizeof r->value, "%s", short_modes[rando_run()->mode]);
    r = ADD(MULTI_NAME);
    snprintf(r->value, sizeof r->value, "%s", shown_name());
    hero_row(m, action, false);
    if (n->status == NET_OFF || n->status == NET_FAILED) ADD(MULTI_JOIN);
    else {
      if (playing && coop_anyone() && !rivals() && !rush_on()) ADD(MULTI_GIFT);           // in a rush everybody has what he chose
      bool closed = rivals() || rush_on();
      r = add_switch(m, action, SETUP_PVP, false, coop_pvp_chosen() && !closed);
      r->enabled = !guest() && !closed;
      if (closed) snprintf(r->value, sizeof r->value, "%s", TR("gesperrt", "closed")); else if (guest()) snprintf(r->value, sizeof r->value, "%s", TR("schaltet der Host", "the host decides"));
      if (m->net_code[0]) {
        r = ADD(MULTI_COPY_NET);
        r->kind = ROW_CODE;
        r->enabled = n->player != 1 || invite[0];
        if (n->player != 1) r->label = TR("Antwort-Code", "Answer code");
        snprintf(r->value, sizeof r->value, "%s", m->net_code);
      }
      if (m->lan_code[0]) { r = ADD(MULTI_COPY_LAN); r->kind = ROW_CODE; snprintf(r->value, sizeof r->value, "%s", m->lan_code); }
      if (n->player == 1) ADD(MULTI_ANSWER);
      ADD(MULTI_STOP);
    }
  }
#undef ADD
  if (multi_page == PAGE_CODE || multi_page == PAGE_NAME || multi_page == PAGE_SEED || multi_page == PAGE_ANSWER) snprintf(m->status, sizeof m->status, "%s", asked);
  for (int i = 0; i < m->rows; i++) if (action[i] == marked) m->sel = i;
  if (m->sel >= m->rows) m->sel = 0;
  for (int i = 0; i < m->rows && !m->row[m->sel].enabled; i++) m->sel = (m->sel + 1) % m->rows;
  // the box beside: what is marked
  if (!m->entering && m->rows) {
    int what = action[m->sel];
    m->note_title = m->row[m->sel].label;
    if (what == MULTI_HERO) hero_show(m, hero_chosen());
    if (what >= HERO_PICK && what < MOD_PICK) { hero_seen = what - HERO_PICK; hero_show(m, hero_seen); }
    if (multi_page == PAGE_MODS) m->fact = TR("Aktive Mods", "Active mods");
    if (what >= HERO_PICK && what < MOD_PICK) {
      m->note_title = NULL;
      snprintf(m->note, sizeof m->note, "%s", !hero_open(hero_seen) && hero_is_tunic(hero_seen) ? TR("Diese Farbe gibt es für einen Erfolg. Alle Erfolge stehen im Hub und im Pausemenü unter Erfolge.", "This colour is for an achievement. They are all listed in the hub and the pause menu.") : !hero_open(hero_seen) ? TR("Wer das wohl ist? Der Hinweis oben verrät, wo du suchen musst.", "Who might that be? The hint above tells where to look.") : hero_there(hero_seen) ? TR("Nur das Aussehen ändert sich: Items, Tempo und Trefferfläche bleiben wie bei Link. Beim Schwimmen, Klettern und Fallen passt sich die Figur an.", "Only the looks change: items, speed and what can hit you stay as with Link. The figure follows when he swims, climbs and falls.")
        : TR("Dafür müssen beide Spiele hinzugefügt sein.", "Both games have to be added for this one."));
    } else if (what >= MOD_PICK && what < GIFT_RING) {
      const ModInfo *f = &folder.mod[what - MOD_PICK].info;
      snprintf(m->note, sizeof m->note, "%s%s%s%s%s%s", f->description, f->author[0] ? "  (" : "", f->author, f->author[0] ? ")" : "", f->description[0] || f->author[0] ? "  " : "", TR("Zählt ab dem nächsten Spielstart. Im Mehrspieler sollten alle dieselben Mods benutzen.", "Counts from the next start of a game. In multiplayer everybody should use the same mods."));
    } else snprintf(m->note, sizeof m->note, "%s", what >= RUN_DROP ? runs.armed == what - RUN_DROP ? TR("Noch einmal auswählen löscht diesen Durchgang mit seinen Spielständen für immer. Bewegst du dich weg, passiert nichts.", "Select it once more to delete this run and its saves for good. Move away and nothing happens.") : TR("Löscht diesen Durchgang mit seinen Spielständen. Es wird noch einmal nachgefragt.", "Deletes this run and its saves. You are asked once more.")
      : what >= RUN_PICK ? TR("Macht genau dort weiter, wo du aufgehört hast. Jeder Durchgang behält seine eigenen Spielstände, auch wenn du dazwischen etwas Neues beginnst.", "Goes on right where you left it. Every run keeps its own saves, even when you begin something new in between.") : what >= RING_PICK ? TR("Enter legt den Ring in die Box oder nimmt ihn heraus. In der Box angelegt wird er oben. Was der Ring kann, steht im Ring-Menü des Spiels.", "Enter puts the ring into the box or takes it out. It is put on above, in the box. What it does is in the game's own ring menu.") : what >= RING_SLOT ? TR("Enter legt den Ring an oder ab. Tragen kann Link immer nur einen.", "Enter puts the ring on or takes it off. Link wears one at a time.") : what >= FEAT_PICK ? feat_texts[what - FEAT_PICK].what[menu_english] : what >= GIFT_RING ? TR("Zum Verschenken zweimal auswählen. Der Ring verschwindet aus deiner Sammlung. Hat der andere ihn schon, kommt er zurück.", "Select it twice to give it. The ring leaves your collection. If the other one has it already, it comes back.") : row_text[what].about[menu_english]);
    if (what == START_ROM && rom_error[0]) { m->note_title = TR("Dieses ROM geht nicht", "This ROM does not work"); snprintf(m->note, sizeof m->note, "%s", rom_error); }
    else if (what == START_ROM && !resume.rom[0] != !resume.rom[1])
      snprintf(m->note, sizeof m->note, TR("Es fehlt noch Oracle of %s. Ohne beide Spiele gibt es keinen Randomizer und keine Reise zwischen den Welten. Wähle dein eigenes ROM (USA oder Europa, .gbc oder .zip).", "Oracle of %s is still missing. Without both games there is no randomizer and no trip between the worlds. Choose your own ROM (USA or Europe, .gbc or .zip)."), resume.rom[0] ? "Seasons" : "Ages");
    if (what == START_DAILY) {
      RandoRun q;
      daily_today(&q);
      snprintf(m->note, sizeof m->note, TR("Heute für alle gleich, auf Zeit: Start in %s, %s Start-Schwert, Schaden %dx%s%s. Seed %s. Um Mitternacht kommt ein neuer. Deine Zeit steht am Ende da und in der summary.txt.", "The same for everybody today, against the clock: begins in %s, %s the starting sword, damage %dx%s%s. Seed %s. There is a new one at midnight. Your time is shown at the end and kept in summary.txt."),
               q.start ? "Seasons" : "Ages", q.options & RANDO_SWORD ? TR("mit", "with") : TR("ohne", "without"), q.damage, q.fast ? TR(", schnelle Gegner", ", fast enemies") : "", rules_text(q.rules), q.seed);
    }
    if (what == SETUP_PRESET) { m->note_title = presets[preset_at].name[menu_english]; snprintf(m->note, sizeof m->note, "%s", presets[preset_at].about[menu_english]); }
    if (what == SETUP_SHARED) m->note_title = TR("Gemeinsame Bosskämpfe", "Shared boss fights");
    if (what == SETUP_MODE) {
      static const char *const about_[2][6] = {{"Beide Spiele wie im Original, miteinander verbunden: Items, Ringe und Rubine reisen mit Link. Allein oder zusammen in einer Welt. Nichts ist gemischt.",
        "Allein: Ages und Seasons teilen sich einen Topf. Was du in Labrynna brauchst, kann in einer Truhe in Holodrum liegen und umgekehrt.",
        "Ihr spielt dieselben beiden Welten zusammen. Was einer findet, bekommen alle, und jede Truhe, Tür und jeder Schalter zählt für jeden.",
        "Jeder hat ein eigenes Ages und Seasons. Was du findest, kann jedem gehören und kommt von selbst bei ihm an, auch wenn er gerade nicht da ist.",
        "Ein Wettrennen: Jeder spielt denselben Seed für sich, alle zur selben Zeit. Wer Ganon zuerst besiegt, gewinnt. Der Rennmodus ist dabei immer an.",
        "19 Kämpfe in vier Akten, von Aquamentus bis Ganon, auf Zeit. Du beginnst mit 5 Herzen und einfacher Ausrüstung. Nach jedem Sieg kommen 2 Herzen zurück, und auf drei Podesten liegen Belohnungen. Jeder Spieler hat seine eigenen drei und wählt eine."}, {
        "Both games as they were, but linked: items, rings and rupees travel with Link. Alone or together in one world. Nothing is mixed.",
        "Alone: Ages and Seasons share one pool. What you need in Labrynna may lie in a chest in Holodrum, and the other way round.",
        "You play the same two worlds together. What one finds all get, and every chest, door and switch counts for everybody.",
        "Everybody has an Ages and a Seasons of his own. What you find can be anybody's, and gets to him by itself even when he is not there.",
        "A race: everybody plays the same seed on his own, all at the same time. Whoever beats Ganon first wins. Race mode is always on.",
        "19 fights in four acts, from Aquamentus to Ganon, against the clock. You begin with 5 hearts and simple gear. After each win 2 hearts come back, and three podiums hold rewards. Every player has three of his own and chooses one."}};
      const char *const *about = about_[menu_english];
      m->note_title = short_modes[setup.mode];
      snprintf(m->note, sizeof m->note, "%s", about[setup.mode]);
    }
    if (what == SETUP_START && start.open && setup_players() > 1) {
      int waiting_for = 0;
      for (int p = 2; p <= setup_players(); p++) waiting_for += !m->player[p - 1].there || !m->player[p - 1].ready;
      if (!hosting()) snprintf(m->note, sizeof m->note, TR("Öffnet die Lobby und zeigt den Code für deine Freunde. Das Spiel beginnt erst, wenn du danach startest.", "Opens the lobby and shows the code for your friends. The game only begins when you start it after that."));
      else if (waiting_for) snprintf(m->note, sizeof m->note, TR("Noch sind nicht alle bereit. Du kannst trotzdem starten: Wer später kommt, steigt einfach ein.", "Not all are ready. You can start all the same: whoever comes later just joins in."));
      else snprintf(m->note, sizeof m->note, TR("Alle sind da und bereit. Los geht's!", "All are here and ready. Here we go!"));
    }
  }
  if (m->on_language) {
    m->hero = NULL;
    m->note_title = "Sprache / Language";
    snprintf(m->note, sizeof m->note, "%s", TR("Die Sprache aller Menüs. Links, Rechts oder Enter wechselt zwischen Deutsch und Englisch, ein Klick auf DE oder EN auch. Die Sprache im Spiel selbst stellst du beim Spielstand ein.",
                                                "The language of all menus. Left, Right or Enter changes between German and English, and so does a click on DE or EN. The language of the game itself is chosen with the save."));
  }
  page_was = multi_page;
  rows_was = m->rows;
  memcpy(action_was, action, sizeof *action * (size_t)m->rows);
}

// The next row up or down: one line on, in the same column where that has one. A row of choices uses left and right for
// itself, so from there it is first the one beside it.
static void multi_step(MultiplayerMenu *m, int by) {
  const MultiplayerRow *at = &m->row[m->sel];
  int next = m->sel + by;
  if (at->kind == ROW_CHOICE && next >= 0 && next < m->rows && m->row[next].line == at->line && m->row[next].enabled) { m->sel = next; return; }
  int lines = m->row[m->rows - 1].line + 1, col = at->col, line = at->line;
  for (int k = 0; k < lines; k++) {
    line = (line + by + lines) % lines;
    int best = -1;
    for (int i = 0; i < m->rows; i++)
      if (m->row[i].line == line && m->row[i].enabled && (best < 0 || m->row[i].col == col)) best = i;
    // coming up to a pair of choices: the right one first
    if (best >= 0 && by < 0 && m->row[best].kind == ROW_CHOICE && best + 1 < m->rows && m->row[best + 1].line == line && m->row[best + 1].enabled) best++;
    if (best >= 0) { m->sel = best; return; }
  }
}
// Left or right on row what: the next choice, or the row beside it.
static void multi_side(MultiplayerMenu *m, int what, int by) {
  const MultiplayerRow *r = &m->row[m->sel];
  if (r->kind == ROW_PRESETS) { preset_at = (preset_at + by + PRESETS) % PRESETS; return; }
  if (what == MULTI_HERO && multi_page != PAGE_SETUP) { hero_step(by); return; }          // there he has neighbours in his line
  if (r->kind == ROW_CHOICE || r->kind == ROW_TABS) { setup_pick(what, (r->at + by + r->choices) % r->choices); return; }
  if (what == SETUP_GOAL_N) { goal_set(goal_kind(setup.options), goal_number(setup.options) + by); return; }
  int next = m->sel + by;
  if (next >= 0 && next < m->rows && m->row[next].line == r->line && m->row[next].enabled) m->sel = next;
  else if (r->kind == ROW_TOGGLE && multi_page == PAGE_SETUP && (next < 0 || next >= m->rows || m->row[next].line != r->line) && r->col == 0 && by > 0) setup_pick(what, 0);
}

static void multi_mark(const int action[MULTI_ROWS], int what) { for (int i = 0; i < multi_ui.m.rows; i++) if (action[i] == what) multi_ui.m.sel = i; }

static int letters_in(const char *s) { int n = 0; for (; *s; s++) n += (*s & 0xc0) != 0x80; return n; }
static void name_type(char *to, size_t size, const char *text) {
  for (; *text && letters_in(to) < NET_NAME; text++) {
    size_t n = strlen(to);
    uint8_t one = 0;
    char c[3] = {text[0]};
    if ((uint8_t)*text == 0xc3 && text[1]) c[1] = *++text;
    progress_letters(c, &one, 1);                               // only what the games can write
    if (one && !(one == ' ' && !n) && n + strlen(c) < size) strcat(to, c);
  }
}

static void multi_type(const char *text) {
  MultiplayerMenu *m = &multi_ui.m;
  size_t n = strlen(m->text);
  if (multi_page == PAGE_NAME) { name_type(m->text, sizeof m->text, text); return; }
  for (; *text && n + 1 < sizeof m->text; text++) if (*text > ' ' && *text < 0x7f) m->text[n++] = (char)SDL_toupper(*text);
  m->text[n] = 0;
}

static void multi_key(int i) {           // a letter picked without a keyboard
  size_t n = strlen(multi_ui.m.text);
  if (i == KEYS - 1) { while (n && ((uint8_t)multi_ui.m.text[--n] & 0xc0) == 0x80) {} multi_ui.m.text[n] = 0; }
  else multi_type((char[2]){(char)(multi_page == PAGE_NAME && n ? SDL_tolower(gui_keys[i]) : gui_keys[i]), 0});         // a name begins with a capital
}

static void multi_paste(void) {
  char *clip = SDL_GetClipboardText();
  if (clip) { multi_ui.m.text[0] = 0; multi_type(clip); }
  SDL_free(clip);
}

static bool typing_from;                // a key was pressed on this page: what is typed is meant for it, not left over from the one that opened it
static void multi_go(SDL_Window *win, int page) {
  MultiplayerMenu *m = &multi_ui.m;
  multi_page = page;
  nav_page();
  typing_from = m->text[0] = 0;
  m->entering = page == PAGE_CODE || page == PAGE_SEED || page == PAGE_NAME || page == PAGE_ANSWER;
  m->key = m->entering ? 0 : -1;
  m->sel = 0;
  m->on_language = false;
  m->text[0] = 0;
  if (page == PAGE_CODE) snprintf(m->status, sizeof m->status, TR("Tippe den Lobby-Code des Hosts ein, wähle ihn mit dem Steuerkreuz oder füge ihn ein.", "Type the host's lobby code, pick it with the d-pad, or paste it."));
  if (page == PAGE_ANSWER) snprintf(m->status, sizeof m->status, TR("Tippe den Antwort-Code ein, den dein Mitspieler auf seinem Bildschirm sieht.", "Type the answer code the other player sees on his screen."));
  if (page == PAGE_SEED) snprintf(m->status, sizeof m->status, TR("Eine Zahl oder ein Wort als Seed.", "A number or a word as the seed."));
  if (page == PAGE_SEED) snprintf(m->text, sizeof m->text, "%s", setup.seed);
  if (page == PAGE_NAME) {
    snprintf(m->status, sizeof m->status, TR("Wie sollen dich deine Mitspieler sehen?", "What should the others call you?"));
    my_name(m->text);
  }
  if (m->entering) SDL_StartTextInput(win); else SDL_StopTextInput(win);
}

// Carries out the setup page: opens the lobby when there is more than one player, and asks for the
// run, which the game's loop or the launcher then starts.
static bool setup_ok(void) {
  if (setup.mode == RANDO_RUSH && both_cached(app_cache)) return true;
  if (setup.mode != RANDO_OFF && !both_cached(app_cache)) { show_status(TR("Der Randomizer braucht beide Spiele. Füge erst das andere ROM hinzu", "The randomizer needs both games. Add the other ROM first")); return false; }
  if (setup.mode != RANDO_OFF && !(setup.options & ~(RANDO_SWORD | RANDO_SWORDS | RANDO_TOOLS | RANDO_PRICES | RANDO_CROSS | RANDO_BAG | RANDO_RULES | RANDO_GOAL | RANDO_RACE))) { show_status(TR("Wähle aus, was gemischt werden soll", "Choose what is to be mixed")); return false; }
  return true;
}
static bool setup_start(void) {
  if (!setup_ok()) return false;
  setup_store();
  difficulty_set(setup.damage, setup.fast, setup.shared_bosses, setup.boss_bar, setup.rules);
  spoiler_store();
  RandoRun run = {.mode = setup.mode, .start = setup.start, .damage = setup.damage, .fast = setup.fast, .shared_bosses = setup.shared_bosses, .no_boss_bar = !setup.boss_bar, .rules = setup.rules};
  if (run.mode != RANDO_OFF) {
    run.players = setup_players();
    run.player = 1;
    run.options = rando_new_options(setup.options);
    snprintf(run.seed, sizeof run.seed, "%s", setup.seed);
    run.keep_intro = setup.keep_intro;
    if (run.mode == RANDO_RUSH) {       // always from the first boss on
      run.options = RANDO_RULES | RANDO_RACE | RANDO_SWORD | RANDO_CROSS;         // the last: what is chosen counts in both worlds
      run.start = 1;
      run.keep_intro = false;
      run.seed[0] = 0;
    }
    if (!run.seed[0]) seed_dice(run.seed);
  }
  if (setup_players() < 2) net_close();
  else if (hosting()) net_set_players(setup_players());
  else if (!multiplayer_host(0, setup_players())) show_status(net_info()->error);
  run_ask(&run);
  return true;
}

// The page starts from what is being played.
static void setup_from_run(void) {
  const RandoRun *run = rando_run();
  if (run->mode == RANDO_OFF || guest()) return;
  setup.mode = run->mode;
  if (run->mode != RANDO_SOLO) setup.players = run->players;
  if (run->mode != RANDO_RUSH) setup.options = run->options;
  setup.damage = gDifficulty.damage;
  setup.fast = gDifficulty.fast;
  setup.shared_bosses = gDifficulty.shared_bosses;
  setup.boss_bar = gDifficulty.boss_bar;
  setup.rules = gDifficulty.rules;
  setup.start = run->start;
  setup.keep_intro = run->keep_intro;
  snprintf(setup.seed, sizeof setup.seed, "%s", run->seed);
}

static void resume_fill(const char *cache, RandoRun *last);

// False when the window is closed.
static bool run_multiplayer(SDL_Window *win, SDL_Renderer *ren, SDL_Texture *tex, const uint8_t *game_rgb) {
  MultiplayerMenu *m = &multi_ui.m;
  int action[MULTI_ROWS];
  if (!game_rgb) game_rgb = page_black;
  setup_from_run();
  for (int g = 0; g < 2; g++) resume.rom[g] = cached(app_cache, rom_id(app_cache, !g));
  multi_go(win, multi_first);
  int first = multi_first;
  multi_first = PAGE_MULTI;
  bool done = false, quit = false;
  UiScope was = ui_enter(multi_layer, true);
  while (!done && !quit) {
    test_keys();
    multi_refresh(action);
    if (!playing) {                     // who waits in the hub is seen there by the others
      name_to_send(coop_local.name);
      coop_local.ready = hosting() || (im_ready && (resume.rom[0] || resume.rom[1]));
      send_local();
    }
    SDL_Event ev;
    while (!done && poll_event(&ev)) {
      if (ev.type == SDL_EVENT_QUIT) { quit = true; break; }
      if (ev.type == SDL_EVENT_KEY_DOWN && window_key(win, &ev.key)) continue;
      UiButton b;
      bool enter = false;               // the keyboard's: done typing, whatever letter is marked
      if (m->entering && ev.type == SDL_EVENT_TEXT_INPUT) { if (typing_from) multi_type(ev.text.text); continue; }
      if (ev.type == SDL_EVENT_KEY_DOWN && !ev.key.repeat) typing_from = true;
      if (m->entering && ev.type == SDL_EVENT_KEY_DOWN) {
        SDL_Scancode k = ev.key.scancode;
        if (k == SDL_SCANCODE_BACKSPACE) { multi_key(KEYS - 1); continue; }
        if (k == SDL_SCANCODE_V && (ev.key.mod & (SDL_KMOD_CTRL | SDL_KMOD_GUI))) { if (!ev.key.repeat) multi_paste(); continue; }
        bool done_typing = k == SDL_SCANCODE_RETURN || k == SDL_SCANCODE_KP_ENTER;
        // the other keys are letters here
        if (!done_typing && k != SDL_SCANCODE_ESCAPE && k != SDL_SCANCODE_UP && k != SDL_SCANCODE_DOWN && k != SDL_SCANCODE_LEFT && k != SDL_SCANCODE_RIGHT) continue;
        if (!menu_button(&ev, &b)) continue;
        enter = done_typing;
      } else {
        if (ev.type == SDL_EVENT_KEY_DOWN && ev.key.scancode == SDL_SCANCODE_F6 && !ev.key.repeat && !start.open) { done = true; break; }
        if (multi_page == PAGE_SETUP) {
          int by = ev.type == SDL_EVENT_KEY_DOWN && !ev.key.repeat ? (ev.key.scancode == SDL_SCANCODE_E) - (ev.key.scancode == SDL_SCANCODE_Q)
                 : ev.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN ? (ev.gbutton.button == SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER) - (ev.gbutton.button == SDL_GAMEPAD_BUTTON_LEFT_SHOULDER) : 0;
          if (by) {
            setup_tab = (setup_tab + by + SETUP_PARTS) % SETUP_PARTS;
            multi_mark(action, SETUP_TABS);
            multi_refresh(action);
            continue;
          }
        }
        if (!menu_button(&ev, &b)) continue;
      }
      if (m->entering && m->key >= 0 && enter) { m->key = -1; m->sel = 0; }
      if (m->entering && m->key >= 0 && b != UI_BACK) {
        int x = m->key % KEY_COLUMNS, y = m->key / KEY_COLUMNS, rows = KEYS / KEY_COLUMNS;
        if (b == UI_ACCEPT) multi_key(m->key);
        else if (b == UI_LEFT) m->key = y * KEY_COLUMNS + (x + KEY_COLUMNS - 1) % KEY_COLUMNS;
        else if (b == UI_RIGHT) m->key = y * KEY_COLUMNS + (x + 1) % KEY_COLUMNS;
        else if (b == UI_DOWN && y + 1 < rows) m->key += KEY_COLUMNS;
        else if (b == UI_UP && y) m->key -= KEY_COLUMNS;
        else { m->sel = b == UI_DOWN ? 0 : m->rows - 1; m->key = -1; }          // on to the rows below
        continue;
      }
      if (m->entering && ((b == UI_UP && m->row[m->sel].line == 0) || (b == UI_DOWN && m->row[m->sel].line == m->row[m->rows - 1].line))) { m->key = b == UI_UP ? KEYS - KEY_COLUMNS : 0; continue; }
      // on the start page the language switch is between the last row and the first
      if (multi_page == PAGE_START && m->rows) {
        int last = m->row[m->rows - 1].line, line = m->row[m->sel].line;
        if (m->on_language) {
          if (b == UI_UP || b == UI_DOWN || b == UI_BACK) { m->on_language = false; m->sel = b == UI_DOWN ? 0 : m->rows - 1; }
          else menu_language_set(!menu_english);
          multi_refresh(action);
          continue;
        }
        if ((b == UI_UP && !line) || (b == UI_DOWN && line == last)) { m->on_language = true; continue; }
      }
      int what = m->rows ? action[m->sel] : -1;
      if (b != UI_ACCEPT) gift.armed = runs.armed = -1;
      if (b == UI_UP || b == UI_DOWN) {
        multi_step(m, b == UI_DOWN ? 1 : -1);
      } else if (b == UI_BACK) {
        if (multi_page == PAGE_SEED) { multi_go(win, PAGE_SETUP); multi_refresh(action); multi_mark(action, SETUP_SEED); }
        else if (multi_page == PAGE_START) { m->sel = m->rows - 1; }          // on Beenden: leaving takes one more press
        else if (multi_page == PAGE_NAME) multi_go(win, name_from);
        else if (multi_page == PAGE_HERO) { multi_go(win, hero_from); multi_refresh(action); multi_mark(action, MULTI_HERO); }
        else if (multi_page == PAGE_FEATS && start.open) { multi_go(win, PAGE_START); multi_refresh(action); multi_mark(action, START_FEATS); }
        else if (multi_page == PAGE_RUNS) { RandoRun last; resume_fill(app_cache, &last); multi_go(win, PAGE_START); multi_refresh(action); multi_mark(action, START_RANDO); }
        else if (multi_page == PAGE_MODS) { multi_go(win, PAGE_START); multi_refresh(action); multi_mark(action, START_MODS); }
        else if (multi_page == PAGE_ANSWER) multi_go(win, start.open ? PAGE_START : PAGE_MULTI);
        else if (start.open) multi_go(win, PAGE_START);
        else if (multi_page == first || multi_page == PAGE_MULTI) done = true;
        else multi_go(win, PAGE_MULTI);
      } else if ((b == UI_LEFT || b == UI_RIGHT) && what >= 0 && m->row[m->sel].enabled) multi_side(m, what, b == UI_RIGHT ? 1 : -1);
      else if (b == UI_ACCEPT && what >= 0 && m->row[m->sel].enabled) {
        // nobody plays with others without a name
        if ((what == MULTI_JOIN || (what == SETUP_START && setup_players() > 1)) && !has_name()) {
          name_from = multi_page;
          name_then = what;
          multi_go(win, PAGE_NAME);
          multi_refresh(action);
          continue;
        }
        switch (what) {
        case MULTI_SETUP: case START_NEW: setup_tab = 0; multi_go(win, PAGE_SETUP); break;
        case MULTI_NAME: name_from = multi_page; name_then = MULTI_NAME; multi_go(win, PAGE_NAME); break;
        case NAME_OK: case NAME_LINK:
          snprintf(own.typed, sizeof own.typed, "%s", what == NAME_OK ? m->text : "");
          typed_store();
          names_tick();
          name_to_send(coop_local.name);
          send_local();
          if (!has_name() && name_then != MULTI_NAME) { snprintf(m->status, sizeof m->status, TR("Gib zuerst einen Namen ein, damit die anderen wissen, wer du bist.", "Enter a name first, so the others know who you are.")); break; }
          multi_go(win, name_from);
          multi_refresh(action);
          multi_mark(action, name_then);        // back where he was
          break;
        case START_RANDO:
          if (runs.n > 1) { runs.armed = -1; multi_go(win, PAGE_RUNS); break; }
          if (runs.n == 1 && !run_picked(RUN_PICK)) break;
          start.choice = what;
          done = true;
          break;
        case START_NORMAL: case START_FILES: case START_QUIT: start.choice = what; done = true; break;
        case MULTI_JOIN: multi_go(win, PAGE_CODE); break;
        case MULTI_HERO: hero_from = multi_page; multi_go(win, PAGE_HERO); multi_refresh(action); multi_mark(action, HERO_PICK + hero_chosen()); break;
        case START_MODS: multi_go(win, PAGE_MODS); break;
        case START_FEATS: multi_go(win, PAGE_FEATS); break;
        case RING_ALL: ring_go(what); break;
        case START_DAILY: {
          RandoRun q;
          daily_today(&q);
          net_close();
          run_ask(&q);
          start.choice = START_NEW;
          done = true;
          break;
        }
        case MODS_FOLDER: mods_open_folder(); break;
        case MODS_TRACKER: settings.essence_tracker = !settings.essence_tracker; settings_store(); break;
        case MULTI_COPY_LAN: if (SDL_SetClipboardText(m->lan_code)) show_status(TR("Code kopiert", "Code copied")); break;
        case MULTI_COPY_NET: if (SDL_SetClipboardText(m->net_code)) show_status(TR("Code kopiert", "Code copied")); break;
        case MULTI_STOP: net_close(); break;
        case MULTI_ANSWER: multi_go(win, PAGE_ANSWER); break;
        case MULTI_GIFT: gift.armed = -1; multi_go(win, PAGE_GIFT); break;
        case GIFT_RUPEES: gift_go(what); break;
        case ANSWER_OK: {
          NetAddress at;
          if (!lobby_parse(m->text, &at.ip, &at.port)) { snprintf(m->status, sizeof m->status, TR("Das ist kein Antwort-Code. Prüfe ihn und versuche es noch einmal.", "That is no answer code. Check it and try again.")); break; }
          net_punch(at, 0, 0);
          fprintf(stderr, "multiplayer: opening the way for an answer code\n");
          multi_go(win, start.open ? PAGE_START : PAGE_MULTI);
          show_status(TR("Der Weg für den Mitspieler ist offen", "The way is open for the player"));
          break;
        }
        case MULTI_PASTE: multi_paste(); break;
        case MULTI_CONNECT:
          if (multiplayer_join(m->text)) multi_go(win, start.open ? PAGE_START : PAGE_MULTI);
          else snprintf(m->status, sizeof m->status, TR("Das ist kein Lobby-Code. Prüfe ihn und versuche es noch einmal.", "That is no lobby code. Check it and try again."));
          break;
        case SETUP_SEED: multi_go(win, PAGE_SEED); break;
        case SEED_OK: rando_clean_seed(m->text, setup.seed); multi_go(win, PAGE_SETUP); multi_refresh(action); multi_mark(action, SETUP_SEED); break;
        case SEED_RANDOM: setup.seed[0] = 0; multi_go(win, PAGE_SETUP); multi_refresh(action); multi_mark(action, SETUP_SEED); break;
        case MULTI_READY: im_ready = !im_ready; break;
        case START_ROM: {
          char game[16];
          if (!pick_rom(game, app_cache)) break;
          RandoRun last;
          resume_fill(app_cache, &last);
          show_status(is_ages(game) ? TR("Oracle of Ages ist bereit", "Oracle of Ages is ready") : TR("Oracle of Seasons ist bereit", "Oracle of Seasons is ready"));
          break;
        }
        case SETUP_START:
          if (start.open && setup_players() > 1 && !hosting()) {          // first the lobby; the game when all are there
            if (!setup_ok()) break;
            setup_store();
            if (!multiplayer_host(0, setup_players())) show_status(net_info()->error);
            break;
          }
          if (!setup_start()) break;
          if (start.open) { start.choice = START_NEW; done = true; break; }
          if (setup_players() > 1 && !run_request.pending) multi_go(win, PAGE_MULTI); else done = true;
          break;
        case SETUP_AGAIN: {
          if (start.open) { start.choice = START_RANDO; done = true; break; }
          RandoRun last;
          last_run_load(app_cache, &last);
          if (last.mode == RANDO_OFF) break;
          if (net_info()->player == 1 && last.players < 2) net_close();
          run_ask(&last);
          done = true;
          break;
        }
        default: {
          if (what >= RUN_PICK) {
            if (run_picked(what)) { start.choice = START_RANDO; done = true; }
            else if (!runs.n) { RandoRun last; resume_fill(app_cache, &last); multi_go(win, PAGE_START); }
            break;
          }
          if (what >= RING_SLOT) { ring_go(what); break; }
          if (what >= FEAT_PICK) break;
          if (what >= GIFT_RING) { gift_go(what); break; }
          if (what >= HERO_PICK && what < MOD_PICK) {
            int h = what - HERO_PICK;
            char line[160];
            if (!hero_open(h)) { snprintf(line, sizeof line, TR("Noch gesperrt: %s", "Still locked: %s"), heroes[h].how[menu_english]); show_status(line); }
            else if (hero_there(h)) hero_choose(h);
            break;
          }
          if (what >= MOD_PICK && what < GIFT_RING) {
            char dir[1200];
            mods_dir(dir, sizeof dir);
            if (!mods_switch(dir, folder.mod[what - MOD_PICK].id, folder.mod[what - MOD_PICK].off)) show_status(TR("Das ließ sich nicht umschalten", "That could not be switched"));
            folder.looked = 0;
            break;
          }
          const MultiplayerRow *r = &m->row[m->sel];
          if (r->kind == ROW_CHOICE || r->kind == ROW_TABS) setup_pick(what, (r->at + 1) % r->choices);
          else setup_pick(what, r->kind == ROW_PRESETS ? preset_at : 0);
        }
        }
      }
      multi_refresh(action);
    }
    if (run_request.pending) done = true;        // an invitation counts too
    if (start.open && start.invited) { start.choice = MULTI_JOIN; done = true; }
    if (done || quit) break;
    multi_ui.tap = GUI_NONE;
    present(ren, tex, game_rgb);
    if (multi_ui.tap == GUI_BACK) push_button(UI_BACK);
    else if (multi_ui.tap >= GUI_CHOICE) {
      int i = (multi_ui.tap - GUI_CHOICE) / MULTI_CHOICES;
      if (i < m->rows) setup_pick(action[i], (multi_ui.tap - GUI_CHOICE) % MULTI_CHOICES);
    }
    else if (multi_ui.tap >= GUI_LANGUAGE) menu_language_set(multi_ui.tap == GUI_LANGUAGE + 1);
    else if (multi_ui.tap >= GUI_KEY) { m->key = multi_ui.tap - GUI_KEY; multi_key(m->key); }
    else if (multi_ui.tap >= 0) { m->key = -1; m->on_language = false; push_button(UI_ACCEPT); }
    oracles_frame_wait();
  }
  multi_go(win, PAGE_MULTI);
  ui_leave(was);
  return !quit;
}

static void last_run_store(const char *cache, bool active);
static struct { bool on; uint8_t eram[16]; } straight_on;               // the next run begins without the title and the file menu, with this language
// The boss rush is lost: how far it went, and another one or the hub. -1 when the window is closed.
static struct { int sel, tap, n; bool again; const char *why_not, *lines[SUMMARY_LINES]; } lost_ui;
static void lost_layer(const GuiFrame *f) { lost_ui.tap = gui_lost(&lost_ui.sel, lost_ui.again, lost_ui.why_not, lost_ui.lines, lost_ui.n, &gui_t, f); }
static int run_lost(GB *gb, SDL_Window *win, SDL_Renderer *ren, SDL_Texture *tex, const uint8_t *game_rgb) {
  enum { SETTLES_MS = 700 };            // what was pressed in the fight is no answer
  int next = GUI_NONE;
  bool quit = false;
  uint64_t since = SDL_GetTicks();
  memcpy(straight_on.eram, gb->eram, sizeof straight_on.eram);
  summary_now(gb, SUMMARY_LOST);
  summary.until = 0;
  toast_until = 0;
  lost_ui.again = rando_run()->player == 1;
  lost_ui.why_not = lost_ui.again ? NULL : TR("Einen neuen Lauf startet der Host. Du bist dann sofort dabei.", "The host begins a new run. You are in it at once.");
  lost_ui.sel = lost_ui.again ? LOST_AGAIN : LOST_HUB;
  UiScope was = ui_enter(lost_layer, true);
  while (next == GUI_NONE && !quit && !run_request.pending) {
    test_keys();
    SDL_Event ev;
    while (next == GUI_NONE && poll_event(&ev)) {
      if (ev.type == SDL_EVENT_QUIT) { quit = true; break; }
      if (ev.type == SDL_EVENT_KEY_DOWN && window_key(win, &ev.key)) continue;
      UiButton b;
      if (!menu_button(&ev, &b) || (ev.type == SDL_EVENT_KEY_DOWN && ev.key.repeat) || SDL_GetTicks() - since < SETTLES_MS) continue;
      if ((b == UI_UP || b == UI_DOWN) && lost_ui.again) lost_ui.sel = !lost_ui.sel;
      else if (b == UI_BACK) lost_ui.sel = LOST_HUB;
      else if (b == UI_ACCEPT) next = lost_ui.sel;
    }
    lost_ui.n = summary_lines(lost_ui.lines, false);
    lost_ui.tap = GUI_NONE;
    present(ren, tex, game_rgb);
    if (lost_ui.tap >= 0 && next == GUI_NONE) { lost_ui.sel = lost_ui.tap; push_button(UI_ACCEPT); }
    oracles_frame_wait();
  }
  ui_leave(was);
  if (quit) return -1;
  if (next == LOST_AGAIN) {
    RandoRun q = *rando_run();
    q.damage = gDifficulty.damage;
    q.fast = gDifficulty.fast;
    q.shared_bosses = gDifficulty.shared_bosses;
    q.no_boss_bar = !gDifficulty.boss_bar;
    q.rules = gDifficulty.rules;
    seed_dice(q.seed);
    run_ask(&q);
  }
  if (next == LOST_HUB && !run_request.pending) last_run_store(app_cache, false);
  straight_on.on = run_request.pending && run_request.run.mode == RANDO_RUSH;
  return next == LOST_HUB && !run_request.pending ? LOST_HUB : LOST_AGAIN;
}

static void start_latest(struct GameStart *gs, char *game, size_t size);
static bool run_start(SDL_Window *win, SDL_Renderer *ren, SDL_Texture *tex, const char *cache);

static struct { PauseMenu *menu; int tap; } pause_ui;
static void pause_layer(const GuiFrame *f) { pause_ui.tap = gui_pause(pause_ui.menu, &gui_t, f); }

// One loaded game: its ROM image, machine, files and how it starts. run_game keeps one for each game
// the player has added, and one of them is active: only that one runs.
typedef struct {
  bool loaded, visited;         // visited: it has been the active one
  bool in_file;                 // a save file was being played when it was left
  bool ages;
  char game[16], dir[1100], sav[1300];
  uint8_t *rom, *tab;
  size_t rom_size;
  GB *gb;
  GameStart start;
  BootDriver boot;
  bool newer_save;
  UiTheme theme;
  GBSample display;             // its last picture, while the other one is active
  bool kept, rename;            // before: how far its newest save is; rename: its file takes the player's name
  Progress before;
} GameSlot;

static void game_slot_free(GameSlot *s) {
  if (s->gb) { fibers_free(s->gb); free((void *)s->gb->code_bits); free(s->gb->samples); }
  free(s->gb); free(s->rom); free(s->tab);
  memset(s, 0, sizeof *s);
}

// How far the world is that the slot will start with: in the save state, else in the save file.
static void world_before(GameSlot *s) {
  int start = s->start.start_file;
  if (start == LAUNCH_RESUME || start == LAUNCH_SLOTS) {
    char path[1300];
    slot_path(path, sizeof path, s->dir, start == LAUNCH_RESUME ? SLOT_AUTO : s->start.start_slot, "");
    GB *was = calloc(1, sizeof *was);
    if (was && oracles_load_boot_state(was, path)) {
      s->before = progress_read(!s->ages, &was->wram[0][PROGRESS_FILE]);
      s->kept = s->before.name[0] != 0;
    }
    free(was);
    return;
  }
  for (int i = 0; i < UI_FILES && !s->kept; i++) {
    const uint8_t *file = start < 0 || start == i ? ui_file_data(s->gb->eram, s->gb->eram_size, s->ages, i) : NULL;
    if (file) { s->before = progress_read(!s->ages, file); s->kept = true; }
  }
}

// Gives the player's name to a world that has no file yet: a new file is made at its first start, in the
// language of the other one. True when it will be.
#define LANGUAGE_MARK "L_O_C_A_L_I_Z_E"        // before the save files; the European games keep the language behind it
static bool world_create(GameSlot *s, const uint8_t *eram) {             // eram: where the language is known from
  if (s->visited || s->start.start_file != LAUNCH_TITLE || !own.letters[0]) return false;
  for (int i = 0; i < UI_FILES; i++) if (ui_file_data(s->gb->eram, s->gb->eram_size, s->ages, i)) return false;
  size_t n = sizeof LANGUAGE_MARK - 1;
  if (!memcmp(eram, LANGUAGE_MARK, n)) memcpy(s->gb->eram, eram, n + 1);
  s->boot = (BootDriver){.phase = BOOT_TO_FILE_SELECT, .open_file = true, .create = true};
  return true;
}

// Reads a game from the cache and sets its machine up at power-on. Nothing the active game uses
// changes, so this can run beside it.
static bool game_slot_load(GameSlot *s, const GameStart *gs) {
  memset(s, 0, sizeof *s);
  snprintf(s->game, sizeof s->game, "%s", gs->game);
  snprintf(s->dir, sizeof s->dir, "%s%s%s", gs->cache, run_of(gs), gs->game);
  snprintf(s->sav, sizeof s->sav, "%s/sram.sav", s->dir);
  s->ages = is_ages(gs->game);
  migrate_state(s->dir);
  s->start = *gs;
  s->start.game = s->game;
  s->newer_save = resume_start(&s->start, s->dir);
  char path[1300];
  size_t tab_size;
  snprintf(path, sizeof path, "%s%s/rom.bin", gs->cache, s->game);
  s->rom = oracles_read_file(path, &s->rom_size);
  snprintf(path, sizeof path, "%s%s/cyctab.bin", gs->cache, s->game);
  s->tab = oracles_read_file(path, &tab_size);
  size_t image = s->rom_size;                   // with the bank our own texts are in
  if (!s->rom || !s->tab || tab_size != s->rom_size) {
    fprintf(stderr, "cache in %s is incomplete; run again with the ROM path\n", s->dir);
    game_slot_free(s);
    return false;
  }
  if (texts_extend(&s->rom, &image)) {
    char other[1300];
    size_t other_size = 0;
    snprintf(other, sizeof other, "%s%s/rom.bin", gs->cache, rom_id(gs->cache, !s->ages));
    uint8_t *rom = cached(gs->cache, rom_id(gs->cache, !s->ages)) ? oracles_read_file(other, &other_size) : NULL;
    if (rom && !music_extend(&s->rom, &image, rom, other_size)) fprintf(stderr, "music: the two games' sound does not fit together\n");
    free(rom);
  }
  s->gb = calloc(1, sizeof *s->gb);
  gb_init(s->gb);
  if (!gb_load_rom(s->gb, s->rom, image)) {
    fprintf(stderr, "cache in %s is not a ROM image\n", s->dir);
    game_slot_free(s);
    return false;
  }
  s->gb->cyctab = s->tab;
#ifndef NDEBUG
  s->gb->code_bits = assets_code_bits(s->rom, image);
#endif
  gb_reset(s->gb);
  load_sram(s->gb, s->sav);
  s->gb->input_at = live_input;
  ui_theme_load(&s->theme, s->rom, s->rom_size, s->ages);
  s->boot = (BootDriver){s->start.start_file >= 0 ? BOOT_TO_FILE_SELECT : BOOT_OFF, s->start.start_file, s->start.open_file, 0};
  for (int i = 0; i < FB_W * FB_H; i++) s->display.framebuffer[i] = 0x7fff;
  world_before(s);
  s->loaded = true;
  return true;
}

static bool only_title(const GameStart *gs);
// The other game, when the player has added it, starting where it was left last (else at its title).
static bool game_slot_load_other(GameSlot *s, const GameStart *gs) {
  char id[16];
  snprintf(id, sizeof id, "%s", rom_id(gs->cache, !is_ages(gs->game)));
  if (!cached(gs->cache, id)) return false;
  GameStart other = {gs->cache, id, LAUNCH_TITLE, false, 0, gs->fresh, 0, gs->run};
  if (!gs->fresh) latest_start(&other);
  if (only_title(&other)) other.start_file = LAUNCH_TITLE;
  return game_slot_load(s, &other);
}

// One frame's sound, on its way to the device. A display at 60 Hz runs the Game Boy hardly faster than its sound is
// played, so an empty queue would stay empty and every frame that comes a little late would be a hole in the music:
// a queue that ran dry (another world, a pause, a long load) starts over with a short silence, and one that is low
// is played slightly slower, which nobody hears, until it is full again.
enum { AUDIO_START_FRAMES = APU_SAMPLE_RATE * 7 / 100, AUDIO_FADE_FRAMES = APU_SAMPLE_RATE / 200 };
static void sound_out(SDL_AudioStream *audio, int16_t *samples, uint32_t n) {
  if (!n) return;
  int queued = SDL_GetAudioStreamQueued(audio);
  if (queued < APU_SAMPLE_RATE / 300 * 4) {              // the resampler may keep a few back
    static const int16_t silence[AUDIO_START_FRAMES * 2];
    SDL_PutAudioStreamData(audio, silence, sizeof silence);
    queued += (int)sizeof silence;
    for (uint32_t i = 0; i < n && i < AUDIO_FADE_FRAMES; i++) for (int side = 0; side < 2; side++) samples[i * 2 + side] = (int16_t)(samples[i * 2 + side] * (int)i / AUDIO_FADE_FRAMES);
  }
  float low = 1.0f - (float)queued / AUDIO_TARGET_BYTES;
  SDL_SetAudioStreamFrequencyRatio(audio, low > 0 ? 1.0f - 0.03f * low : 1.0f);
  SDL_PutAudioStreamData(audio, samples, (int)n * 4);
}

// Makes a game the one that runs, is drawn and is heard, between two frames. The widescreen thread
// runs a copy of the game that was active with the shared hook tables, so it stops first.
static void game_slot_activate(GameSlot *s, SDL_Window *win, SDL_AudioStream *audio) {
  wide_npcs_stop();
  coop_world_reset();
  hooks_activate(s->gb);
  heroes_read(s->gb);           // the chosen character is there from the first picture on
  heroes_frame(s->gb);
  gb_set_display(s->gb, &display_frame);        // blanks it
  display_frame = s->display;
  wide_npcs_reset();
  overlay_style(&s->theme);
  gui_theme(&gui_t, s->ages);
  ui_font_load(&mod_font, s->rom, s->rom_size);
  char title[64];
  snprintf(title, sizeof title, "Oracle of %s", s->ages ? "Ages" : "Seasons");
  SDL_SetWindowTitle(win, title);
  if (audio) SDL_ClearAudioStream(audio);
  live_joy = 0;
  memset(&taps, 0, sizeof taps);
  memset(slot_joy, 0, sizeof slot_joy);
  item_buttons_load(s->dir);
  // Re-scans for this specific game: the launcher's own, game-agnostic mods_init (see main())
  // already populated settings rows before the player picked anything, but only mods_init here
  // knows the real `seasons`, which is what a mod's on_frame/on_room_change handlers and its own
  // oracles.game()/oracles.rd() calls need to be correct for -- so every mod is reloaded now
  // under the right game, discarding whatever was loaded before. mods_init closes any
  // previously-loaded mods itself before rescanning, so this is safe however we got here.
  char mods_dir[1200];
  snprintf(mods_dir, sizeof mods_dir, "%smods", app_cache);
  mods_fair_play(race_locked());        // a race is run without those that change the game
  mods_init(mods_dir, !s->ages);
  if (settings.essence_tracker) {
    const char *error = mods_load_official_tracker();
    if (error) show_status(error);
  }
  if (settings.d1_randomizer && !s->ages && !race_locked()) {
    const char *error = mods_load_official_randomizer();
    if (error) show_status(error);
  }
  features.treasure_swap = mods_treasure_swap;
  ra_end();
  ra_start(s->gb, s->dir);
  paused_game.gb = s->gb;
  paused_game.seasons = !s->ages;
  paused_game.rom = s->rom;
  paused_game.rom_size = s->rom_size;
  hud_load_rupee_tile(s->rom, s->rom_size, !s->ages, paused_game.rupee_tile);
  playing = s->game;
}

// A game's first moment as the active one: the save state it starts from, if any.
static bool world_start(GameSlot *s) {
  if (s->start.start_file != LAUNCH_RESUME && s->start.start_file != LAUNCH_SLOTS) return true;
  int slot = s->start.start_file == LAUNCH_RESUME ? SLOT_AUTO : s->start.start_slot;
  if (!slot_load(s->gb, s->dir, slot)) {
    char path[1300];
    slot_path(path, sizeof path, s->dir, slot, "");
    fprintf(stderr, "could not load save state %s (missing, corrupt or incompatible)\n", path);
    return false;
  }
  if (slot == SLOT_AUTO) fprintf(stderr, "started from automatic state\n");
  else fprintf(stderr, "started from slot %d\n", slot + 1);
  return true;
}

static GameSlot worlds[2];             // the two games of run_game

// How far a world is: what it works with while it runs or waits, else its newest save.
static bool world_progress(bool seasons, Progress *out) {
  for (int i = 0; i < 2; i++) {
    GameSlot *s = &worlds[i];
    if (!s->loaded || s->ages == seasons) continue;
    if (s->visited && loadout_file_running(s->gb)) { *out = progress_read(seasons, &s->gb->wram[0][PROGRESS_FILE]); return true; }
    if (s->kept) *out = s->before;
    return s->kept;
  }
  return false;
}

static struct { Checklist c; int tap; } checklist_ui;
static void checklist_layer(const GuiFrame *f) { checklist_ui.tap = gui_checklist(&checklist_ui.c, f); }

// The things worth keeping an eye on, in both worlds: their picture and treasure number, and what else is said of them.
typedef enum { TRACK_HAVE, TRACK_SHIELD, TRACK_SWORD, TRACK_FEATHER, TRACK_BRACELET, TRACK_FLIPPERS, TRACK_HOOK, TRACK_SLINGSHOT, TRACK_BOOMERANG, TRACK_HARP, TRACK_ROD, TRACK_SATCHEL } Track;
static const struct { const char *name[2]; uint8_t treasure, picture; Track what; } tracked[2][TRACKED] = {
  {{{"Schwert", "Sword"}, 0x05, 0x10, TRACK_SWORD}, {{"Schild", "Shield"}, 0x01, 0x13, TRACK_SHIELD}, {{"Greifen-\nfeder", "Roc's Feather"}, 0x17, 0x16, TRACK_HAVE}, {{"Kraft-\narmband", "Power Bracelet"}, 0x16, 0x19, TRACK_BRACELET},
   {{"Zoras Flossen", "Flippers"}, 0x2e, 0x31, TRACK_FLIPPERS}, {{"Tauschhaken", "Switch Hook"}, 0x0a, 0x1f, TRACK_HOOK}, {{"Harfe der Zeit", "Harp of Ages"}, 0x11, 0x68, TRACK_HARP}, {{"Blasrohr", "Seed Shooter"}, 0x0f, 0x21, TRACK_HAVE},
   {{"Somaria-Stab", "Cane of Somaria"}, 0x04, 0x17, TRACK_HAVE}, {{"Saatbeutel", "Seed Satchel"}, 0x19, 0x20, TRACK_SATCHEL}, {{"Schaufel", "Shovel"}, 0x15, 0x1b, TRACK_HAVE}, {{"Bomben", "Bombs"}, 0x03, 0x05, TRACK_HAVE}},
  {{{"Schwert", "Sword"}, 0x05, 0x10, TRACK_SWORD}, {{"Schild", "Shield"}, 0x01, 0x13, TRACK_SHIELD}, {{"Greifen-\nfeder", "Roc's Feather"}, 0x17, 0x16, TRACK_FEATHER}, {{"Kraft-\narmband", "Power Bracelet"}, 0x16, 0x19, TRACK_HAVE},
   {{"Zoras Flossen", "Flippers"}, 0x2e, 0x31, TRACK_HAVE}, {{"Jahreszeiten-\nstab", "Rod of Seasons"}, 0x07, 0x1e, TRACK_ROD}, {{"Magnet-\nhandschuhe", "Magnetic Gloves"}, 0x08, 0x18, TRACK_HAVE}, {{"Schleuder", "Slingshot"}, 0x13, 0x21, TRACK_SLINGSHOT},
   {{"Bumerang", "Boomerang"}, 0x06, 0x1c, TRACK_BOOMERANG}, {{"Saatbeutel", "Seed Satchel"}, 0x19, 0x20, TRACK_SATCHEL}, {{"Schaufel", "Shovel"}, 0x15, 0x1b, TRACK_HAVE}, {{"Bomben", "Bombs"}, 0x03, 0x05, TRACK_HAVE}}};

// A thing's picture out of the ROM, in the colours the game has its sprites in and with a bright rim, so it stands out from any
// ground. Without the thing: its shape in browns, darker but plain to see. slot: ICON_ and up.
enum { ICON_TRACKED = 16, ICON_DUNGEON = ICON_TRACKED + 2 * TRACKED, ICON_WORLD = ICON_DUNGEON + 16, ICON_DOORS = 96, ICON_SIZE = 18 };
static SDL_Texture *track_icon(int slot, int g, int picture, bool lit) {
  const Picture *p = picture_of(g, picture);
  if (!p) return NULL;
  static const uint8_t grey[3][3] = {{158, 136, 98}, {112, 90, 58}, {70, 52, 32}};
  uint8_t kind[ICON_SIZE][ICON_SIZE] = {{0}}, rgba[ICON_SIZE * ICON_SIZE * 4] = {0};
  for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++) {
    const uint8_t *row = p->tiles + x / 8 * 32 + y * 2;
    int bit = 7 - x % 8;
    kind[y + 1][x + 1] = (uint8_t)((row[0] >> bit & 1) | (row[1] >> bit & 1) << 1);
  }
  for (int y = 0; y < ICON_SIZE; y++) for (int x = 0; x < ICON_SIZE; x++) {
    uint8_t *out = &rgba[(y * ICON_SIZE + x) * 4];
    int c = kind[y][x];
    if (c) { memcpy(out, lit ? sprite_colours[p->palette & 7][c - 1] : grey[c - 1], 3); out[3] = 255; continue; }
    bool rim = (y && kind[y - 1][x]) || (x && kind[y][x - 1]) || (y + 1 < ICON_SIZE && kind[y + 1][x]) || (x + 1 < ICON_SIZE && kind[y][x + 1]);
    if (rim) { memcpy(out, lit ? (const uint8_t[]){255, 246, 216} : (const uint8_t[]){20, 12, 6}, 3); out[3] = lit ? 230 : 150; }
  }
  return gui_picture(slot, rgba, ICON_SIZE, ICON_SIZE, (uint32_t)(1 + picture * 4 + g * 2 + lit + (is_ages(playing) ? 0x1000 : 0)));
}

static void track_fill(Checklist *c, int g, const Progress *p) {
  for (int i = 0; i < TRACKED; i++) {
    TrackedItem *t = &c->item[g][i];
    Track what = tracked[g][i].what;
    int picture = tracked[g][i].picture, level = 0, treasure = tracked[g][i].treasure, songs = 0;
    t->name = tracked[g][i].name[menu_english];
    t->have = progress_has(p, (uint8_t)treasure);
    if (what == TRACK_HARP) for (int k = 0; k < 3; k++) songs += progress_has(p, (uint8_t)(0x25 + k));
    if (what == TRACK_ROD) for (int k = 0; k < 4; k++) songs += p->seasons >> k & 1;
    switch (what) {
    case TRACK_SWORD: level = p->sword; if (level > 1) picture = level > 2 ? 0x12 : 0x11; break;
    case TRACK_SHIELD: level = p->shield; if (level > 1) picture = level > 2 ? 0x15 : 0x14; break;
    case TRACK_FEATHER: level = p->feather; if (level > 1) { picture = 0x17; t->name = TR("Greifen-\nmantel", "Roc's Cape"); } break;
    case TRACK_BRACELET: level = p->bracelet; if (level > 1) picture = 0x1a; break;
    case TRACK_HOOK: level = p->hook; break;
    case TRACK_SLINGSHOT: level = p->slingshot; if (level > 1) picture = 0x22; break;
    case TRACK_BOOMERANG: level = p->boomerang; if (level > 1) picture = 0x1d; break;
    case TRACK_FLIPPERS: if (progress_has(p, 0x4a)) { t->have = true; t->name = TR("Nixenanzug", "Mermaid Suit"); picture = 0x32; level = 2; } else level = 1; break;
    default: break;
    }
    if (what == TRACK_ROD && songs) t->have = true;
    t->waits = !t->have && (rando_got(g, (uint8_t)treasure, -1) || (what == TRACK_HARP && rando_got(g, 0x25, -1)));
    if (t->waits) snprintf(t->badge, sizeof t->badge, "%s", TR("wartet", "waits"));
    else if (!t->have) t->badge[0] = 0;
    else if (what == TRACK_HARP) snprintf(t->badge, sizeof t->badge, "%d/3", songs);
    else if (what == TRACK_ROD) snprintf(t->badge, sizeof t->badge, "%d/4", songs);
    else if (level) snprintf(t->badge, sizeof t->badge, "Lv.%d", level);
    else snprintf(t->badge, sizeof t->badge, "OK");
    t->icon = track_icon(ICON_TRACKED + g * TRACKED + i, g, picture, t->have || t->waits);
  }
}

// The trading sequences: who has what, by the picture the thing has in its own game.
static void trades_fill(Checklist *c, int g) {
  int have = rando_trades(g);
  for (int i = 0; i < TRACKED; i++) {
    TrackedItem *t = &c->item[g][i];
    *t = (TrackedItem){.name = rando_trade_names[g][i][!menu_english], .have = have >> i & 1};
    snprintf(t->badge, sizeof t->badge, "%s", t->have ? "OK" : "");
    t->icon = track_icon(ICON_TRACKED + g * TRACKED + i, g, TRADE_PICTURES + i, t->have);
  }
}
// What is behind the sixteen entrances, as far as somebody went through them.
static void doors_fill(Checklist *c, const Progress p[2]) {
  static const uint8_t pictures[3] = {0x42, 0x43, 0x60};
  for (int g = 0; g < 2; g++) for (int e = 1; e <= 8; e++) {
    ChecklistDoor *r = &c->door[g][e - 1];
    int to = rando_door(g, e), w = to >> 4, d = to & 15;
    *r = (ChecklistDoor){.where = rando_door_names[g][e][!menu_english], .world = w};
    if (!d) continue;
    c->known++;
    snprintf(r->inside, sizeof r->inside, "%s (%s D%d)", rando_dungeon_names[w][d][!menu_english], w ? "Seasons" : "Ages", d);
    int past = !w && d == 6 ? 0x0c : 0;           // the past of the sixth of Ages has keys of its own
    r->keys = p[w].keys[d] + (past ? p[w].keys[past] : 0);
    r->total = rando_small_keys(w, d) + (past ? rando_small_keys(w, past) : 0);
    r->boss_key = (p[w].boss_keys >> d & 1) || (past && p[w].boss_keys >> past & 1);
    r->essence = p[w].essences >> (d - 1) & 1;
    const bool have[3] = {r->keys > 0, r->boss_key, r->essence};
    for (int k = 0; k < 3; k++) r->icon[k] = track_icon(ICON_DOORS + w * 16 + (k == 2 ? 7 + d : k * 2 + have[k]), w, pictures[k] + (k == 2 ? d - 1 : 0), have[k]);
  }
}
static void goal_fill(Checklist *c) {
  bool together;
  int need = rando_goal(&together), have[2] = {rando_essences(false), rando_essences(true)};
  if (!rando_on()) return;
  if (together) snprintf(c->goal, sizeof c->goal, TR("Finale: %d von %d Essenzen (beide Welten zusammen)", "Finale: %d of %d essences (both worlds together)"), have[0] + have[1], need);
  else snprintf(c->goal, sizeof c->goal, TR("Finale: Ages %d / %d Essenzen    Seasons %d / %d Essenzen", "Finale: Ages %d / %d essences    Seasons %d / %d essences"), have[0], need, have[1], need);
  c->goal_met = together ? have[0] + have[1] >= need : have[0] >= need && have[1] >= need;
}

static int hint_at;                     // the one the list is scrolled to
static bool hint_sure;                  // the button that buys one was pressed once
static struct { char text[160]; uint64_t until; } hint_said;            // what came of it
static void hint_offer(Checklist *c) {
  static char note[160];
  int rupees = 0;
  uint64_t rings;
  if (!rando_on() || rush_on()) return;
  bool open = paused_game.gb && coop_purse(paused_game.gb, &rupees, &rings);
  c->offer = hint_sure ? TR("Noch einmal: 50 Rubine ausgeben", "Once more: spend 50 rupees") : TR("Fortschritts-Hinweis kaufen (50 Rubine)", "Buy a progress hint (50 rupees)");
  c->sells = rando_sells_hints() && open && rupees >= HINT_PRICE;
  if (!c->sells) hint_sure = false;
  c->sure = hint_sure;
  if (SDL_GetTicks() < hint_said.until) snprintf(note, sizeof note, "%s", hint_said.text);
  else if (!rando_sells_hints()) snprintf(note, sizeof note, "%s", TR("Im Rennmodus und im Daily Seed gibt es keine gekauften Hinweise.", "In race mode and with a daily seed no hints are sold."));
  else if (!open) snprintf(note, sizeof note, "%s", TR("Gerade nicht möglich.", "Not possible right now."));
  else if (rupees < HINT_PRICE) snprintf(note, sizeof note, TR("Dafür fehlen dir noch %d Rubine.", "You need %d more rupees."), HINT_PRICE - rupees);
  else snprintf(note, sizeof note, TR("Enter/A. Nennt ein wichtiges Item, das du jetzt schon holen kannst. Du hast %d Rubine.", "Enter/A. Names something important you can get right now. You have %d rupees."), rupees);
  c->offer_note = note;
}
static void hint_buy(void) {
  if (!rando_sells_hints() || !paused_game.gb) return;
  int place = rando_next_hint();
  if (place < 0) snprintf(hint_said.text, sizeof hint_said.text, "%s", rando_hints() ? TR("Alles Wichtige, das du jetzt holen kannst, steht schon in der Liste. Es wurde nichts abgezogen.", "All the important things you can get now are in the list already. Nothing was taken.") : TR("Gerade ist nichts erreichbar, das dich weiterbringt. Es wurde nichts abgezogen.", "Nothing that brings you on is within reach. Nothing was taken."));
  else if (!hint_sure) { hint_sure = true; return; }
  else if (!coop_pay(paused_game.gb, HINT_PRICE)) snprintf(hint_said.text, sizeof hint_said.text, "%s", TR("Das ging gerade nicht. Es wurde nichts abgezogen.", "That did not work just now. Nothing was taken."));
  else {
    rando_buy_hint(place);
    hint_at = 0;
    snprintf(hint_said.text, sizeof hint_said.text, "%s", TR("Gekauft. Der neue Hinweis steht oben in der Liste.", "Bought. The new hint is at the top of the list."));
  }
  hint_said.until = SDL_GetTicks() + 6000;
  hint_sure = false;
}
static void checklist_fill(int page) {
  Checklist *c = &checklist_ui.c;
  static Progress p[2];
  bool there[2];
  *c = (Checklist){.page = page, .run = rando_on()};
  for (int g = 0; g < 2; g++) {
    p[g] = (Progress){0};
    there[g] = world_progress(g, &p[g]);
    if (!there[g]) p[g] = (Progress){0};
    if (rando_on()) rando_checks(g, &c->found[g], &c->all[g]);
    else rando_rooms(g, p[g].rooms, &c->found[g], &c->all[g]);
    if (page == CHECK_ITEMS) track_fill(c, g, &p[g]);
    if (page == CHECK_TRADES) trades_fill(c, g);
  }
  goal_fill(c);
  c->trades = rando_on() && rando_run()->options & RANDO_TRADES;
  c->doors = rando_on() && !rush_on();
  c->hints = rando_hints() < CHECKLIST_HINTS ? rando_hints() : CHECKLIST_HINTS;
  if (hint_at >= c->hints) hint_at = c->hints ? c->hints - 1 : 0;
  c->scroll = hint_at;
  if (page == CHECK_ITEMS) {
    if (rando_on()) snprintf(c->note, sizeof c->note, "%s", TR("Wartet: schon gefunden. Link bekommt es, sobald er in diese Welt kommt.", "Waits: found already. Link gets it as soon as he comes to that world."));
    else snprintf(c->note, sizeof c->note, "%s", TR("Fundorte: Truhen, Schlüssel, Boss-Belohnungen und alles, was es nur einmal gibt.", "Checks: chests, keys, what bosses leave, and everything there is only once."));
    return;
  }
  if (page == CHECK_TRADES) {
    snprintf(c->note, sizeof c->note, "%s", TR("Du behältst jedes Tauschding. Wer es haben will, erkennt es, auch wenn das Item-Menü gerade ein anderes zeigt.", "You keep every one of these. Whoever wants it spots it, even while the item menu shows another."));
    return;
  }
  if (page == CHECK_DOORS) {
    doors_fill(c, p);
    if (!(rando_on() && rando_run()->options & RANDO_ENTRANCES)) snprintf(c->note, sizeof c->note, "%s", TR("In diesem Durchgang sind die Eingänge nicht gemischt: Hinter jedem liegt sein eigener Dungeon.", "In this run the entrances are not mixed: behind each lies its own dungeon."));
    else snprintf(c->note, sizeof c->note, TR("%d von 16 bekannt. Ein Eingang wird aufgedeckt, sobald jemand hineingeht. Rechts: Schlüssel, Großer Schlüssel, Essenz.", "%d of 16 known. An entrance is told here once somebody has gone in. On the right: keys, boss key, essence."), c->known);
    return;
  }
  if (page == CHECK_HINTS) {
    for (int i = 0; i < c->hints; i++) {
      RandoHint h = rando_hint(i);
      snprintf(c->hint[i].text, sizeof c->hint[i].text, "%s", h.text[!menu_english]);
      snprintf(c->hint[i].by, sizeof c->hint[i].by, h.bought ? TR("Gekauft von %s für 50 Rubine", "Bought by %s for 50 rupees") : TR("Eule, gelesen von %s", "Owl, read by %s"), coop_name(h.finder, !menu_english));
      c->hint[i].done = h.done;
      c->hint[i].open = h.open;
    }
    hint_offer(c);
    if (c->hints) snprintf(c->note, sizeof c->note, "%s", TR("Eulen nennen beim ersten Lesen etwas, das jetzt erreichbar ist, beim zweiten ihren eigenen Spruch. Ist es gefunden, wissen sie das Nächste.", "At the first reading an owl names something in reach, at the second it says its own words. Once that is found, it knows the next thing."));
    return;
  }
  int world = page == CHECK_SEASONS;
  c->there = there[world];
  static const char *const names[] = {"D1", "D2", "D3", "D4", "D5", "D6", "D7", "D8"};
  static const uint8_t pictures[DUNGEON_THINGS] = {0x42, 0x43, 0x40, 0x41, 0x60};
  for (int d = 1; d <= 8 && c->there; d++) for (int past = 0; past <= (world == 0 && d == 6); past++) {
    int i = past ? 0x0c : d;            // the past of the sixth of Ages has a number, keys and a map of its own
    ChecklistRow *r = &c->row[c->rows++];
    *r = (ChecklistRow){world || d != 6 ? names[d - 1] : past ? TR("D6 Vergangenheit", "D6 past") : TR("D6 Gegenwart", "D6 present"), p[world].keys[i], rando_small_keys(world == 1, i),
                        {p[world].keys[i] > 0, p[world].boss_keys >> i & 1, p[world].maps >> i & 1, p[world].compasses >> i & 1, p[world].essences >> (d - 1) & 1}, {0}};
    for (int k = 0; k < DUNGEON_THINGS; k++)
      r->icon[k] = track_icon(ICON_DUNGEON + (k == DUNGEON_ESSENCE ? 7 + d : k * 2 + r->have[k]), world, pictures[k] + (k == DUNGEON_ESSENCE ? d - 1 : 0), r->have[k]);
  }
  snprintf(c->note, sizeof c->note, "%s", TR("Schlüssel: gerade in der Tasche / so viele gibt es im Dungeon.", "Keys: in the bag now / that many are in the dungeon."));
}

// False when the window is closed.
static bool run_checklist(SDL_Window *win, SDL_Renderer *ren, SDL_Texture *tex, const uint8_t *game_rgb) {
  int page = CHECK_ITEMS;
  bool done = false, quit = false;
  hint_at = 0;
  hint_sure = false;
  hint_said.until = 0;
  toast_until = 0;                      // it would hide what is to be read here
  UiScope was = ui_enter(checklist_layer, true);
  while (!done && !quit) {
    test_keys();
    SDL_Event ev;
    while (!done && poll_event(&ev)) {
      if (ev.type == SDL_EVENT_QUIT) { quit = true; break; }
      if (ev.type == SDL_EVENT_KEY_DOWN && window_key(win, &ev.key)) continue;
      UiButton b;
      if (!menu_button(&ev, &b)) continue;
      if (page == CHECK_HINTS && (b == UI_UP || b == UI_DOWN)) { hint_at += b == UI_UP ? hint_at ? -1 : 0 : 1; hint_sure = false; continue; }
      if (ev.type == SDL_EVENT_KEY_DOWN && ev.key.repeat) continue;
      if (b == UI_ACCEPT && page == CHECK_HINTS && checklist_ui.c.offer) { if (checklist_ui.c.sells) hint_buy(); continue; }
      hint_sure = false;
      if (b == UI_BACK || b == UI_ACCEPT) done = true;
      else if (b == UI_LEFT || b == UI_RIGHT) do page = (page + (b == UI_RIGHT ? 1 : CHECK_PAGES - 1)) % CHECK_PAGES; while ((page == CHECK_TRADES && !checklist_ui.c.trades) || (page == CHECK_DOORS && !checklist_ui.c.doors));
    }
    checklist_fill(page);
    checklist_ui.tap = GUI_NONE;
    present(ren, tex, game_rgb);
    if (checklist_ui.tap == GUI_BACK) push_button(UI_BACK);
    else if (checklist_ui.tap == CHECK_BUY) hint_buy();
    else if (checklist_ui.tap >= 0) { page = checklist_ui.tap; hint_sure = false; }
    if (run_request.pending) done = true;
    oracles_frame_wait();
  }
  ui_leave(was);
  return !quit;
}

// --- the world inventory: the other world's things in this one's hands (game/cross_items.h) ---------

static bool cross_on(void) { return rando_on() && rando_run()->options & RANDO_CROSS; }

static const struct { const char *name[2], *about[2]; uint8_t item; } world_things[2][WORLD_ITEMS] = {
  {{{"Tauschhaken", "Switch Hook"}, {"Zieht Link und das, was er trifft, an den Platz des anderen: Büsche, Töpfe, Steine und kleine Gegner.", "Swaps Link with what it hits: bushes, pots, stones and small enemies."}, X_HOOK},
   {{"Somaria-Stab", "Cane of Somaria"}, {"Zaubert einen Block vor Link. Er hält Schalter unten, lässt sich schieben und mit dem Kraftarmband tragen und werfen.", "Conjures a block in front of Link. It holds down buttons, can be pushed, and carried and thrown with the bracelet."}, X_CANE},
   {{"Blasrohr", "Seed Shooter"}, {"Halten und zielen, loslassen zum Schießen. Nochmal drücken: andere Kerne.", "Hold and aim, let go to shoot. Press again for other seeds."}, X_SHOOTER},
   {{"Kraftarmband", "Power Bracelet"}, {"Hebt Büsche, Töpfe und Steine, auch wenn das Armband dieser Welt noch fehlt.", "Lifts bushes, pots and stones, also while this world's own is missing."}, X_BRACELET},
   {{"Greifenfeder", "Roc's Feather"}, {"Springt, auch wenn die Feder dieser Welt noch fehlt.", "Jumps, also while this world's own is missing."}, X_FEATHER},
   {{"Schaufel", "Shovel"}, {"Gräbt, auch wenn die Schaufel dieser Welt noch fehlt.", "Digs, also while this world's own is missing."}, X_SHOVEL},
   {{"Harfe der Zeit", "Harp of Ages"}, {"Bringt Link nach Labrynna, wenn er sie spielt.", "Takes Link to Labrynna when he plays it."}, X_HARP}},
  {{{"Magnethandschuhe", "Magnetic Gloves"}, {"Ziehen heran oder stoßen ab, im Wechsel: liegende Dinge wie Herzen und Rubine und kleine Gegner.", "Pull or push, in turns: things that lie about, like hearts and rupees, and small enemies."}, X_MAGNET},
   {{"Schleuder", "Slingshot"}, {"Schießt den gewählten Kern geradeaus, als Superschleuder drei auf einmal.", "Shoots the chosen seed straight ahead, as Hyper Slingshot three at once."}, X_SLINGSHOT},
   {{"Greifenfeder", "Roc's Feather"}, {"Springt. Als Greifenmantel: Knopf in der Luft gedrückt halten, und Link gleitet weiter.", "Jumps. As Roc's Cape: hold the button in the air and Link glides on."}, X_FEATHER},
   {{"Bumerang", "Boomerang"}, {"Betäubt Gegner und holt Dinge heran.", "Stuns enemies and fetches things."}, X_BOOMERANG},
   {{"Kraftarmband", "Power Bracelet"}, {"Hebt Büsche, Töpfe und Steine, auch wenn das Armband dieser Welt noch fehlt.", "Lifts bushes, pots and stones, also while this world's own is missing."}, X_BRACELET},
   {{"Schaufel", "Shovel"}, {"Gräbt, auch wenn die Schaufel dieser Welt noch fehlt.", "Digs, also while this world's own is missing."}, X_SHOVEL},
   {{"Jahreszeitenstab", "Rod of Seasons"}, {"Bringt Link nach Holodrum, wenn er ihn schwingt.", "Takes Link to Holodrum when he swings it."}, X_ROD}}};

// There is a better version of it.
static bool two_of(int id, bool seasons) { return id == X_HOOK || id == X_SLINGSHOT || (id == X_FEATHER && seasons) || id == X_BOOMERANG || (id == X_BRACELET && !seasons); }
static void world_fill(bool seasons) {  // seasons: the world the things are from
  WorldPage *w = &world_ui.page;
  uint8_t was = w->sel < w->n ? w->item[w->sel].item : 0;
  Progress p;
  if (!world_progress(seasons, &p)) p = (Progress){0};
  *w = (WorldPage){0};
  const CrossHand *hand = gCross[!seasons];
  for (int i = 0; i < WORLD_ITEMS && world_things[seasons][i].item; i++) {
    int id = world_things[seasons][i].item, got = rando_got(seasons, (uint8_t)id, -1), level = 1;
    bool have = progress_has(&p, (uint8_t)id) || got;
    if (rush_on()) { have = rush_has(seasons, (uint8_t)id); got = 2; }           // only what lay on a podium
    if (id == X_HARP) { for (int k = 0; k < 3; k++) have |= progress_has(&p, (uint8_t)(0x25 + k)) || rando_got(seasons, (uint8_t)(0x25 + k), -1); }
    if (id == X_ROD) have |= p.seasons != 0;
    // with the bag for both, this world has it, too: only a better version it does not know is of any use
    if (rando_bag((uint8_t)id) && !(id == X_BRACELET ? !seasons : seasons && (id == X_FEATHER || id == X_BOOMERANG))) continue;
    // what this world has itself is to be found here: no bracelet, no shovel, and the feather and the boomerang only as what this game lacks
    bool own = !rush_on() && rando_run()->options & RANDO_OWN, common = id == X_BRACELET || id == X_SHOVEL || id == X_FEATHER || id == X_BOOMERANG;
    if (own && (id == X_BRACELET || id == X_SHOVEL || (common && !seasons))) continue;
    if (!have) continue;
    WorldItem *q = &w->item[w->n];
    if (id == X_HOOK) level = p.hook;
    if (id == X_BRACELET && !seasons) level = p.bracelet;
    if (id == X_SLINGSHOT) level = p.slingshot;
    if (id == X_FEATHER && seasons) level = p.feather;
    if (id == X_BOOMERANG) level = p.boomerang;
    if (got > level) level = got;       // found, but Link has not been there for it yet
    level = level > 2 ? 2 : level < 1 ? 1 : level;
    if ((own ? common : rando_bag((uint8_t)id)) && level < 2) continue;
    q->item = (uint8_t)id;
    q->levels = two_of(id, seasons);
    q->level = (uint8_t)(q->levels ? level : 1);
    q->name = world_things[seasons][i].name[menu_english];
    if (id == X_BOOMERANG && level > 1) q->name = TR("Magischer Bumerang", "Magic Boomerang");
    if (id == X_FEATHER && q->levels && level > 1) q->name = TR("Greifenmantel", "Roc's Cape");
    q->about = world_things[seasons][i].about[menu_english];
    q->picture = picture_in_hand(seasons, id, q->level);
    q->in_b = hand[HAND_B].item == id;
    q->in_a = hand[HAND_A].item == id;
    if (id == was) w->sel = w->n;
    w->n++;
  }
}

static void cross_store(void) {
  FILE *f = cross_path[0] ? fopen(cross_path, "w") : NULL;
  if (!f) return;
  for (int g = 0; g < 2; g++) for (int h = 0; h < HANDS; h++) fprintf(f, "%d %d\n", gCross[g][h].item, gCross[g][h].level);
  fclose(f);
}
static void cross_load(void) {
  cross_clear();
  FILE *f = cross_path[0] ? fopen(cross_path, "r") : NULL;
  int item, level;
  if (!f) return;
  for (int g = 0; g < 2; g++) for (int h = 0; h < HANDS; h++) if (fscanf(f, "%d %d", &item, &level) == 2 && item > 0 && item < 0x20) gCross[g][h] = (CrossHand){(uint8_t)item, (uint8_t)level};
  fclose(f);
}

// The game's own item menu is open and still.
static bool bag_page(GB *gb) { return W8(wOpenedMenuType) == 1 && !W8(wPaletteThread_mode) && !W8(wInventorySubmenu) && W8(wMenuActiveState) == 1 && loadout_file_running(gb); }

// The keys while that page shows the other world's things. True: this one was for it, and the game does not get it.
enum { SND_MENU_MOVE = 0x84 };
static Action world_action(const SDL_Event *ev) {
  if (ev->type == SDL_EVENT_KEY_DOWN) return bindings_key_action(&settings.bindings, (int)ev->key.scancode);
  if (ev->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) return bindings_pad_action(&settings.bindings, ev->gbutton.button);
  if (ev->type == SDL_EVENT_GAMEPAD_AXIS_MOTION && stick_pressed) return stick_pressed & JOY_UP ? ACT_UP : stick_pressed & JOY_DOWN ? ACT_DOWN : stick_pressed & JOY_LEFT ? ACT_LEFT : ACT_RIGHT;
  return ACTIONS;
}
static void world_move(GB *gb, int to) {
  if (to != world_ui.page.sel) { coop_sound(gb, SND_MENU_MOVE); world_ui.tick = 0; }
  world_ui.page.sel = to;
}
// In widescreen the cursor walks on from the last column of the bag to the things beside it, to the one that is nearest.
enum { BAG_COLUMNS = 4 };
static bool world_enter(GB *gb, const SDL_Event *ev) {
  WorldPage *w = &world_ui.page;
  uint8_t at = W8(wInventorySubmenu0CursorPos) & 15;
  if (!world_ui.panel || world_ui.open || !w->n || world_action(ev) != ACT_RIGHT || at % BAG_COLUMNS != BAG_COLUMNS - 1) return false;
  if (ev->type == SDL_EVENT_KEY_DOWN && ev->key.repeat) return true;
  world_ui.open = true;
  world_ui.tick = 0;
  w->sel = w->n <= BAG_COLUMNS ? SDL_min(at / BAG_COLUMNS, w->n - 1) : (at / BAG_COLUMNS * (w->n - 1) + 1) / (BAG_COLUMNS - 1);
  coop_sound(gb, SND_MENU_MOVE);
  return true;
}
static bool world_key(GB *gb, const SDL_Event *ev, bool ages) {
  WorldPage *w = &world_ui.page;
  if (ev->type != SDL_EVENT_KEY_DOWN && ev->type != SDL_EVENT_GAMEPAD_BUTTON_DOWN && (ev->type != SDL_EVENT_GAMEPAD_AXIS_MOTION || !stick_pressed)) return false;
  if (ev->type == SDL_EVENT_KEY_DOWN && ev->key.repeat) return true;
  Action a = world_action(ev);
  if (a == ACT_START || a == ACT_SELECT) { world_ui.open = false; return a == ACT_SELECT; }
  if (a == ACT_PAUSE || (ev->type == SDL_EVENT_KEY_DOWN && ev->key.scancode == SDL_SCANCODE_ESCAPE)) { world_ui.open = false; return true; }
  if ((a == ACT_A || a == ACT_B) && w->n) {
    int hand = a == ACT_A ? HAND_A : HAND_B;
    const WorldItem *q = &w->item[w->sel];
    bool held = hand == HAND_A ? q->in_a : q->in_b, shoots = q->item == X_SHOOTER || q->item == X_SLINGSHOT, next = held && shoots && cross_next_seeds(gb);         // once through them all it is put away
    if (shoots && (next || !held) && cross_seeds(gb) >= 0) {
      static const char *const seeds[5][2] = {{"Glutkerne", "Ember Seeds"}, {"Duftkerne", "Scent Seeds"}, {"Pegasuskerne", "Pegasus Seeds"}, {"Sturmkerne", "Gale Seeds"}, {"Arkanumkerne", "Mystery Seeds"}};
      show_status(seeds[cross_seeds(gb)][menu_english]);
    } else if (shoots && held) show_status(TR("Abgelegt", "Put away"));
    if (next) {
      coop_sound(gb, SND_MENU_MOVE);
      return true;
    }
    if (!cross_equip(gb, hand, held ? 0 : q->item, q->level)) show_status(TR("Die Tasche ist voll", "The bag is full"));
    else cross_store();
    world_fill(ages);
    return true;
  }
  if (world_ui.panel) {
    if (a == ACT_LEFT || a == ACT_RIGHT) {      // back to the bag, to the right around it
      if (a == ACT_RIGHT) W8(wInventorySubmenu0CursorPos) &= 0x0c;
      world_ui.open = false;
      coop_sound(gb, SND_MENU_MOVE);
    } else if ((a == ACT_UP || a == ACT_DOWN) && w->n) world_move(gb, (w->sel + (a == ACT_DOWN ? 1 : w->n - 1)) % w->n);
    return true;
  }
  int to = w->sel;
  if (a == ACT_LEFT || a == ACT_RIGHT) { if (w->n) to = (w->sel + (a == ACT_RIGHT ? 1 : w->n - 1)) % w->n; }
  else if (a == ACT_UP) { if (w->sel >= WORLD_COLUMNS) to -= WORLD_COLUMNS; }
  else if (a == ACT_DOWN) { if (w->sel + WORLD_COLUMNS < w->n) to += WORLD_COLUMNS; }
  world_move(gb, to);
  return true;
}

// Link walks about, and someone is there to be called.
static bool pings_now(GB *gb) { return coop_anyone() && coop_local.in_game && !W8(wOpenedMenuType) && !W8(wTextIsActive); }

static GameEnd run_game(SDL_Window *win, SDL_Renderer *ren, SDL_Texture *tex, const GameStart *gs) {
  both_worlds = false;
  cheats_reset();
  gb_stop_reason[0] = 0;
  if (!game_slot_load(&worlds[0], gs)) return GAME_FAILED;
  both_worlds = game_slot_load_other(&worlds[1], gs);
  gb_stop_reason[0] = 0;
  // the pictures of the things of both games, for either
  for (int i = 1; i >= 0; i--) if (worlds[i].loaded) { hooks_activate(worlds[i].gb); pictures_read(worlds[i].gb); heroes_read(worlds[i].gb); cross_pictures(worlds[i].gb); }
  GameSlot *cur = &worlds[0];
  if (cur->newer_save) show_status(TR("Neuerer Spielstand gefunden. Wähle eine Spieldatei.", "Newer save found. Choose a game file."));
  // F5: what Link takes along, until the world he went to can be given it
  Loadout loadout;
  GameSlot *loadout_for = NULL;
  bool worlds_mixed = false;

  SDL_AudioSpec spec = {SDL_AUDIO_S16, 2, APU_SAMPLE_RATE};
  SDL_AudioStream *audio = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, NULL, NULL);
  if (audio) { SDL_SetAudioStreamGain(audio, volume_gain(false)); SDL_ResumeAudioStreamDevice(audio); }

  static uint8_t rgb[FB_W * FB_H * 3], paused_rgb[FB_W * FB_H * 3];
  static int16_t samples[APU_RING * 2];
  static SlotsMenu slots;
  PauseMenu pause;
  int undo_slot = -1;
  // Tracks only true->false transitions below, so the player sees a status line the moment a mod
  // fails -- whether that's immediately (a bad main.lua) or frames into play (a runaway handler)
  // -- without repeating it every subsequent frame the same mod stays disabled.
  int mod_count = 0;
  bool mod_was_enabled[MODS_MAX];
  uint64_t frames = 0, save_from = NO_SAVE, park_from = 0, ff_due = 0, switch_from = NO_SAVE;
  int ff_ratio = 1;                       // the audio stream's frequency ratio: settings.ff_speed while fast-forwarding
  bool muted = false, parked = false, fast = false;
  // without a keyboard: L + R + Start opens the pause menu, and so does Back (Select) when it is held
  enum { PAD_MENU = 1u << SDL_GAMEPAD_BUTTON_LEFT_SHOULDER | 1u << SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER | 1u << SDL_GAMEPAD_BUTTON_START, BACK_HELD = 600, PING_TAP = 300, TWICE = 450 };
  uint64_t back_tapped = 0;             // when Back was last let go after a short press
  uint32_t pad_held = 0;
  enum { RESCUE_WAIT = 180 };
  enum { BAR_ANEW = 30 };
  int bar_anew = BAR_ANEW;              // frames until the status bar was redrawn, at the start of a game and after a change of worlds
  uint64_t rescue_from = NO_SAVE;       // since when Link waits for the emergency warp
  bool text_was = false;
  uint32_t dirs_stale = 0;              // held since before a text box came or went: they count again once let go
  uint64_t back_since = 0;
  GameMode mode = MODE_PLAY;
  GameEnd end = GAME_QUIT;
  paused_game.rgb = paused_rgb;

  // the active game's, as the loop below uses them
  GB *gb;
  const char *dir;
  bool ages;
  BootDriver *boot;
#define ENTER_WORLD(slot) do { \
    cur = (slot); gb = cur->gb; dir = cur->dir; ages = cur->ages; boot = &cur->boot; \
    game_slot_activate(cur, win, audio); \
    mod_count = mods_count(); \
    for (int i = 0; i < mod_count; i++) mod_was_enabled[i] = mods_enabled(i); \
    for (int i = 0; i < mod_count; i++) if (!mod_was_enabled[i]) { show_status(TR("Mod ausgeschaltet", "Mod disabled")); break; } \
    if (!cur->visited && !world_start(cur)) end = GAME_FAILED; \
    cur->visited = true; \
    boot->since = frames; \
    undo_slot = -1; \
    framebuffer_to_rgb(display_frame.framebuffer, rgb); \
    session = (Session){gb, dir, cur->sav, paused_rgb, &mode, &parked, false, &frames, cur->game}; \
  } while (0)
  portal_reset();
  portal.stepped = portal.arriving = portal.trip = false;
  portal.leaving = -1;
  screen_white = 0;
  coop_boss_clear();
  cross_load();
  checkpoint_clear();
  story_clear();
  world_ui.open = world_ui.panel = gCrossPanel = false;
  _Static_assert(sizeof LANGUAGE_MARK <= sizeof straight_on.eram, "the mark and the language");
  if (straight_on.on && world_create(&worlds[0], straight_on.eram)) fprintf(stderr, "world: a new file for %s\n", worlds[0].game);
  straight_on.on = false;
  ENTER_WORLD(&worlds[0]);
  if (rando_on()) { worlds_mixed = true; ra_cheated(); }
  if (gDifficulty.rules) ra_cheated();
  {
    char run_dir[1200];
    snprintf(run_dir, sizeof run_dir, "%s%s", gs->cache, gs->run ? gs->run : "");
    stats_load(run_dir);
    snprintf(summary.path, sizeof summary.path, "%ssummary.txt", run_dir);
    summary.until = 0;
    rules_reset();
    music_seed(rando_on() ? rando_id() : 0x5eed);
    two_worlds = both_worlds;
  }

  for (bool running = end != GAME_FAILED; running && !gb->hung;) {
    uint8_t companion_glyphs[HUD_SLOTS];
    hud_glyphs(companion_glyphs, NULL);
    if (companion_update(gb, !ages, mode == MODE_PLAY && boot->phase == BOOT_OFF, companion_glyphs))
      item_buttons_store(dir);
    test_keys();
    SyncResult synced;
    if (sync_poll(&synced)) {
      if (synced.ok && !synced.error[0]) show_status("Synced");
      else if (sync_failures() == 1) show_status("Sync failed");
    }
    // the running game's files wait for the game to end; the rest go as soon as the server answers
    if (sync_cfg.code[0] && sync_should_retry()) sync_start(&sync_cfg, app_cache, both_worlds ? NULL : rom_id(app_cache, !is_ages(cur->game)));
    SDL_Event ev;
    while (poll_event(&ev)) {
      if (ev.type == SDL_EVENT_QUIT) {
        release_item_buttons(gb);
        if (mode == MODE_PAUSED) { end = GAME_QUIT; running = false; if (parked) slot_save(gb, dir, SLOT_AUTO, paused_rgb); }
        else { switch_from = NO_SAVE; mode = MODE_QUITTING; end = GAME_QUIT; park_from = frames; live_joy = 0; }
        continue;
      }
      if (ev.type == SDL_EVENT_GAMEPAD_ADDED) continue;
      if (ev.type == SDL_EVENT_KEY_DOWN && window_key(win, &ev.key)) continue;
      if (ev.type == SDL_EVENT_KEY_DOWN && ev.key.scancode == SDL_SCANCODE_F6 && !ev.key.repeat && (mode == MODE_PLAY || mode == MODE_PAUSED)) {
        release_item_buttons(gb);
        live_joy = 0;
        memset(&taps, 0, sizeof taps);
        if (mode == MODE_PLAY) {
          framebuffer_to_rgb(display_frame.framebuffer, paused_rgb);
          if (audio) { SDL_PauseAudioStreamDevice(audio); SDL_ClearAudioStream(audio); }
        }
        bool open = run_multiplayer(win, ren, tex, paused_rgb);
        if (mode == MODE_PLAY && audio) SDL_ResumeAudioStreamDevice(audio);
        if (!open) SDL_PushEvent(&(SDL_Event){.type = SDL_EVENT_QUIT});
        continue;
      }
      if (mode == MODE_PAUSED) {
        UiButton b;
        if (!menu_button(&ev, &b) || (ev.type == SDL_EVENT_KEY_DOWN && ev.key.repeat)) continue;
        PauseItem item;
        MenuAction a = pause_press(&pause, b, &item);
        if (a == MENU_BACK || (a == MENU_PICK && item == PAUSE_RESUME)) {
          mode = MODE_PLAY;
          if (audio) SDL_ResumeAudioStreamDevice(audio);
        } else if (a == MENU_PICK && (item == PAUSE_MULTIPLAYER || item == PAUSE_RANDOMIZER || item == PAUSE_CHECKLIST || item == PAUSE_RINGS || item == PAUSE_FEATS)) {
          multi_first = item == PAUSE_RANDOMIZER ? PAGE_SETUP : item == PAUSE_RINGS ? PAGE_RINGS : item == PAUSE_FEATS ? PAGE_FEATS : PAGE_MULTI;
          if (!(item == PAUSE_CHECKLIST ? run_checklist(win, ren, tex, paused_rgb) : run_multiplayer(win, ren, tex, paused_rgb))) { end = GAME_QUIT; running = false; if (parked) slot_save(gb, dir, SLOT_AUTO, paused_rgb); }
        } else if (a == MENU_PICK && (item == PAUSE_SAVE || item == PAUSE_LOAD)) {
          slots_scan(&slots, dir);
          slots_open(&slots, item == PAUSE_SAVE ? SLOT_SAVE : SLOT_LOAD);
          int slot = pick_slot(win, ren, tex, &slots, paused_rgb);
          if (slot == -2) { end = GAME_QUIT; running = false; if (parked) slot_save(gb, dir, SLOT_AUTO, paused_rgb); }
          else if (slot >= 0 && item == PAUSE_SAVE) {
            bool ok = slot_save(gb, dir, slot, paused_rgb);
            char msg[40];
            snprintf(msg, sizeof msg, TR("In Platz %d gesichert", "Saved to slot %d"), slot + 1);
            if (ok) { undo_slot = slot; show_undoable(msg); } else show_status(TR("Der Spielstand ließ sich nicht sichern", "Couldn't save the state"));
            pause.can_load = pause.can_load || ok;
          } else if (slot >= 0) {
            bool ok = slot_load(gb, dir, slot);
            char msg[40];
            snprintf(msg, sizeof msg, TR("Platz %d geladen", "Loaded slot %d"), slot + 1);
            show_status(ok ? msg : TR("Der Stand ließ sich nicht laden", "Couldn't load the state"));
            if (ok) { mode = MODE_PLAY; if (audio) SDL_ResumeAudioStreamDevice(audio); }
          }
        } else if (a == MENU_PICK && item == PAUSE_ACHIEVEMENTS) {
          if (!run_achievements(win, ren, tex, paused_rgb, false)) { end = GAME_QUIT; running = false; if (parked) slot_save(gb, dir, SLOT_AUTO, paused_rgb); }
        } else if (a == MENU_PICK && item == PAUSE_CHEATS) {
          if (!run_cheats(gb, win, ren, tex, paused_rgb)) { end = GAME_QUIT; running = false; if (parked) slot_save(gb, dir, SLOT_AUTO, paused_rgb); }
        } else if (a == MENU_PICK && item == PAUSE_SETTINGS) {
          if (!run_settings(win, ren, tex, paused_rgb, NULL)) { end = GAME_QUIT; running = false; if (parked) slot_save(gb, dir, SLOT_AUTO, paused_rgb); }
          if (audio) SDL_SetAudioStreamGain(audio, volume_gain(muted));
        } else if (a == MENU_PICK && item == PAUSE_RESCUE && race_locked()) {
          static uint64_t asked;
          if (SDL_GetTicks() - asked < 5000 && asked) {
            asked = 0;
            if (rush_lasts()) { rush_give_up(gb); mode = MODE_PLAY; if (audio) SDL_ResumeAudioStreamDevice(audio); }
            else { race_give_up(); race_told(); }
          } else if (rush_lasts()) { asked = SDL_GetTicks(); show_status(TR("Zum Aufgeben noch einmal auswählen. Der Boss-Rush endet dann", "Select it again to give up. The boss rush ends then")); }
          else { asked = SDL_GetTicks(); show_status(TR("Zum Aufgeben noch einmal auswählen. Die Uhr stoppt, die Sperren fallen", "Select it again to give up. The clock stops, everything opens")); }
        } else if (a == MENU_PICK && item == PAUSE_RESCUE) {
          if (!rescue_allowed(gb)) show_status(TR("Erst nach dem Vorspann möglich", "Only after the opening scenes"));
          else {
            rescue_from = frames;
            mode = MODE_PLAY;
            if (audio) SDL_ResumeAudioStreamDevice(audio);
          }
        } else if (a == MENU_PICK && item == PAUSE_QUIT) {
          if (parked) slot_save(gb, dir, SLOT_AUTO, paused_rgb);
          end = GAME_TO_LAUNCHER;
          running = false;
        }
        continue;
      }
      if (mode != MODE_PLAY) continue;
      if (cross_on() && bag_page(gb)) {
        bool open = strip_tapped;
        strip_tapped = false;
        if (ev.type == SDL_EVENT_KEY_DOWN && !ev.key.repeat) {
          Action a = bindings_key_action(&settings.bindings, (int)ev.key.scancode);
          open |= ev.key.scancode == SDL_SCANCODE_TAB || (settings.holdable_items != 6 && (a == ACT_ITEM_L || a == ACT_ITEM_R || ((ev.key.scancode == SDL_SCANCODE_Q || ev.key.scancode == SDL_SCANCODE_E) && a != ACT_A && a != ACT_B && a != ACT_START && a != ACT_SELECT)));
        } else if (ev.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN && (ev.gbutton.button == SDL_GAMEPAD_BUTTON_LEFT_SHOULDER || ev.gbutton.button == SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER)) {
          // with six items to hold these put things on buttons, unless they are bound otherwise
          Action a = bindings_pad_action(&settings.bindings, ev.gbutton.button);
          open |= settings.holdable_items != 6 || (a != ACT_ITEM_L && a != ACT_ITEM_R);
        }
        if (open && world_ui.panel && !world_ui.page.n) continue;
        if (open) {
          release_item_buttons(gb);
          world_ui.open = !world_ui.open;
          toast_until = 0;
          world_ui.tick = 0;
          world_fill(ages);
          coop_sound(gb, SND_MENU_MOVE);
          continue;
        }
        if (world_enter(gb, &ev)) { release_item_buttons(gb); continue; }
        if (world_ui.open && world_key(gb, &ev, ages)) continue;
      }
      uint32_t press = touch_pressed, release = touch_released;
      switch (ev.type) {
      case SDL_EVENT_KEY_DOWN:
        if (ev.key.repeat) break;
        if (ev.key.scancode == SDL_SCANCODE_AC_BACK) press |= 1u << ACT_PAUSE;
        // Cmd+S / Cmd+R on a Mac, Ctrl+S / Ctrl+R elsewhere (either works on both)
        else if ((ev.key.mod & (SDL_KMOD_GUI | SDL_KMOD_CTRL)) && ev.key.scancode == SDL_SCANCODE_S) press |= 1u << ACT_SAVE_STATE;
        else if ((ev.key.mod & (SDL_KMOD_GUI | SDL_KMOD_CTRL)) && ev.key.scancode == SDL_SCANCODE_R) press |= 1u << ACT_LOAD_STATE;
        else if (ev.key.scancode == SDL_SCANCODE_M) {
          muted = !muted;
          if (audio) SDL_SetAudioStreamGain(audio, volume_gain(muted));
          show_status(muted ? TR("Ton aus", "Sound off") : TR("Ton an", "Sound on"));
        }
        else if (ev.key.scancode == SDL_SCANCODE_P && bindings_key_action(&settings.bindings, SDL_SCANCODE_P) == ACTIONS) {
          if (!pings_now(gb) || !coop_ping(&coop_local, SDL_GetTicks())) { if (!coop_anyone()) show_status(TR("Zum Rufen muss ein Mitspieler verbunden sein", "Nobody is connected who could be called")); }
        }
        else if (ev.key.scancode == SDL_SCANCODE_F5) {          // to the other world and back
          if (race_locked()) race_says_no();
          else if (!both_worlds) show_status(ages ? "Add the Seasons ROM first" : "Add the Ages ROM first");
          else if (switch_from == NO_SAVE) { release_item_buttons(gb); switch_from = frames; }
        }
        else press |= action_bit(bindings_key_action(&settings.bindings, (int)ev.key.scancode));
        break;
      case SDL_EVENT_KEY_UP:
        release |= action_bit(bindings_key_action(&settings.bindings, (int)ev.key.scancode));
        break;
      case SDL_EVENT_WINDOW_FOCUS_LOST:
        release_item_buttons(gb);
        live_joy = 0;
        memset(&taps, 0, sizeof taps);
        fast = false;
        break;
      case SDL_EVENT_GAMEPAD_REMOVED:
        release_item_buttons(gb);
        release |= axis_releases;
        break;
      case SDL_EVENT_GAMEPAD_AXIS_MOTION:
        press |= action_bit(bindings_pad_action(&settings.bindings, axis_down));
        release |= axis_releases;
        if (stick_pressed && !portal.arriving && !boot->create && boot->phase != BOOT_OFF && boot->phase != BOOT_LANGUAGE) { boot->phase = BOOT_OFF; live_joy = 0; }
        break;
      case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
        {
          Action a = bindings_pad_action(&settings.bindings, ev.gbutton.button);
          if (a == ACTIONS && ev.gbutton.button == PAD_ANDROID_BACK) a = ACT_PAUSE;
          pad_held |= 1u << ev.gbutton.button;
          if ((pad_held & PAD_MENU) == PAD_MENU) { pad_held = 0; a = ACT_PAUSE; }               // L + R + Start
          else if (ev.gbutton.button == SDL_GAMEPAD_BUTTON_BACK) { back_since = SDL_GetTicks(); break; }        // held: the menu, too; else see its release
          press |= action_bit(a);
        }
        break;
      case SDL_EVENT_GAMEPAD_BUTTON_UP:
        pad_held &= ~(1u << ev.gbutton.button);
        release |= action_bit(bindings_pad_action(&settings.bindings, ev.gbutton.button));
        if (ev.gbutton.button == SDL_GAMEPAD_BUTTON_BACK && back_since) {        // a short press after all
          uint64_t now = SDL_GetTicks();
          // with others here a tap is a ping, and two of them, or a press that is a little longer, are the button itself (the map)
          if (now - back_since < PING_TAP && now - back_tapped > TWICE && pings_now(gb)) { coop_ping(&coop_local, now); back_tapped = now; }
          else press |= release;
          back_since = 0;
        }
        break;
      }
      if (press >> ACT_PAUSE & 1) { release_item_buttons(gb); mode = MODE_PAUSING; switch_from = NO_SAVE; park_from = frames; live_joy = 0; boot->phase = BOOT_OFF; continue; }
      if (press && !portal.arriving && !boot->create && boot->phase != BOOT_OFF && boot->phase != BOOT_LANGUAGE) { boot->phase = BOOT_OFF; live_joy = 0; }
      for (int a = 0; a < ACTIONS; a++) {
        int slot = a == ACT_ITEM_X ? 0 : a == ACT_ITEM_Y ? 1 : a == ACT_ITEM_L ? 2 : a == ACT_ITEM_R ? 3 : -1;
        if (press >> a & 1) {
          if (race_locked() && (a == ACT_FAST || a == ACT_SAVE_STATE || a == ACT_LOAD_STATE)) race_says_no();
          else if (a == ACT_FAST) fast = true;
          else if (a == ACT_SWAP) features_quick_swap(gb);
          else if (a == ACT_SAVE_STATE) { release_item_buttons(gb); save_from = frames; }
          else if (a == ACT_LOAD_STATE) {
            release_item_buttons(gb);
            bool ok = slot_load(gb, dir, 0);
            if (ok) { live_joy = 0; save_from = NO_SAVE; }
            show_status(ok ? TR("Platz 1 geladen", "Loaded slot 1") : TR("Platz 1 ist leer", "Slot 1 is empty"));
          }
          else if (slot >= 0) item_button(gb, dir, slot, true);
          else live_joy = tap_press(&taps, live_joy, joy_of((Action)a));
        }
        if (release >> a & 1) {
          if (a == ACT_FAST) fast = false;
          else if (slot >= 0) item_button(gb, dir, slot, false);
          else live_joy = tap_release(&taps, live_joy, joy_of((Action)a));
        }
      }
    }
    // Link walks where the devices point now; what no device holds any more is let go, and a tap too short for a frame still counts.
    // Only what is pressed in the game starts anything else, not what a menu was closed with.
    held_check();
    if (mode == MODE_PLAY && (boot->phase == BOOT_OFF || boot->phase == BOOT_LANGUAGE)) {
      uint32_t held = held_actions();
      bool text = W8(wTextIsActive) != 0;
      if (text != text_was) { dirs_stale = dirs_of(held); taps.unseen &= (uint8_t)~(JOY_UP | JOY_DOWN | JOY_LEFT | JOY_RIGHT); }
      text_was = text;
      dirs_stale &= held;
      held &= ~dirs_stale;
      uint8_t joy = 0, dirs = JOY_UP | JOY_DOWN | JOY_LEFT | JOY_RIGHT;
      for (int a = 0; a < ACTIONS; a++) if (held >> a & 1) joy |= joy_of((Action)a);
      live_joy = (uint8_t)((live_joy & ~dirs & (joy | taps.unseen)) | (joy & dirs) | (taps.unseen & dirs & (joy & dirs ? 0 : dirs)));
      static const Action slot_actions[4] = {ACT_ITEM_X, ACT_ITEM_Y, ACT_ITEM_L, ACT_ITEM_R};
      for (int slot = 0; slot < 4; slot++) if (slot_joy[slot] && !(held >> slot_actions[slot] & 1) && !(item_released >> slot & 1)) item_button(gb, dir, slot, false);
      if (!(held >> ACT_FAST & 1)) fast = false;
      pad_held &= pads_buttons();
    }
    bool bag = cross_on() && bag_page(gb), beside = bag && settings.widescreen;
    if (world_ui.open && !bag) world_ui.open = false;
    if (beside && !world_ui.panel) { world_fill(ages); world_ui.open = false; }
    world_ui.panel = beside;
    gCrossPanel = beside && world_ui.open;
    if (world_ui.open) {                // the game's own cursor stays where it is
      live_joy = 0;
      memset(&taps, 0, sizeof taps);
      dirs_stale = dirs_of(held_actions());
    }
    if (session.backgrounded) {
      session.backgrounded = false;
      mode = MODE_PAUSED;
      boot->phase = BOOT_OFF;
      pause_open(&pause, parked, any_slot(dir));
      if (audio) { SDL_PauseAudioStreamDevice(audio); SDL_ClearAudioStream(audio); }
    }
    if (!running) break;

    if (back_since && mode == MODE_PLAY && SDL_GetTicks() - back_since >= BACK_HELD) {
      back_since = 0;
      pad_held = 0;
      release_item_buttons(gb);
      mode = MODE_PAUSING; switch_from = NO_SAVE; park_from = frames; live_joy = 0; boot->phase = BOOT_OFF;
    }
    if (mode != MODE_PLAY) back_since = 0;

    if (run_request.pending && mode != MODE_QUITTING) {
      release_item_buttons(gb);
      end = GAME_CHANGE_RUN;
      if (mode == MODE_PAUSED) { if (parked) slot_save(gb, dir, SLOT_AUTO, paused_rgb); break; }
      switch_from = NO_SAVE;
      mode = MODE_QUITTING;
      park_from = frames;
      live_joy = 0;
    }

    if (mode == MODE_PLAY && boot->phase == BOOT_OFF && rush_lost(gb)) {
      framebuffer_to_rgb(display_frame.framebuffer, paused_rgb);
      if (audio) { SDL_PauseAudioStreamDevice(audio); SDL_ClearAudioStream(audio); }
      int next = run_lost(gb, win, ren, tex, paused_rgb);
      release_item_buttons(gb);
      end = next < 0 ? GAME_QUIT : next == LOST_HUB ? GAME_TO_LAUNCHER : GAME_CHANGE_RUN;
      running = false;
      break;
    }

    if (undo_tapped) {
      undo_tapped = false;
      char msg[40];
      snprintf(msg, sizeof msg, TR("Platz %d ist wieder wie vorher", "Slot %d is back as it was"), undo_slot + 1);
      show_status(undo_slot >= 0 && slot_undo(dir, undo_slot) ? msg : TR("Nichts zum Rückgängigmachen", "Nothing to undo"));
      undo_slot = -1;
    }

    if (threads_parked(gb) && loadout_file_running(gb)) {
      uint8_t *name = &W8(wLinkName);
      if (cur->rename && own.letters[0]) { memcpy(name, own.letters, 5); name[5] = 0; }
      else if (name[0]) memcpy(own.letters, name, 5);
      cur->rename = false;
    }
    if (both_worlds) {
      Progress other;
      bool there = world_progress(ages, &other);
      rando_other_world(rando_on() || (there && other.started), there ? &other : NULL);
    }

    stats_tick(SDL_GetTicks(), mode == MODE_PLAY && boot->phase == BOOT_OFF && threads_parked(gb) && loadout_file_running(gb));
    if (race_on()) race_tick(SDL_GetTicks(), mode == MODE_PLAY && boot->phase == BOOT_OFF && threads_parked(gb) && loadout_file_running(gb));

    if (mode == MODE_PAUSED) {
      race_pause_fill(&pause);
      pause_ui.menu = &pause;
      pause_ui.tap = GUI_NONE;
      UiScope was = ui_enter(pause_layer, false);
      present(ren, tex, paused_rgb);
      ui_leave(was);
      if (pause_ui.tap >= 0) push_button(UI_ACCEPT);
      oracles_frame_wait();
      continue;
    }

    // fast-forward's sound plays ff_speed times as fast; what it left queued is dropped on release,
    // as at normal speed it would play slowed down and late
    uint64_t before_frame = frames;
    int ratio = fast && mode == MODE_PLAY && (boot->phase == BOOT_OFF || boot->phase == BOOT_LANGUAGE) ? settings.ff_speed : 1;
    if (ratio != ff_ratio) {
      if (audio && ratio == 1) SDL_ClearAudioStream(audio);
      if (audio) SDL_SetAudioStreamFrequencyRatio(audio, (float)ratio);
      ff_ratio = ratio;
    }

    if (boot->phase == BOOT_LANGUAGE && FS_MODE(gb) != FS_MODE_LANGUAGE) {
      boot->phase = BOOT_MOVE;             // a language was picked: on to the file
      boot->since = frames;
      live_joy = 0;
    }
    if (boot->phase != BOOT_OFF && boot->phase != BOOT_LANGUAGE) {
      // fast-forward the logos and menus, silently
      for (int i = 0; i < 8 && !gb->hung && boot->phase != BOOT_OFF && boot->phase != BOOT_LANGUAGE; i++) { live_joy = boot_input(gb, boot, frames); features_frame(gb); gb_run_frame(gb); coop_frame(gb); ra_frame(); frames++; }
      if (boot->phase == BOOT_OFF) { live_joy = 0; fprintf(stderr, "boot into file %d done at frame %llu\n", boot->file + 1, (unsigned long long)frames); }
      apu_read_samples(&gb->apu, samples, APU_RING);
    } else if (fast && mode == MODE_PLAY) {
      // fast-forward: ff_speed times the Game Boy's frame rate, by the clock rather than the display
      // (a vsynced present comes at anything from 60 to 240 Hz), with the sound sped up to match.
      // Just pressed, or more than FF_MAX_LAG_NS behind on a device too slow for the speed: count
      // from now. The ring is drained every frame, as a late catch-up can run more than it holds.
      uint64_t now = SDL_GetTicksNS();
      if ((int64_t)(now - ff_due) > FF_MAX_LAG_NS) ff_due = now;
      if ((int64_t)(ff_due - now) > 0) { SDL_Delay(1); continue; }
      while (!gb->hung && (int64_t)(now - ff_due) >= 0) {
        features_frame(gb); gb_run_frame(gb); coop_frame(gb); ra_frame(); frames++; ff_due += GB_FRAME_NS / settings.ff_speed;
        uint32_t n = apu_read_samples(&gb->apu, samples, APU_RING);
        if (audio && SDL_GetAudioStreamQueued(audio) <= AUDIO_TARGET_BYTES * ff_ratio) SDL_PutAudioStreamData(audio, samples, n * 4);
      }
      oracles_frame_wait();
    } else {
      if (mode == MODE_PLAY && audio && SDL_GetAudioStreamQueued(audio) > AUDIO_TARGET_BYTES) { SDL_Delay(1); continue; }
      features_frame(gb); gb_run_frame(gb); coop_frame(gb); ra_frame();
      frames++;
    }
    // A stopped frame may have no sample and must never reach autosave or rendering.
    if (gb->hung) break;
    if (before_frame != frames) {
      for (int slot = 0; slot < 4; slot++) {
        if (item_frames[slot]) item_frames[slot]--;
        if (!item_frames[slot] && (item_released & (1u << slot))) {
          item_button(gb, dir, slot, false);
          item_released &= (uint8_t)~(1u << slot);
        }
      }
    }
    live_joy = tap_frame_ran(&taps, live_joy);

    if (settings.widescreen && mode == MODE_PLAY && boot->phase == BOOT_OFF && wide_npcs_update(gb)) npcs_signal();

    // pausing and quitting wait for a frame the state can be saved at
    if (mode == MODE_PAUSING || mode == MODE_QUITTING) {
      parked = threads_parked(gb);
      if (parked || frames - park_from > PARK_TIMEOUT) {
        framebuffer_to_rgb(display_frame.framebuffer, paused_rgb);
        if (mode == MODE_QUITTING) { if (parked) slot_save(gb, dir, SLOT_AUTO, paused_rgb); running = false; break; }
        mode = MODE_PAUSED;
        pause_open(&pause, parked, any_slot(dir));
        if (audio) { SDL_PauseAudioStreamDevice(audio); SDL_ClearAudioStream(audio); }
        continue;
      }
    }

    if (rescue_from != NO_SAVE && mode == MODE_PLAY && switch_from == NO_SAVE && portal.leaving < 0) {
      int file = -1;
      if (rescue_now(gb)) {
        rescue_from = NO_SAVE;
        show_status(ages ? TR("Notfall-Warp: Lynna-Stadt", "Emergency warp: Lynna City") : TR("Notfall-Warp: Horon-Dorf", "Emergency warp: Horon Village"));
      } else if (frames - rescue_from > RESCUE_WAIT && (file = rescue_by_file(gb)) >= 0) {
        // something holds the game up for good: it starts anew with the file, from the town
        rescue_from = NO_SAVE;
        uint8_t *kept = malloc(gb->eram_size);
        if (kept) {
          memcpy(kept, gb->eram, gb->eram_size);
          gb_reset(gb);
          memcpy(gb->eram, kept, gb->eram_size);
          free(kept);
          fibers_reset(gb);
          gb->input_at = live_input;
          gb_set_display(gb, &display_frame);
          *boot = (BootDriver){.phase = BOOT_TO_FILE_SELECT, .file = file, .open_file = true, .since = frames};
          live_joy = 0;
          coop_world_reset();
          show_status(TR("Notfall-Warp: Das Spiel startet am Speicherstand neu", "Emergency warp: the game starts again from the save"));
        }
      }
    }

    if (rando_trip()) {                 // a dungeon of the other world, or the way out of one
      portal.stepped = false;
      portal.trip = true;
      portal.leaving = TRIP_FRAMES;
      if (switch_from != NO_SAVE) switch_from = NO_SAVE;
    }
    if (portal.stepped) {
      portal.stepped = false;
      if (!both_worlds) show_status(ages ? TR("Für die Reise fehlt das Seasons-ROM", "The Seasons ROM is missing for the trip") : TR("Für die Reise fehlt das Ages-ROM", "The Ages ROM is missing for the trip"));
      else if (mode == MODE_PLAY && switch_from == NO_SAVE) { portal_leave(gb); portal.leaving = portal.trip ? TRIP_FRAMES : PORTAL_FRAMES; }
    }
    input_off = false;
    if (portal.leaving >= 0) {
      if (portal.leaving) portal.leaving--;
      input_off = true;
      if (!portal.leaving && switch_from == NO_SAVE) switch_from = frames;
      screen_white = portal.trip ? 255 : 255 * (PORTAL_FRAMES - portal.leaving) / PORTAL_FRAMES;
    } else if (portal.arriving && (loadout_file_running(gb) || (boot->phase != BOOT_OFF && boot->phase != BOOT_LANGUAGE))) {
      screen_white = 255;
      if (boot->phase == BOOT_OFF && !progress_read(!ages, &gb->wram[0][PROGRESS_FILE]).started) {      // its opening scenes come first
        portal.arriving = portal.trip = false;
        show_status(ages ? TR("Erst nach Lynna-Stadt. In Vasus Laden geht es zurück", "To Lynna City first. Vasu's shop is the way back") : TR("Erst nach Horon-Dorf. In Vasus Laden geht es zurück", "To Horon Village first. Vasu's shop is the way back"));
      } else if (boot->phase == BOOT_OFF && loadout_for != cur && threads_parked(gb) && loadout_can_give(gb)) {
        portal.arriving = false;
        bool trip = portal.trip;
        portal.trip = false;
        if (trip && rush_on()) {}           // rush_frame puts him before the next one
        else if (trip) rando_arrive(gb);
        else portal_arrive(gb);
      }
    } else if (portal.arriving && boot->phase == BOOT_OFF && portal.blank < BLANK_FRAMES) {         // the file is chosen, and not open yet
      portal.blank++;
      screen_white = 255;
    } else if (screen_white) screen_white = screen_white > 12 ? screen_white - 12 : 0;

    if (save_from != NO_SAVE && threads_parked(gb)) {
      framebuffer_to_rgb(display_frame.framebuffer, rgb);
      bool ok = slot_save(gb, dir, 0, rgb);
      if (ok) { undo_slot = 0; show_undoable(TR("In Platz 1 gesichert", "Saved to slot 1")); } else show_status(TR("Der Spielstand ließ sich nicht sichern", "Couldn't save the state"));
      save_from = NO_SAVE;
    } else if (save_from != NO_SAVE && frames - save_from > PARK_TIMEOUT) {
      show_status(TR("Hier geht das Sichern nicht", "Can't save here"));
      save_from = NO_SAVE;
    }
    if (toast_until < SDL_GetTicks() && !W8(wTextIsActive) && !W8(wOpenedMenuType)) {              // not over what somebody says, nor over the bag
      const char *news = rando_message();
      if (news) { show_status(news); toast_until += 2000; }
    }
    // F5 waits, usually no time at all, for a frame between the game's own updates (a scripted scene
    // or a room change ends first): the world that is left can then be saved and gone back to as it is
    if (switch_from != NO_SAVE && threads_parked(gb)) {
      bool in_file = loadout_file_running(gb);
      if (!in_file || loadout_can_take(gb) || (rush_on() && portal.trip)) {
        switch_from = NO_SAVE;
        save_from = NO_SAVE;
        release_item_buttons(gb);
        cur->in_file = in_file;
        save_sram(gb, cur->sav);
        apu_read_samples(&gb->apu, samples, APU_RING);
        cur->display = display_frame;
        GameSlot *to = cur == &worlds[0] ? &worlds[1] : &worlds[0];
        // Left again before what Link brought could be given: this world never had it, so the
        // other one still has everything and this one's older values must not replace it.
        if (loadout_for == cur) loadout_for = NULL;
        else if (in_file && !rando_on()) { loadout_take(gb, &loadout); loadout_for = to; }     // there each thing is for one world
        stats_trip();
        portal_reset();
        portal.arriving = portal.leaving >= 0;
        portal.blank = 0;
        portal.leaving = -1;
        to->rename = own.letters[0] != 0;
        if (world_create(to, cur->gb->eram)) fprintf(stderr, "world: a new file for %s\n", to->game);
        ENTER_WORLD(to);
        bar_anew = BAR_ANEW;
        if (end == GAME_FAILED) {               // its save state does not load: start at its title
          end = GAME_QUIT;
          fprintf(stderr, "starting %s at its title screen instead\n", cur->game);
        }
        if (worlds_mixed) ra_cheated();
        show_status(ages ? TR("Welt: Ages", "World: Ages") : TR("Welt: Seasons", "World: Seasons"));
        fprintf(stderr, "world: %s at frame %llu\n", cur->game, (unsigned long long)frames);
        continue;
      }
    }
    if (switch_from != NO_SAVE && frames - switch_from > PARK_TIMEOUT) {
      switch_from = NO_SAVE;
      portal.leaving = -1;
      portal.trip = false;
      show_status(TR("Hier geht der Wechsel nicht", "Can't change worlds here"));
    }
    if (loadout_for == cur && boot->phase == BOOT_OFF && threads_parked(gb) && loadout_can_give(gb)) {
      loadout_give(gb, &loadout);
      loadout_for = NULL;
      worlds_mixed = true;
      ra_cheated();             // items from the other game would unlock achievements unearned
      fprintf(stderr, "world: gave Link's things to %s at frame %llu\n", cur->game, (unsigned long long)frames);
    }
    // The bar at the top is drawn completely after each change of worlds: at the first frame Link can play, and once more when
    // whatever still was on its way to the screen from the arrival has come through.
    if (bar_anew && boot->phase == BOOT_OFF && loadout_file_running(gb) && threads_parked(gb) && !gb->wram[0][wOpenedMenuType & 0xfff]) {
      if (bar_anew == BAR_ANEW || bar_anew == 1) cross_bar_anew(gb);
      bar_anew--;
    }
    uint32_t n = apu_read_samples(&gb->apu, samples, APU_RING);
    if (audio && mode == MODE_PLAY && ff_ratio == 1) sound_out(audio, samples, n);
    framebuffer_to_rgb(display_frame.framebuffer, rgb);
    strip_shown = cross_on() && bag_page(gb) && (!world_ui.panel || world_ui.page.n);
    strip_seasons = world_ui.panel ? ages : !ages != world_ui.open;
    present_game(ren, gb->sample, rgb, !ages, cur->rom, cur->rom_size);
    strip_shown = false;
    apply_mod_writes(gb);
    for (int i = 0; i < mod_count; i++) {
      bool now = mods_enabled(i);
      if (mod_was_enabled[i] && !now) show_status(TR("Mod ausgeschaltet", "Mod disabled"));
      mod_was_enabled[i] = now;
    }
    if (frames % 600 == 0) save_sram(gb, cur->sav);
    if (gs->max_frames && frames >= gs->max_frames) running = false;
  }
  ra_end();
  race_pause();
  rush_pause();
  stats_pause();
  coop_leave_game();
  companion_clear();
  if (gb->hung) {
    write_crash_log(gb, dir, cur->game, ages, frames);
    end = GAME_STOPPED;
  }
  else if (gs->max_frames && end != GAME_FAILED) fprintf(stderr, "ran %llu frames, state %016llx\n", (unsigned long long)frames, (unsigned long long)gb_state_hash(gb));
  if (!gb->hung && end != GAME_FAILED) save_sram(gb, cur->sav);
  release_item_buttons(gb);
  // the world that is not active: saved where it was left, as the active one was
  for (int i = 0; i < 2; i++) {
    GameSlot *s = &worlds[i];
    if (s == cur || !s->visited || !s->in_file) continue;
    framebuffer_to_rgb(s->display.framebuffer, rgb);
    slot_save(s->gb, s->dir, SLOT_AUTO, rgb);
  }
  session.gb = NULL;
  playing = NULL;
  if (audio) SDL_DestroyAudioStream(audio);
  SDL_SetWindowTitle(win, "Oracles");
  // Closes every mod's Lua state now rather than leaving them alive (with handlers registered
  // against this game) for as long as the launcher happens to sit idle, or for a different game
  // entirely if the player picks one next. main()'s loop re-scans game-agnostically before the
  // launcher is shown again, and the next run_game re-inits for whichever game is actually picked.
  features.treasure_swap = NULL;
  mods_shutdown();
  gb_set_display(NULL, NULL);
  paused_game.gb = NULL;
  wide_npcs_stop();
  bool both_used = worlds[0].visited && worlds[1].visited;
  for (int i = 0; i < 2; i++) game_slot_free(&worlds[i]);
  rando_forget();
  both_worlds = both_used;                // main syncs what was played
  return end;
#undef ENTER_WORLD
}

#ifdef __ANDROID__
#include <android/log.h>
#include <unistd.h>

static int log_pipe[2];

static int SDLCALL log_thread(void *data) {
  (void)data;
  char buf[1024];
  ssize_t n;
  while ((n = read(log_pipe[0], buf, sizeof buf - 1)) > 0) {
    buf[n] = 0;
    __android_log_write(ANDROID_LOG_INFO, "oracles", buf);
  }
  return 0;
}

// The engine reports on stderr, which Android discards: send it to logcat.
static void stderr_to_logcat(void) {
  if (pipe(log_pipe) != 0) return;
  setvbuf(stderr, NULL, _IOLBF, 0);
  dup2(log_pipe[1], 2);
  SDL_DetachThread(SDL_CreateThread(log_thread, "log", NULL));
}
#endif

// The last randomizer run, in the cache's randomizer.txt: whether it is still being played, the mode, the
// players, which one this is, the options and the seed. False when none is being played.
static bool last_run_load(const char *cache, RandoRun *run) {
  char path[1100];
  bool active;
  snprintf(path, sizeof path, "%srandomizer.txt", cache);
  return run_file_read(path, run, &active) && active;
}

static void last_run_store(const char *cache, bool active) {
  char path[1100];
  RandoRun q = *rando_run();
  if (!active && !last_run_load(cache, &q)) return;
  if (active) { q.damage = gDifficulty.damage; q.fast = gDifficulty.fast; q.shared_bosses = gDifficulty.shared_bosses; q.no_boss_bar = !gDifficulty.boss_bar; q.rules = gDifficulty.rules; }
  snprintf(path, sizeof path, "%srandomizer.txt", cache);
  run_file_write(path, &q, active);
  if (!active) return;
  char run[RUN_NAME];                   // and in its own folder, for the list to go on from
  run_folder(&q, run, sizeof run);
  snprintf(path, sizeof path, "%s%srun.txt", cache, run);
  run_file_write(path, &q, false);
}

// Before a new normal game: the one that was played until now is put aside in backup_previous, in a folder with the date, because
// it gets overwritten. The newest BACKUPS are kept. The randomizer's runs stay where they are (platform/runs.h).
enum { BACKUPS = 10 };
static struct { char name[64][96]; int n; } backup_names;
static SDL_EnumerationResult SDLCALL backup_seen(void *own_only, const char *dir, const char *name) {
  (void)own_only; (void)dir;
  // only what looks like one of ours: 2026-12-23_10-29-00_...
  if (strlen(name) < 90 && strlen(name) > 20 && name[4] == '-' && name[7] == '-' && name[10] == '_' && name[13] == '-' && name[16] == '-' && name[19] == '_' && backup_names.n < 64) snprintf(backup_names.name[backup_names.n++], sizeof backup_names.name[0], "%s", name);
  return SDL_ENUM_CONTINUE;
}
static int by_name(const void *a, const void *b) { return strcmp(a, b); }
static SDL_EnumerationResult SDLCALL backup_drop(void *ctx, const char *dir, const char *name) {
  (void)ctx;
  char path[1400];
  SDL_PathInfo info;
  snprintf(path, sizeof path, "%s%s", dir, name);
  if (SDL_GetPathInfo(path, &info) && info.type == SDL_PATHTYPE_DIRECTORY) SDL_EnumerateDirectory(path, backup_drop, NULL);
  SDL_RemovePath(path);
  return SDL_ENUM_CONTINUE;
}
static bool saves_here(const char *cache, const char *run) {
  char path[1300];
  for (int g = 0; g < 2; g++) for (int k = 0; k < 2; k++) {
    snprintf(path, sizeof path, "%s%s%s/%s", cache, run, rom_id(cache, g == 0), k ? "state_auto" : "sram.sav");
    if (file_exists(path)) return true;
  }
  return false;
}
// Only the saves go along, not the ROM beside them.
static void backup_previous(const char *cache) {
  if (!saves_here(cache, "")) return;
  char top[1100], to[1300], when[24];
  time_t now = time(NULL);
  strftime(when, sizeof when, "%Y-%m-%d_%H-%M-%S", localtime(&now));
  snprintf(top, sizeof top, "%sbackup_previous/", cache);
  snprintf(to, sizeof to, "%s%s_normales-spiel/", top, when);
  bool ok = SDL_CreateDirectory(to);
  for (int g = 0; g < 2; g++) {
    static const char *const files[] = {"sram.sav", "state_auto", "state_1", "state_2", "state_3", "state_4"};
    const char *id = rom_id(cache, g == 0);
    char src[1300], dst[1400];
    snprintf(dst, sizeof dst, "%s%s", to, id);
    ok = ok && SDL_CreateDirectory(dst);
    for (size_t i = 0; i < 2 * sizeof files / sizeof *files; i++) {
      const char *file = files[i / 2], *end = i & 1 ? ".thumb" : "";
      snprintf(src, sizeof src, "%s%s/%s%s", cache, id, file, end);
      snprintf(dst, sizeof dst, "%s%s/%s%s", to, id, file, end);
      if (file_exists(src)) ok = SDL_CopyFile(src, dst) && ok;
    }
  }
  if (!ok) { fprintf(stderr, "backup: could not copy to %s: %s\n", to, SDL_GetError()); show_status(TR("Sicherung des letzten Spiels ging nicht", "Could not back up the last game")); return; }
  fprintf(stderr, "backup: the last game is in %s\n", to);
  backup_names.n = 0;
  SDL_EnumerateDirectory(top, backup_seen, NULL);
  qsort(backup_names.name, (size_t)backup_names.n, sizeof backup_names.name[0], by_name);
  for (int i = 0; i < backup_names.n - BACKUPS; i++) {
    snprintf(to, sizeof to, "%s%s", top, backup_names.name[i]);
    SDL_EnumerateDirectory(to, backup_drop, NULL);
    SDL_RemovePath(to);
  }
}

// Carries out run_request. True for a randomizer run, with its folder made: its saves are apart from the
// usual ones, and going back to a seed with the same options goes on with it.
static bool run_begin(const char *cache, char *run, size_t size) {
  RandoRun q = run_request.run;
  run_request.pending = false;
  race_stop();
  rando_stop();
  cross_path[0] = 0;
  if (q.mode == RANDO_OFF && !q.damage) difficulty_set(setup.damage, setup.fast, setup.shared_bosses, setup.boss_bar, setup.rules);          // a run brings its own, and it ends with it
  if (q.mode == RANDO_OFF) { last_run_store(cache, false); ids_load(cache, ""); show_status(TR("Normales Spiel", "Normal game")); return false; }
  static const char *const kind[] = {"", "solo", "koop", "multi", "rennen", "rush"};
  run_folder(&q, run, size);
  char path[1300];
  snprintf(path, sizeof path, "%s%s", cache, run);
  for (int g = 0; g < 2; g++) {
    snprintf(path, sizeof path, "%s%s%s", cache, run, rom_id(cache, g == 0));
    SDL_CreateDirectory(path);
  }
  snprintf(path, sizeof path, "%s%s", cache, run);
  if (q.damage) difficulty_set(q.damage, q.fast, q.shared_bosses, !q.no_boss_bar, q.rules);
  if (!rando_start(&q, path)) { show_status(TR("Dieser Seed geht nicht. Nimm einen anderen", "This seed does not work. Take another one")); return false; }
  snprintf(cross_path, sizeof cross_path, "%s%scross.txt", cache, run);
  last_run_store(cache, true);
  ids_load(cache, run);
  race_load(path);
  rush_load(path);
  spoiler_store();
  fprintf(stderr, "randomizer: seed %s, %s, options %03x, player %d of %d, %d places\n", q.seed, kind[q.mode], q.options, q.player, q.players, rando_places());
  char msg[100];
  if (q.players > 1 && q.player == 1 && net_info()->status == NET_OFF) multiplayer_host(0, q.players);
  if (q.players > 1 && net_info()->status == NET_OFF) snprintf(msg, sizeof msg, TR("Randomizer %s. Pause > Mehrspieler: beitreten", "Randomizer %s. Pause > Multiplayer: join"), q.seed);
  else if (q.players > 1 && net_info()->player == 1 && !coop_anyone()) snprintf(msg, sizeof msg, TR("Randomizer %s. Pause > Mehrspieler zeigt den Lobby-Code", "Randomizer %s. Pause > Multiplayer shows the lobby code"), q.seed);
  else snprintf(msg, sizeof msg, "Randomizer %s", q.seed);
  show_status(msg);
  return true;
}

// An automatic state of the title screen, with no save file beside it: nothing to go on with.
static bool only_title(const GameStart *gs) {
  if (gs->start_file != LAUNCH_RESUME) return false;
  char dir[1100], path[1300];
  snprintf(dir, sizeof dir, "%s%s%s", gs->cache, run_of(gs), gs->game);
  slot_path(path, sizeof path, dir, SLOT_AUTO, "");
  GB *was = calloc(1, sizeof *was);
  bool played = !was || !oracles_load_boot_state(was, path) || was->wram[0][PROGRESS_NAME];
  for (int i = 0; i < UI_FILES && !played; i++) played = ui_file_data(was->eram, sizeof was->eram, is_ages(gs->game), i) != NULL;
  free(was);
  return !played;
}

// The game that was played last, where it was left; Ages at its title when there is nothing yet.
static void start_latest(GameStart *gs, char *game, size_t size) {
  GameStart best = *gs;
  SDL_Time newest = 0;
  char id[16];
  snprintf(game, size, "%s", rom_id(gs->cache, true));
  // nothing played yet: the world chosen to begin in
  int begin = rando_on() ? rando_run()->start : setup.start;
  if (cached(gs->cache, rom_id(gs->cache, !begin))) snprintf(game, size, "%s", rom_id(gs->cache, !begin));
  best.start_file = LAUNCH_TITLE;
  best.open_file = false;
  for (int g = 0; g < 2; g++) {
    snprintf(id, sizeof id, "%s", rom_id(gs->cache, g == 0));
    GameStart one = {gs->cache, id, LAUNCH_TITLE, false, 0, false, gs->max_frames, gs->run};
    if (!cached(gs->cache, id) || !latest_start(&one) || latest_time <= newest || only_title(&one)) continue;
    newest = latest_time;
    best = one;
    snprintf(game, size, "%s", id);
  }
  best.game = game;
  best.fresh = false;
  *gs = best;
}

// The start page, before any game runs. start.choice says what comes next. False when the window is closed.
// The hub's background: the title screens out of the ROMs that are here, kept beside them once made. Only while no game runs.
static void titles_load(const char *cache) {
  static char shown[2][16];
  for (int g = 0; g < 2; g++) {
    const char *id = rom_id(cache, !g);
    bool here = cached(cache, id);
    if (here ? !strcmp(shown[g], id) : !shown[g][0]) continue;
    if (here && !hero_there(g ? HERO_DIN : HERO_NAYRU)) {
      char path[1300];
      size_t n = 0;
      snprintf(path, sizeof path, "%s%s/rom.bin", cache, id);
      uint8_t *rom = oracles_read_file(path, &n);
      if (rom) heroes_from_rom(rom, n);
      free(rom);
    }
    snprintf(shown[g], sizeof shown[g], "%s", here ? id : "");
    if (!here) { gui_hub_title(g, NULL); continue; }
    static uint8_t rgb[TITLE_BYTES];
    char path[1300];
    snprintf(path, sizeof path, "%s%s/title.rgb", cache, id);
    size_t n = 0;
    uint8_t *kept = file_exists(path) ? oracles_read_file(path, &n) : NULL;
    bool ok = kept && n == TITLE_BYTES;
    if (ok) memcpy(rgb, kept, TITLE_BYTES);
    free(kept);
    if (!ok) {
      size_t size = 0, tab_size = 0;
      char tab_path[1300], rom_path[1300];
      snprintf(rom_path, sizeof rom_path, "%s%s/rom.bin", cache, id);
      snprintf(tab_path, sizeof tab_path, "%s%s/cyctab.bin", cache, id);
      uint8_t *rom = oracles_read_file(rom_path, &size), *tab = oracles_read_file(tab_path, &tab_size);
      ok = rom && tab && size == tab_size && title_picture(rom, tab, size, rgb);
      free(rom);
      free(tab);
      if (ok) write_file(path, rgb, TITLE_BYTES);
      else fprintf(stderr, "no title screen from %s: a plain background instead\n", id);
    }
    gui_hub_title(g, ok ? rgb : NULL);
  }
}

static void resume_fill(const char *cache, RandoRun *last) {
  char game[16];
  if (!playing) titles_load(cache);
  bool active = last_run_load(cache, last);
  GameStart usual = {cache, "", LAUNCH_TITLE, false, 0, false, 0, NULL};
  start_latest(&usual, game, sizeof game);
  memset(&resume, 0, sizeof resume);
  resume.normal = usual.start_file != LAUNCH_TITLE;
  snprintf(resume.normal_text, sizeof resume.normal_text, "%s", is_ages(game) ? "Ages" : "Seasons");
  for (int g = 0; g < 2; g++) resume.rom[g] = cached(cache, rom_id(cache, !g));
  runs_look();
  const RunEntry *newest = NULL;
  for (int i = 0; i < runs.n && !newest; i++) if (!runs.e[i].lost) newest = &runs.e[i];       // a lost rush is not gone on with
  resume.randomizer = (newest || runs.n > 1) && both_cached(cache);
  if (newest) *last = newest->run;
  if (runs.n > 1) snprintf(resume.rando_text, sizeof resume.rando_text, TR("%d Durchgänge", "%d runs"), runs.n);
  else if (newest) snprintf(resume.rando_text, sizeof resume.rando_text, "%s, %s", run_mode(newest), newest->run.seed);
  resume.rando_first = resume.randomizer && (active || !resume.normal);
  // Link's name in the save that was played last, until a game runs and says it
  if (!own.letters[0] && (resume.normal || resume.randomizer)) {
    char path[1300], run[80] = "";
    size_t size = 0;
    if (resume.rando_first) run_folder(last, run, sizeof run);
    for (int g = 0; g < 2 && !own.letters[0]; g++) {
      const char *id = rom_id(cache, is_ages(game) == (g == 0));
      snprintf(path, sizeof path, "%s%s%s/sram.sav", cache, run, id);
      uint8_t *sram = file_exists(path) ? oracles_read_file(path, &size) : NULL;
      for (int i = 0; i < UI_FILES && sram && !own.letters[0]; i++) {
        const uint8_t *file = ui_file_data(sram, size, is_ages(id), i);
        if (file) memcpy(own.letters, file + PROGRESS_NAME - PROGRESS_FILE, sizeof own.letters);
      }
      free(sram);
    }
  }
}

static bool run_start(SDL_Window *win, SDL_Renderer *ren, SDL_Texture *tex, const char *cache) {
  RandoRun last, was = *rando_run();
  resume_fill(cache, &last);
  start.open = true;
  start.invited = false;
  start.choice = START_QUIT;
  runs.any = false;
  multi_first = PAGE_START;
  bool ok = run_multiplayer(win, ren, tex, NULL);
  start.open = false;
  if (!ok) return false;
  if (runs.any) last = runs.chosen;
  if (run_request.pending) start.choice = START_RANDO;          // a new run, or the host's
  else if (start.choice == START_RANDO) { run_request.run = last; run_request.pending = true; if (net_info()->player == 1 && last.players < 2) net_close(); }
  else if (start.choice == MULTI_JOIN && was.mode != RANDO_OFF && rando_on()) { run_request.run = was; run_request.pending = true; }        // the host still plays the same
  else if (start.choice == START_NEW && setup.mode != RANDO_OFF) { run_request.run = *rando_run(); run_request.pending = true; }             // the one set up is the one that was left
  return true;
}

// The world to begin in was changed, and it matters: nothing was played yet in either.
static bool begin_elsewhere(int start) {
  if (!playing || is_ages(playing) == (start == 0) || !cached(app_cache, rom_id(app_cache, !start))) return false;
  for (int i = 0; i < 2; i++) if (worlds[i].loaded && (worlds[i].kept || loadout_file_running(worlds[i].gb))) return false;
  return true;
}

int main(int argc, char **argv) {
  const char *rom_arg = NULL, *game_arg = NULL, *cache_arg = NULL;
  const char *join_arg = NULL;
  bool host_arg = false;
  int host_port = 0, players_arg = NET_PLAYERS;
  int file_arg = -1, state_arg = -1;
  bool file_given = false, latest = false, launcher = false, go_on = false, menu = false;
  uint64_t max_frames = 0;
  for (int i = 1; i < argc; i++) {
    if (!strcmp(argv[i], "--game") && i + 1 < argc) game_arg = argv[++i];
    else if (!strcmp(argv[i], "--frames") && i + 1 < argc) max_frames = strtoull(argv[++i], NULL, 10);
    else if (!strcmp(argv[i], "--cache") && i + 1 < argc) cache_arg = argv[++i];
    else if (!strcmp(argv[i], "--file") && i + 1 < argc) { file_given = true; file_arg = atoi(argv[++i]) - 1; }
    else if (!strcmp(argv[i], "--latest")) latest = true;
    else if (!strcmp(argv[i], "--launcher")) launcher = true;
    else if (!strcmp(argv[i], "--continue")) go_on = true;
    else if (!strcmp(argv[i], "--menu")) menu = true;
    else if (!strcmp(argv[i], "--host")) host_arg = true;
    else if (!strcmp(argv[i], "--port") && i + 1 < argc) {
      host_port = atoi(argv[++i]);
      if (host_port < 1 || host_port > 65535) { fprintf(stderr, "--port must be 1-65535\n"); return 2; }
    }
    else if (!strcmp(argv[i], "--players") && i + 1 < argc) {
      players_arg = atoi(argv[++i]);
      if (players_arg < 2 || players_arg > NET_PLAYERS) { fprintf(stderr, "--players must be 2-%d\n", NET_PLAYERS); return 2; }
    }
    else if (!strcmp(argv[i], "--join") && i + 1 < argc) join_arg = argv[++i];
    else if (!strcmp(argv[i], "--state") && i + 1 < argc) {
      const char *value = argv[++i];
      if (!strcmp(value, "auto")) state_arg = SLOT_AUTO;
      else if (strlen(value) == 1 && value[0] >= '1' && value[0] < '1' + UI_SLOTS) state_arg = value[0] - '1';
      else { fprintf(stderr, "--state must be auto or 1-%d\n", UI_SLOTS); return 2; }
    }
    else if (argv[i][0] != '-') rom_arg = argv[i];
    else { fprintf(stderr, "usage: oracles-native [ROM] [--game ages|seasons] [--file 1-3 | --state auto|1-4 | --latest] [--continue | --menu | --launcher] [--host [--players 2-3] [--port N] | --join CODE] [--cache DIR] [--frames N]\n"); return 2; }
  }
  if (host_arg && join_arg) { fprintf(stderr, "--host and --join cannot be combined\n"); return 2; }
  if (latest && (file_given || state_arg >= 0 || (!rom_arg && !game_arg))) {
    fprintf(stderr, "--latest requires a ROM or --game and cannot be combined with --file or --state\n");
    return 2;
  }
  if (state_arg >= 0 && (file_given || (!rom_arg && !game_arg))) {
    fprintf(stderr, "--state requires a ROM or --game and cannot be combined with --file\n");
    return 2;
  }

#ifdef __ANDROID__
  stderr_to_logcat();
  SDL_SetHint(SDL_HINT_JOYSTICK_THREAD, "1");           // Windows: controllers are noticed whatever the window is doing
  SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1");
  SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight Portrait");
  touch_on = true;
#endif
  // ORACLES_TOUCH=1 shows the overlay on desktop, with the mouse as a finger
  if (getenv("ORACLES_TOUCH")) { touch_on = touch_mouse = true; SDL_SetHint(SDL_HINT_MOUSE_TOUCH_EVENTS, "1"); }
  if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMEPAD)) { fprintf(stderr, "%s\n", SDL_GetError()); return 2; }
  pads_open(false);
  SDL_AddEventWatch(on_app_event, NULL);
  char cache[1024];
  if (cache_arg) snprintf(cache, sizeof cache, "%s%s", cache_arg, cache_arg[strlen(cache_arg) - 1] == '/' ? "" : "/");
  else { char *p = SDL_GetPrefPath("oracles-decomp", "oracles"); if (!p) { fprintf(stderr, "%s\n", SDL_GetError()); return 2; } data_folder(cache, sizeof cache, p); SDL_free(p); }
  SDL_CreateDirectory(cache);
  char hello[120];
  snprintf(hello, sizeof hello, "Oracles " COOP_VERSION ", %s", SDL_GetPlatform());
  log_begin(cache, hello);

  SDL_Window *win;
  SDL_Renderer *ren;
  SDL_Texture *tex;
  char window_size[1100];
  snprintf(window_size, sizeof window_size, "%swindow.txt", cache);
  if (!oracles_open_window("Oracles", window_size, &win, &ren, &tex)) { fprintf(stderr, "%s\n", SDL_GetError()); return 2; }
  if (!gui_init(ren)) { fprintf(stderr, "could not load the menu font\n"); return 2; }
  gui_button_event = SDL_RegisterEvents(1);
  gui_theme(&gui_t, false);
  snprintf(settings_path, sizeof settings_path, "%ssettings.ini", cache);
  snprintf(app_cache, sizeof app_cache, "%s", cache);
  sync_config_load(&sync_cfg, cache);
  ra_init(cache, achievement_status);
  settings_reload(win);
  update_start();
  if (!max_frames) titles_load(cache);
  if (settings.widescreen && !file_exists(window_size)) fit_window_to_picture(win);

  menu_language_load();
  setup_load();
  typed_load();
  char heroes_path[1300];
  snprintf(heroes_path, sizeof heroes_path, "%sheroes.txt", app_cache);
  heroes_load(heroes_path);
  snprintf(heroes_path, sizeof heroes_path, "%sfeats.txt", app_cache);
  feats_load(heroes_path);
  ids_load(cache, "");
  if (host_arg && !multiplayer_host((uint16_t)host_port, players_arg)) show_status(net_info()->error);
  if (join_arg && !multiplayer_join(join_arg)) show_status(TR("Das ist kein Lobby-Code", "That is no lobby code"));

  // a ROM or --game on the command line starts that game directly; quitting it opens the launcher
  char game[16] = "";
  GameStart gs = {cache, game, LAUNCH_TITLE, false, 0, false, max_frames, NULL};
  bool direct = false;
  char run_dir[80];
  char rom_err[200] = {0};
  if (rom_arg) { if (!extract(rom_arg, cache, game, rom_err, sizeof rom_err)) return 2; direct = max_frames || file_given || latest || state_arg >= 0; }      // else it is added, and the hub opens
  else if (game_arg) {
    // --game ages|seasons starts that game's active ROM; a folder name (ages-eu) picks one
    const char *id = strchr(game_arg, '-') ? game_arg : rom_id(cache, is_ages(game_arg));
    if (!cached(cache, id)) { fprintf(stderr, "%s is not installed; run once with its ROM path\n", game_arg); return 2; }
    snprintf(game, sizeof game, "%s", id);
    direct = true;
    if (file_arg >= 0 && file_arg < UI_FILES) {
      static Launcher probe;
      launcher_load(&probe, cache);
      gs.start_file = file_arg;
      gs.open_file = probe.games[is_ages(game) ? UI_GAME_AGES : UI_GAME_SEASONS].files[file_arg].valid;
    }
  }
  if (state_arg >= 0) {
    gs.start_file = state_arg == SLOT_AUTO ? LAUNCH_RESUME : LAUNCH_SLOTS;
    gs.start_slot = state_arg;
  }
  if (latest && !latest_start(&gs)) { oracles_close_window(win, window_size); SDL_Quit(); return 1; }
  // The spec wants settings rows a mod asked for to exist "from the launcher", before any game
  // has been chosen, so a player can configure a mod before playing -- but mods_init takes a
  // `seasons` bool, and the launcher does not commit to a game until LAUNCH_PLAY. Resolved by
  // scanning game-agnostically here, defaulting to Seasons (true): a mod declared for either game,
  // or for Seasons only, gets its rows now; an Ages-only mod's rows do not appear until Ages is
  // actually played, since nothing short of running the scan twice (once per game) could do
  // better, and mods_setting_* is already documented session-only (Task 9) in the same spirit.
  // run_game() below re-inits with the real `seasons` the moment a game actually starts, which is
  // also what makes a mod's on_frame/oracles.rd see the correct game rather than this default.
  char mods_dir[1200];
  snprintf(mods_dir, sizeof mods_dir, "%smods", cache);
  int status = 0;
  // Started without being told what to: the start page. --continue goes on with the run or the saves that were played last
  // instead, and so do the timed runs of the tests.
  bool stopped = false, start_page = !launcher && (menu || (!go_on && !max_frames));
  if (start_page) mods_folder(mods_dir);
  if (!direct && !launcher && !start_page && both_cached(cache)) {
    if (last_run_load(cache, &run_request.run)) run_request.pending = true;
    else {
      start_latest(&gs, game, sizeof game);
      direct = true;
    }
  }
  for (;;) {
    bool fresh = false;
    if (!direct && !run_request.pending && start_page && !stopped) {
      mods_init(mods_dir, true);
      if (!run_start(win, ren, tex, cache) || start.choice == START_QUIT) break;
      if (start.choice == START_FILES) {
        left_home = false;
        if (!run_launcher(win, ren, tex, cache, game, &gs.start_file, &gs.open_file, &gs.start_slot)) { if (left_home) continue; break; }
        if (!run_request.pending && gs.run) { gs.run = NULL; rando_stop(); last_run_store(cache, false); }
      } else if (!run_request.pending) {                        // the usual saves: on with them, or a new file
        run_request.run = (RandoRun){.mode = RANDO_OFF};
        run_request.pending = true;
        fresh = start.choice == START_NEW;
      }
    } else if (!direct && !run_request.pending) {
      stopped = false;
      mods_init(mods_dir, true);
      if (!run_launcher(win, ren, tex, cache, game, &gs.start_file, &gs.open_file, &gs.start_slot)) break;
      if (!run_request.pending && gs.run) { gs.run = NULL; rando_stop(); last_run_store(cache, false); }       // the launcher's files are the usual ones
    }
    direct = false;
    if (run_request.pending) {
      if (fresh) backup_previous(cache);        // the new file goes among these
      gs.run = run_begin(cache, run_dir, sizeof run_dir) ? run_dir : NULL;
      start_latest(&gs, game, sizeof game);
      if (fresh) {
        gs.start_file = LAUNCH_TITLE;
        gs.fresh = true;
        if (cached(cache, rom_id(cache, !setup.start))) snprintf(game, sizeof game, "%s", rom_id(cache, !setup.start));
      }
    }
    GameEnd end = run_game(win, ren, tex, &gs);
    if (end == GAME_CHANGE_RUN) continue;
    if (sync_cfg.code[0] && !gs.run && end != GAME_FAILED && end != GAME_STOPPED && !max_frames) {
      sync_wait(20000);
      SyncResult earlier;
      sync_poll(&earlier);
      sync_start(&sync_cfg, cache, both_worlds ? SYNC_ALL_GAMES : game);
    }
    if (end == GAME_STOPPED) {
      if (max_frames) { status = 1; break; }
      if (!run_error(win, ren, tex)) break;
      stopped = true;                   // to the launcher this time, where the error log is
    }
    if (end == GAME_FAILED) { status = 1; break; }
    if (end == GAME_QUIT || max_frames) break;
    gs.start_file = LAUNCH_TITLE;
    gs.open_file = false;
    gs.fresh = false;
  }
  router_quit();
  net_close();
  ra_shutdown();
  if (!sync_wait(20000)) fprintf(stderr, "sync still running at exit\n");
  mods_shutdown();
#ifndef __ANDROID__
  desktop_companion_close();
#endif
  oracles_close_window(win, window_size);
  // Restart (after Portable changed, or on the AppImage an update replaced): the quit above saved
  // everything; the new run opens the other folder, or is the new version
  if (update_restart) argv[0] = (char *)update_appimage();
  if (update_restart && update_test()) fprintf(stderr, "restart %s\n", argv[0]);
  else if ((restart_tapped || update_restart) && !SDL_CreateProcess((const char *const *)argv, false)) fprintf(stderr, "could not restart: %s\n", SDL_GetError());
  log_end();
  SDL_Quit();
  return status;
}
