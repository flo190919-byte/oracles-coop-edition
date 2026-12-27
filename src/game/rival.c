#include "game/rival.h"
#include "game/coop.h"
#include "game/game.h"
#include "game/heroes.h"
#include "game/loadout.h"
#include "game/texts.h"
#include "hooks/hooks.h"
#include <string.h>

enum { ENABLED, ID, SUBID, STATE = 4, SUBSTATE, COUNTER1, COUNTER2, DIRECTION, Y = 0x0b, X = 0x0d, Z = 0x0f, VISIBLE = 0x1a, COLLISION_TYPE = 0x24, COLLISION_MODE, RADIUS_Y, RADIUS_X, DAMAGE, HEALTH, VAR2A, INVINCIBLE, KNOCK_ANGLE, KNOCK_COUNTER, FORM2 = 0x31, FORM3 };
enum { VERAN = 0x02, ONOX = 0x02, GANON = 0x04, PART_BALL = 0x47, INTERAC_EXPLOSION = 0x56, ITEM_SWORD = 0x05, ITEM_BIGGORON = 0x0c };
enum { NO_HEALTH = 3, JUST_HIT, KNOCKED };      // what enemyStandardUpdate says
enum { SND_CLINK = 0x50, SND_THROW = 0x51, SND_JUMP = 0x53, SND_CHARGE = 0x4f, SND_SPIN = 0x6b, SND_SLASH = 0x74, SND_ARROW = 0xcb, SND_BOSS_DEAD = 0x67, STOP_MUSIC = 0xf0 };
enum { PIX = 256, REACH = 14, HEALTH_LEAST = 44, HEALTH_MOST = 64 };
enum { STAND = 0x54, STEP = 0x80, WIND_UP = 0xac, SWING = 0xb0, THRUST = 0xb4, CARRY = 0x5c, CARRY_STEP = 0xdc, LIFT = 0xe0, HOP = 0xe4, KNEEL = 0x04 };      // of Link's pictures, one for each side but the last

typedef enum { WALK, SLASH, CHARGE, SPIN, REST, BOW, LIFT_BOMB, DODGE, KNOCKED_BACK, DEFEATED } Act;
typedef struct { bool on; int y, x, vy, vx, z, vz, t; } Thrown;
static struct {
  const GB *gb;
  bool on, seen, fights;                // seen: the game's object would be visible
  uint8_t page, group, room;
  int y, x, z, dir, step;               // y, x: in 1/256 pixels
  Act act;
  int t, wait, side, shots, flash, whole, last;
  bool struck, noticed;
  Thrown arrow, bomb;
  uint32_t dice;
} R;
static RivalLook look, before;

static uint8_t *object(GB *gb, uint8_t page) { return &gb->wram[1][(page & 15) << 8]; }
#define ENEMY(page) (object(gb, page) + 0x80)
static int roll(int n) { R.dice = R.dice * 1664525u + 1013904223u; return (int)((R.dice >> 16) % (unsigned)n); }
static int size(int v) { return v < 0 ? -v : v; }

static void call(GB *gb, uint16_t routine) {
  uint16_t back = SYM(updateEnemies);
  uint8_t d = D;
  push_effect(gb, back);
  asm_call(gb, routine, back);
  D = d;
}

// --- words ------------------------------------------------------------------------------------------

// By wActiveLanguage: English, French, German, Italian, Spanish. A line holds 16 letters.
static const char *const words[2][5] = {
  {"The Hero of Time\nstands in your\nway!",
   "Le Héros du\nTemps se dresse\ndevant toi !",
   "Der Held der\nZeit stellt sich\ndir entgegen!",
   "L'Eroe del Tempo\nti sbarra la\nstrada!",
   "¡El Héroe del\nTiempo se\nenfrenta a ti!"},
  {"The hero sinks\nto his knees...\nThis time the\nvictory is\nyours!",
   "Le héros tombe\nà genoux...\nCette fois, la\nvictoire est à\ntoi !",
   "Der Held sinkt\nauf die Knie...\nDiesmal gehört\nder Sieg dir!",
   "L'eroe cade in\nginocchio...\nStavolta la\nvittoria è tua!",
   "El héroe cae de\nrodillas...\n¡Esta vez la\nvictoria es\ntuya!"}};
enum { ONOX_SPEAKS = 0x501c, ONOX_LINKED = 0x5020, ONOX_ENDS = 0x501f, VERAN_SPEAKS = 0x5614, VERAN_LINKED = 0x5615, VERAN_ENDS = 0x5616, GANON_SPEAKS = 0x2f0d, GANON_ENDS = 0x2f0e };
static void speak(GB *gb, bool his) {
  static const struct { uint16_t text; uint8_t seasons, ends; } t[] = {{ONOX_SPEAKS, 1, 0}, {ONOX_LINKED, 1, 0}, {ONOX_ENDS, 1, 1}, {VERAN_SPEAKS, 0, 0}, {VERAN_LINKED, 0, 1}, {VERAN_ENDS, 0, 1}, {GANON_SPEAKS, 2, 0}, {GANON_ENDS, 2, 1}};
  int language = W8(wActiveLanguage) < 5 ? W8(wActiveLanguage) : 0;
  for (size_t i = 0; i < sizeof t / sizeof *t; i++) {
    if (t[i].seasons != 2 && t[i].seasons != (game_seasons ? 1 : 0)) continue;
    if (his) texts_put(gb, t[i].text, words[t[i].ends][language]); else texts_drop(gb, t[i].text);
  }
}

// --- the player's Link ------------------------------------------------------------------------------

static uint8_t *player(GB *gb) { return object(gb, 0xd0); }
// Angles are the game's: 32 to the round, 0 up, 8 right.
static int sine(int angle) { static const int16_t t[32] = {0, 50, 98, 142, 181, 213, 237, 251, 256, 251, 237, 213, 181, 142, 98, 50, 0, -50, -98, -142, -181, -213, -237, -251, -256, -251, -237, -213, -181, -142, -98, -50}; return t[angle & 31]; }
static int away(int dy, int dx) {
  int best = 0, most = -0x40000000;
  for (int a = 0; a < 32; a++) { int along = dx * sine(a) - dy * sine(a + 8); if (along > most) { most = along; best = a; } }
  return best;
}
static int side_of(int dy, int dx) { return size(dy) > size(dx) ? (dy > 0 ? 2 : 0) : dx > 0 ? 1 : 3; }
static bool near(GB *gb, int y, int x, int reach) {
  const uint8_t *p = player(gb);
  return size(p[Y] - y) <= reach && size(p[X] - x) <= reach && (int8_t)p[Z] > -12;
}
// eighths of a heart; the rings and the difficulty come in when the game takes it off
static bool hurt(GB *gb, int eighths, int from_y, int from_x) {
  uint8_t *p = player(gb);
  call(gb, SYM(checkLinkVulnerable));
  if (!(F & FC)) return false;
  p[COLLISION_MODE] = (uint8_t)-eighths;        // damageToApply
  p[VAR2A] |= 0x80;
  p[INVINCIBLE] = 0x22;
  p[KNOCK_ANGLE] = (uint8_t)away(p[Y] - from_y, p[X] - from_x);
  p[KNOCK_COUNTER] = 0x0f;
  return true;
}
static bool shielded(GB *gb, int from_y, int from_x) {
  const uint8_t *p = player(gb);
  return W8(wUsingShield) && (p[DIRECTION] & 3) == side_of(from_y - p[Y], from_x - p[X]);
}

// --- what he does -----------------------------------------------------------------------------------

static bool free_at(GB *gb, int y, int x) {
  for (int k = 0; k < 4; k++) {
    int cy = (y >> 8) + (k & 1 ? 6 : -2), cx = (x >> 8) + (k & 2 ? 6 : -6);
    if (cy < 8 || cx < 8 || cy >= 0xb0 || cx >= 0xf0 || mem_rd(gb, (uint16_t)(wRoomCollisions + (cy & 0xf0) + (cx >> 4)))) return false;
  }
  return true;
}
static void go(GB *gb, int dy, int dx) {
  bool stuck = !free_at(gb, R.y, R.x);          // where the game has put him
  if (stuck || free_at(gb, R.y + dy, R.x)) R.y += dy;
  if (stuck || free_at(gb, R.y, R.x + dx)) R.x += dx;
}
static void head(GB *gb, int angle, int speed) { go(gb, -sine(angle + 8) * speed / 256, sine(angle) * speed / 256); }
static void start(Act act) { R.act = act; R.t = 0; R.struck = false; }

static bool weak(const uint8_t *o) { return o[HEALTH] * 2 <= R.whole; }
static bool swings(GB *gb) { const uint8_t *w = object(gb, 0xd6); return w[ENABLED] && (w[ID] == ITEM_SWORD || w[ID] == ITEM_BIGGORON); }

static void decide(GB *gb, uint8_t *o, int dy, int dx) {
  int far = size(dy) > size(dx) ? size(dy) : size(dx), luck = roll(100);
  bool line = size(dy) < 9 || size(dx) < 9;
  R.dir = side_of(dy, dx);
  R.wait = (weak(o) ? 26 : 44) + roll(30);
  if (far < 34) { if (luck < 30) { start(CHARGE); coop_sound(gb, SND_CHARGE); } else R.side = -R.side; }
  else if (line && luck < 60) { start(BOW); R.shots = weak(o) ? 3 : 1; }
  else if (luck < 45 && !R.bomb.on) start(LIFT_BOMB);
  else R.side = roll(2) ? 1 : -1;
}

static void walk(GB *gb, uint8_t *o, int dy, int dx) {
  int far = size(dy) > size(dx) ? size(dy) : size(dx), near_by = size(dy) < size(dx) ? size(dy) : size(dx);
  R.dir = side_of(dy, dx);
  if (!swings(gb)) R.noticed = false;
  else if (!R.noticed && far < 36) {
    R.noticed = true;
    if (roll(100) < (weak(o) ? 45 : 30)) { start(DODGE); coop_sound(gb, SND_JUMP); return; }
  }
  if (far < 20 && near_by < 10) { if (R.t > (weak(o) ? 8 : 16)) { start(SLASH); return; } }
  else {
    int speed = weak(o) ? 320 : 256;            // Link walks 256 a frame
    head(gb, (away(dy, dx) + (far > 44 ? R.side * 4 : 0)) & 31, speed);
    R.step++;
  }
  if (--R.wait <= 0) decide(gb, o, dy, dx);
}

static int blade_at(void) {             // where his sword points, in 32nds
  if (R.act == SLASH) return R.dir * 8 + (R.t < 6 ? 8 : R.t < 16 ? 8 - (R.t - 5) * 4 / 5 : 0);
  if (R.act == CHARGE) return R.dir * 8;
  return R.dir * 8 + R.t * 32 / 12;     // round in 12 frames
}
static void blade_pos(int angle, int reach, int *y, int *x) {
  *y = (R.y >> 8) + R.z + ((-sine(angle + 8) * reach + 128) >> 8);
  *x = (R.x >> 8) + ((sine(angle) * reach + 128) >> 8);
}
static void cut(GB *gb, int eighths, int reach) {
  int y, x, hy = R.y >> 8, hx = R.x >> 8;
  blade_pos(blade_at(), REACH, &y, &x);
  if (R.struck || !(R.act == SPIN ? near(gb, hy, hx, reach) : near(gb, y, x, reach))) return;
  if (R.act != SPIN && shielded(gb, hy, hx)) { R.struck = true; coop_sound(gb, SND_CLINK); start(REST); R.wait = 24; return; }
  if (hurt(gb, eighths, hy, hx)) R.struck = true;
}

static void act(GB *gb, uint8_t *o) {
  const uint8_t *p = player(gb);
  int dy = p[Y] - (R.y >> 8), dx = p[X] - (R.x >> 8);
  R.t++;
  if (W8(wLinkDeathTrigger)) { if (R.act != WALK) start(WALK); return; }
  switch (R.act) {
    case WALK: walk(gb, o, dy, dx); break;
    case SLASH:
      if (R.t == 6) coop_sound(gb, SND_SLASH);
      if (R.t >= 6 && R.t < 18) cut(gb, 8, 11);
      if (R.act == SLASH && R.t >= 26) { start(WALK); if (R.wait < 12) R.wait = 12; }
      break;
    case CHARGE:                        // comes on with the blade before him
      if (R.t % 3) head(gb, away(dy, dx), 200);
      R.step += R.t % 2;
      if (R.t % 16 == 0) R.dir = side_of(dy, dx);
      if (R.t >= (weak(o) ? 34 : 48)) { start(SPIN); coop_sound(gb, SND_SPIN); }
      break;
    case SPIN:
      cut(gb, 12, 22);
      if (R.t >= 24) { start(REST); R.wait = weak(o) ? 26 : 40; }
      break;
    case REST: if (R.t >= R.wait) { start(WALK); R.wait = 30; } break;
    case BOW:
      if (R.t == 1) R.dir = side_of(dy, dx);
      if (R.t == 20 && !R.arrow.on) {
        static const int8_t way[4][2] = {{-1, 0}, {0, 1}, {1, 0}, {0, -1}};
        R.arrow = (Thrown){.on = true, .y = R.y + way[R.dir][0] * 8 * PIX, .x = R.x + way[R.dir][1] * 8 * PIX, .vy = way[R.dir][0] * 5 * PIX / 2, .vx = way[R.dir][1] * 5 * PIX / 2, .t = R.dir};
        coop_sound(gb, SND_ARROW);
      }
      if (R.t >= 32) { if (--R.shots > 0) { start(BOW); R.t = 4; R.dir = side_of(dy, dx); } else { start(WALK); R.wait = 40; } }
      break;
    case LIFT_BOMB:
      R.dir = side_of(dy, dx);
      if (R.t == 30) {
        int in = 30;
        R.bomb = (Thrown){.on = true, .y = R.y, .x = R.x, .vy = dy * PIX / in, .vx = dx * PIX / in, .z = -14 * PIX, .vz = -3 * PIX / 2};
        coop_sound(gb, SND_THROW);
      }
      if (R.t >= 42) { start(WALK); R.wait = 40; }
      break;
    case DODGE:                         // a hop back
      head(gb, (away(dy, dx) + 16) & 31, 2 * PIX);
      R.z = -(R.t * (18 - R.t)) / 8;
      if (R.t >= 18) { R.z = 0; start(WALK); if (R.wait > 14) R.wait = 14; }
      break;
    default: start(WALK);
  }
}

static void explode(GB *gb, int y, int x) {
  call(gb, SYM(getFreeInteractionSlot));
  if (!(F & FZ)) return;
  uint8_t *i = object(gb, H) + 0x40;    // it makes the noise, too
  i[ID] = INTERAC_EXPLOSION;
  i[Y] = (uint8_t)y;
  i[X] = (uint8_t)x;
}
static bool wall(GB *gb, int y, int x) { return y < 0 || x < 0 || y >= 0xb0 || x >= 0xf0 || mem_rd(gb, (uint16_t)(wRoomCollisions + (y & 0xf0) + (x >> 4))) == 0x0f; }
static void missiles(GB *gb) {
  Thrown *a = &R.arrow, *b = &R.bomb;
  if (a->on) {
    a->y += a->vy; a->x += a->vx;
    int y = a->y >> 8, x = a->x >> 8;
    if (wall(gb, y, x)) a->on = false;
    else if (near(gb, y, x, 7)) {
      if (shielded(gb, y - a->vy / 16, x - a->vx / 16)) { coop_sound(gb, SND_CLINK); a->on = false; }
      else if (hurt(gb, 6, y - a->vy / 16, x - a->vx / 16)) a->on = false;
    }
  }
  if (b->on) {
    b->t++;
    if (b->z < 0 || b->vz < 0) {
      if (!wall(gb, (b->y + b->vy) >> 8, b->x >> 8)) b->y += b->vy;
      if (!wall(gb, b->y >> 8, (b->x + b->vx) >> 8)) b->x += b->vx;
      b->z += b->vz;
      b->vz += 32;
      if (b->z >= 0) { b->z = 0; b->vz = b->vz > 200 ? -b->vz / 3 : 0; b->vy /= 3; b->vx /= 3; }
    }
    if (b->t == 72) { explode(gb, b->y >> 8, b->x >> 8); b->on = false; R.last = 14; }
  }
  if (R.last > 0) {                     // the fire of the bomb that was
    R.last--;
    if (near(gb, b->y >> 8, b->x >> 8, 18) && hurt(gb, 8, b->y >> 8, b->x >> 8)) R.last = 0;
  }
}

// --- in the game's object ---------------------------------------------------------------------------

static bool boss(const uint8_t *o) { return o[ENABLED] && ((o[ID] == (game_seasons ? ONOX : VERAN) && !o[SUBID]) || o[ID] == GANON); }
static bool ours(int hero) { return hero >= HERO_SHADOW && hero <= HERO_TWINROVA; }

static bool ending(GB *gb, const uint8_t *o) {  // its last scene, which is the game's
  (void)gb;
  return o[ID] == GANON ? o[STATE] >= 0x0e : game_seasons ? false : o[STATE] >= 0x0a;
}
static bool fighting(const uint8_t *o) { return o[ID] == GANON ? o[STATE] >= 7 && o[STATE] < 0x0e : game_seasons ? o[STATE] >= 0x0a : o[STATE] >= 2 && o[STATE] < 0x0a; }

static void hide_ball(GB *gb, bool away_with_it) {      // Onox' ball and chain
  for (int i = 0; i < 16; i++) {
    uint8_t *q = object(gb, (uint8_t)i) + 0xc0;
    if (!q[ENABLED] || q[ID] != PART_BALL) continue;
    q[VISIBLE] &= 0x7f;
    q[COLLISION_TYPE] &= 0x7f;
    if (away_with_it) memset(q, 0, 0x40);
  }
}

static void begin(GB *gb, uint8_t *o) {
  R.fights = true;
  W8(wMenuDisabled) = W8(wDisabledObjects) = W8(wDisableLinkCollisionsAndMenu) = 0;
  start(WALK);
  R.y = o[Y] * PIX;
  R.x = o[X] * PIX;
  R.wait = 60;
  R.side = 1;
  R.dice ^= (uint32_t)W8(wFrameCounter) * 2654435761u + 1;
  if (game_seasons && o[ID] == ONOX) hide_ball(gb, true);
}

// Onox would fall into his other form here. There is none of Link: what follows his fall comes at once (transitionToDragonOnox).
static void seasons_end(GB *gb, uint8_t *o) {
  enum { ONOX_ROOM = 0x91, ALWAYS_SPRING = 0x30, DIN_DESCENDS = 0x09 };
  R.t++;
  if (R.t == 1) {
    o[COLLISION_TYPE] = 0;
    W8(wDisableLinkCollisionsAndMenu) = 1;
    W8(wMenuDisabled) = 1;
    coop_sound(gb, STOP_MUSIC);
    coop_sound(gb, SND_BOSS_DEAD);
  } else if (R.t == 90) {
    B = ONOX_ENDS >> 8; C = ONOX_ENDS & 0xff;
    call(gb, SYM(showText));
  } else if (R.t == 120) call(gb, SYM(fadeoutToWhite));
  else if (R.t >= 122 && !W8(wPaletteThread_mode)) {
    gb->wram[0][(wGroup5RoomFlags & 0xfff) + ONOX_ROOM] |= 0x80;
    A = ALWAYS_SPRING;
    call(gb, SYM(setGlobalFlag));
    call(gb, SYM(clearScreenVariablesAndWramBank1));
    W8(wCutsceneTrigger) = DIN_DESCENDS;
    speak(gb, false);
    R.on = false;
  }
}

static void fight(GB *gb, uint8_t *o) {
  enum { MINIBOSS_AGES = 0x44, MINIBOSS_SEASONS = 0x43, BY_EVERYTHING = 0x81 };
  if (!R.fights) begin(gb, o);
  if (R.act == DEFEATED) { seasons_end(gb, o); return; }
  o[STATE] = o[ID] == GANON ? 8 : game_seasons ? 0x0a : 9;      // of those in which it is alive
  o[COLLISION_TYPE] |= BY_EVERYTHING;
  o[COLLISION_TYPE] &= BY_EVERYTHING;
  o[COLLISION_MODE] = game_seasons ? MINIBOSS_SEASONS : MINIBOSS_AGES;
  o[RADIUS_Y] = o[RADIUS_X] = 6;
  o[DAMAGE] = (uint8_t)-4;
  call(gb, SYM(enemyStandardUpdate));
  int status = C;
  if (status == NO_HEALTH) {
    if (game_seasons && (W8(wLinkDeathTrigger) || !W8(wLinkHealth))) return;      // both fell at once: Link's own end goes before, and the fight begins anew
    R.arrow.on = R.bomb.on = false;
    R.z = 0;
    start(DEFEATED);
    o[Y] = (uint8_t)(R.y >> 8);
    o[X] = (uint8_t)(R.x >> 8);
    if (game_seasons && o[ID] == ONOX) seasons_end(gb, o);
    else { D = R.page; H8(hActiveObject) = R.page; call(gb, SYM(updateEnemy)); if (!ending(gb, o)) { R.act = WALK; } }     // Ganon falls only when Link can be hurt: next time
    return;
  }
  if (status == JUST_HIT || status == KNOCKED || o[KNOCK_COUNTER]) {
    if (R.act != KNOCKED_BACK && R.act != SPIN && o[KNOCK_COUNTER]) {
      start(KNOCKED_BACK);
      R.z = 0;
      if (o[INVINCIBLE] && !(o[INVINCIBLE] & 0x80)) o[INVINCIBLE] = 48;       // no beating him without a pause
    }
    if (o[KNOCK_COUNTER]) head(gb, o[KNOCK_ANGLE] & 31, 2 * PIX);
    if (R.act == SPIN) act(gb, o);
  } else if (status == 0 || status == 1) {
    if (R.act == KNOCKED_BACK) {
      int luck = roll(100);
      start(luck < 40 && near(gb, R.y >> 8, R.x >> 8, 34) ? SLASH : luck < 65 ? DODGE : WALK);  // he strikes back
      R.dir = side_of(player(gb)[Y] - (R.y >> 8), player(gb)[X] - (R.x >> 8));
      if (R.wait < 10) R.wait = 10;
    }
    act(gb, o);
  }
  missiles(gb);
  o[Y] = (uint8_t)(R.y >> 8);
  o[X] = (uint8_t)(R.x >> 8);
  o[Z] = 0;
  o[VISIBLE] &= 0x7f;
}

// All its forms in one, from the first moment the others of a shared fight hear of it.
static void strengthen(uint8_t *o) {
  if (R.whole || !o[STATE] || !o[HEALTH] || ending(NULL, o)) return;
  int all = o[ID] == VERAN && !game_seasons ? o[HEALTH] + o[FORM2] + o[FORM3] : o[HEALTH];
  o[HEALTH] = (uint8_t)(R.whole = all < HEALTH_LEAST ? HEALTH_LEAST : all > HEALTH_MOST ? HEALTH_MOST : all);
}

void rival_clear(void) { memset(&R, 0, sizeof R); look = before = (RivalLook){0}; }

bool rival_enemy(GB *gb) {
  uint8_t page = D, *o = ENEMY(page);
  if (!boss(o)) return false;
  if (R.on && (R.gb != gb || R.page != page || R.group != W8(wActiveGroup) || R.room != W8(wActiveRoom))) { if (R.gb == gb) speak(gb, false); R.on = false; }
  if (!R.on) {
    if (!ours(hero_chosen()) || ending(gb, o)) return false;
    int whole = R.gb == gb ? R.whole : 0;
    rival_clear();
    R.whole = whole;
    R.on = true;
    R.gb = gb;
    R.page = page;
    R.group = W8(wActiveGroup);
    R.room = W8(wActiveRoom);
    R.seen = o[VISIBLE] & 0x80;
    speak(gb, true);
  }
  if (fighting(o)) { fight(gb, o); return true; }
  // the game's own scene before and after, with him in its place
  o[VISIBLE] = (uint8_t)((o[VISIBLE] & 0x7f) | (R.seen ? 0x80 : 0));
  call(gb, SYM(updateEnemy));
  if (R.fights && o[ENABLED]) o[COLLISION_TYPE] = 0;                // beaten is beaten
  strengthen(o);
  R.seen = o[VISIBLE] & 0x80;
  bool shell = o[ID] == GANON && o[STATE] < 5;  // what he rises from
  if (!shell) o[VISIBLE] &= 0x7f;
  if (game_seasons && o[ID] == ONOX) hide_ball(gb, false);
  if (!R.fights) { R.step += o[Y] * PIX != R.y; R.y = o[Y] * PIX; R.x = o[X] * PIX; R.dir = 2; }
  if (!o[ENABLED]) { speak(gb, false); R.on = false; }
  return true;
}

// --- to be drawn ------------------------------------------------------------------------------------

static void thing(int what, int turn, bool behind, int y, int x) {
  if (look.things < RIVAL_THINGS) { look.thing[look.things].what = (uint8_t)what; look.thing[look.things].turn = (uint8_t)(turn & 7); look.thing[look.things].behind = behind; look.thing[look.things].y = (int16_t)y; look.thing[look.things++].x = (int16_t)x; }
}

const RivalLook *rival_look(GB *gb) {
  before = look;
  look = (RivalLook){0};
  if (!R.on) {
    uint8_t *o = NULL;
    for (int i = 0; i < 16 && !o && ours(hero_chosen()); i++) if (boss(ENEMY(i))) o = ENEMY(i);
    if (!o || R.gb != gb) R.whole = 0;
    R.gb = gb;
    if (o) strengthen(o);
  }
  if (!R.on || R.gb != gb || !loadout_file_running(gb) || W8(wOpenedMenuType) || R.group != W8(wActiveGroup) || R.room != W8(wActiveRoom)) { if (before.on && !R.on) before.on = false; return &before; }
  const uint8_t *o = ENEMY(R.page);
  if (!boss(o)) { R.on = false; speak(gb, false); return &before; }
  bool ends = ending(gb, o) || R.act == DEFEATED;
  int y = R.y >> 8, x = R.x >> 8, step = R.step >> 3 & 1;
  look.on = true;
  look.y = y + R.z;
  look.x = x;
  look.link = R.fights ? !ends || (o[ID] == GANON ? R.seen : R.act != DEFEATED || !game_seasons || R.t < 30 || R.t / 2 & 1 || R.t > 90) : R.seen && !(o[ID] == GANON && o[STATE] < 5);
  look.flashes = o[INVINCIBLE] && !(o[INVINCIBLE] & 0x80) && W8(wFrameCounter) & 4;
  int base = step ? STEP : STAND;
  if (ends) { look.frame = KNEEL; return &before; }
  switch (R.fights ? R.act : WALK) {
    case SLASH: base = R.t < 6 ? WIND_UP : R.t < 18 ? SWING : THRUST; break;
    case CHARGE: base = step ? THRUST : SWING; break;
    case SPIN: base = SWING; break;
    case BOW: base = THRUST; break;
    case LIFT_BOMB: base = R.t < 8 ? LIFT : R.t < 30 ? CARRY : SWING; break;
    case DODGE: base = HOP; break;
    default: break;
  }
  int dir = R.dir;
  if (R.act == SPIN) dir = blade_at() >> 3 & 3;
  look.frame = (uint8_t)(base + dir);
  if (R.z < 0) thing(RIVAL_SHADOW, 0, true, y + 6, x);
  if (R.act == SLASH || R.act == CHARGE || R.act == SPIN) {
    int by, bx, angle = blade_at();
    blade_pos(angle, REACH - (R.act == CHARGE ? 2 : 0), &by, &bx);
    if (R.act != CHARGE || R.t & 2 || R.t < 16) thing(RIVAL_SWORD, (angle + 2) >> 2, (angle & 31) < 6 || (angle & 31) > 26, by, bx);
  }
  if (R.act == BOW && R.t < 28) { int by, bx; blade_pos(R.dir * 8, 9, &by, &bx); thing(RIVAL_BOW, R.dir * 2, R.dir == 0, by, bx); }
  if (R.act == LIFT_BOMB && R.t >= 8 && R.t < 30) thing(RIVAL_BOMB, 0, false, y - 14, x);
  if (R.arrow.on) thing(RIVAL_ARROW, R.arrow.t * 2, false, R.arrow.y >> 8, R.arrow.x >> 8);
  if (R.bomb.on) {
    if (R.bomb.z < -PIX) thing(RIVAL_SHADOW, 0, true, (R.bomb.y >> 8) + 4, R.bomb.x >> 8);
    thing(R.bomb.t > 44 && R.bomb.t & 4 ? RIVAL_BLAZING : RIVAL_BOMB, 0, R.bomb.y < R.y, (R.bomb.y + R.bomb.z) >> 8, R.bomb.x >> 8);
  }
  return &before;
}
