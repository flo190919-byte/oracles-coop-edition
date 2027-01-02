#include "game/coop_boss.h"
#include "game/game.h"
#include <stdio.h>
#include <string.h>

// An event: E_BOSS, world, group, room, id, subid, how often it has got up again, then what each player has taken off it (2 bytes,
// WHOLE is the boss), whether an answer is wanted, and which of those alike. The sums only ever grow, so an event that comes late or twice changes nothing.
enum { WHOLE = 0x7000, BOSSES = 16, QUEUE = 64, COLLISIONS = 0x24, HEALTH = 0x29, INVINCIBLE = 0x2b, UNHURT = 0x7f, YOUNG = 4, SND_BOSS_DAMAGE = 0x63, FLASH = 8, STATE = 4, SUBSTATE = 5, COUNTER1 = 6, MODE = 0x25, SPEED_Z = 0x14, VAR32 = 0x32, VAR34 = 0x34, VAR35 = 0x35 };
enum { FIRST_BOSS = 0x70, LAST_BOSS = 0x7f, SMOG = 0x7c, LAST_FINAL_BOSS = 0x07, MERGED_TWINROVA = 0x01, TWINROVA = 0x03, VIRE = 0x75 };
enum { VERAN = 0x02, RAMROCK_ARMS = 0x05, RAMROCK = 0x07, PUMPKIN_HEAD = 0x78, HEAD_THWOMP = 0x79, OCTOGON = 0x7d };         // Ages
enum { GENERAL_ONOX = 0x02, DRAGON_ONOX = 0x05, GLEEOK = 0x06, AQUAMENTUS = 0x78, GOHMA = 0x7b, MANHANDLA = 0x7d };                          // Seasons

BossBar gBossBar, gOwnBossBar;

typedef struct {
  uint8_t age;                  // frames it is here, up to YOUNG
  bool used, seen, scaled;      // scaled: somebody else was here, so what the game takes off is only a part of it
  bool done, absent;            // done: it has nothing left, and what the game makes of that is its own; absent: its object is gone or is something else now
  uint8_t slot;                 // its object, NOWHERE: only others have told of it
  uint8_t id, form, nth, phase, health, most, blow;    // health: what we left in the object; blow: the hardest one that did not end it
  uint16_t took[NET_PLAYERS + 1];
  int shown;                    // what was left the last time
  uint16_t told;                // of our own
} Boss;
enum { NOWHERE = 0xff };
static Boss bosses[BOSSES];
static uint32_t here;           // world, group and room
static uint32_t with;           // the others in it
static struct { uint8_t e[NET_EVENT_BYTES]; int from; } queue[QUEUE];
static int queued;

float coop_boss_scale(int players) { return players >= 3 ? 2.5f : players == 2 ? 1.75f : 1; }

void coop_boss_clear(void) { memset(bosses, 0, sizeof bosses); queued = 0; here = with = 0; gBossBar = (BossBar){0}; }

void coop_boss_event(const uint8_t e[NET_EVENT_BYTES], int from) {
  if (queued == QUEUE || from < 1 || from > NET_PLAYERS) return;
  memcpy(queue[queued].e, e, NET_EVENT_BYTES);
  queue[queued++].from = from;
}

bool coop_boss_in_room(GB *gb) {
  for (int i = 0; i < 16; i++) {
    const uint8_t *o = &gb->wram[1][i << 8 | 0x80];
    if (o[0] && ((o[1] >= FIRST_BOSS && o[1] <= LAST_BOSS) || (o[1] && o[1] <= LAST_FINAL_BOSS))) return true;
  }
  return false;
}

// Not Smog of Ages: it comes apart and together again by a puzzle of its own, and has no health to speak of.
static bool is_boss(uint8_t id) { return (id >= FIRST_BOSS && id <= LAST_BOSS && (game_seasons || id != SMOG)) || (id && id <= LAST_FINAL_BOSS); }

// What of a boss does not count as its life: its arms and claws, all of Aquamentus but his head, the bats Vire turns into, Octogon's shell, and
// Manhandla's body, which the game heals with every blow.
static bool only_a_part(uint8_t id, uint8_t subid) {
  if (id == VIRE) return subid != 0;
  if (game_seasons) return (id == DRAGON_ONOX && subid != 1) || (id == AQUAMENTUS && subid != 3) || (id == MANHANDLA && subid == 1);
  return id == RAMROCK_ARMS || (id == OCTOGON && subid == 2);
}

// The part whose end is the end of them all: the others are the game's own then, or they would fight on without it.
static bool all_over(uint8_t id) {
  static const uint8_t vital[2][8][2] = {{{0x73, 1}, {0x74, 0}, {0x76, 0}, {PUMPKIN_HEAD, 2}}, {{GLEEOK, 1}, {0x71, 0}, {AQUAMENTUS, 3}, {GOHMA, 1}, {0x7c, 2}}};
  for (int i = 0; i < 8; i++) {
    const uint8_t *v = vital[game_seasons ? 1 : 0][i];
    if (v[0] != id) continue;
    for (int k = 0; k < BOSSES; k++) if (bosses[k].used && bosses[k].done && bosses[k].id == id && bosses[k].form == v[1]) return true;
  }
  return false;
}

// The subid tells one boss from another, but with these it is only the form he has just now: Twinrova of fire and of ice, General Onox
// before and after he gets angry, Ramrock with every move, Veran as a spider or as a bee, which each player's game chooses for itself.
static uint8_t form_of(uint8_t id, uint8_t subid) {
  if (id == MERGED_TWINROVA || (!game_seasons && id == RAMROCK)) return 0;
  if (id == (game_seasons ? GENERAL_ONOX : VERAN)) return game_seasons ? subid == 2 ? 2 : 0 : subid != 0;
  return subid;
}

// Two have a count of their own instead of health. Merged Twinrova's health is only what stuns her, and comes back every time; she falls with the
// fifth seed that hits her then. Ramrock goes through four phases, each until he has been hit three times. While the fight is shared the count is held
// where it can not run out, and each step it makes is a blow.
enum { SEEDS = 5, HELD = 0x40, PHASES = 4, BLOWS = 3, FIRST_PHASE = 9, SEED_PHASE = 2 };
static bool counts(uint8_t id) { return id == MERGED_TWINROVA || (!game_seasons && id == RAMROCK); }

static bool tell(const Boss *b, const PlayerState *l, bool ask) {
  uint8_t e[NET_EVENT_BYTES] = {E_BOSS, l->seasons, l->group, l->room, b->id, b->form, b->phase};
  for (int p = 1; p <= NET_PLAYERS; p++) { e[5 + p * 2] = (uint8_t)b->took[p]; e[6 + p * 2] = (uint8_t)(b->took[p] >> 8); }
  e[13] = ask;
  e[14] = b->nth;
  return net_send_event(e);
}

// Gohma's claw and Veran the spider hold Link, and some have a scene first in which he stands still. Were it to fall then by another's blow, nobody
// would let go of him again: it stands until it has. (YOUNG: such a scene begins only with its second frame.)
static bool holds_link(GB *gb) { enum { LINK_GRABBED = 0x0d }; return gb->wram[1][(w1Link_enabled & 0xfff) + 4] == LINK_GRABBED || W8(wDisabledObjects); }

static int me(void) { return gPlayer ? gPlayer : 1; }
static int left_of(const Boss *b) {
  int left = WHOLE;
  for (int p = 1; p <= NET_PLAYERS; p++) left -= b->took[p];
  return left < 0 ? 0 : left;
}
static int share(int off, int most, int players) { return (int)((float)off * WHOLE / (float)most / coop_boss_scale(players) + 0.5f); }
static void take(Boss *b, int hit) {
  int most = WHOLE - b->took[me()];
  b->took[me()] += (uint16_t)(hit > most ? most : hit);
}
static void new_phase(Boss *b, uint8_t phase) {
  b->phase = phase;
  memset(b->took, 0, sizeof b->took);
  b->told = 0;
  b->done = false;
}

static Boss *find(uint8_t id, uint8_t form, uint8_t nth, bool make) {
  Boss *free = NULL;
  for (int i = 0; i < BOSSES; i++) {
    if (bosses[i].used && bosses[i].id == id && bosses[i].form == form && bosses[i].nth == nth) return &bosses[i];
    if (!bosses[i].used && !free) free = &bosses[i];
  }
  if (!make || !free) return NULL;
  *free = (Boss){.used = true, .id = id, .form = form, .nth = nth, .shown = WHOLE, .slot = NOWHERE};
  return free;
}
// Of several alike each stays the one it is, also when one before it has fallen.
static Boss *boss_in(uint8_t slot, uint8_t id, uint8_t form, bool make) {
  for (int i = 0; i < BOSSES; i++) if (bosses[i].used && bosses[i].slot == slot && bosses[i].id == id && bosses[i].form == form) return &bosses[i];
  if (!make) return NULL;
  for (int n = 0; n < BOSSES; n++) {
    Boss *b = find(id, form, (uint8_t)n, true);
    if (!b) return NULL;
    if (b->slot == NOWHERE || b->absent) { b->slot = slot; return b; }
  }
  return NULL;
}

static void take_events(GB *gb, const PlayerState *l) {
  int kept = 0;
  for (int i = 0; i < queued; i++) {
    const uint8_t *e = queue[i].e;
    if (e[1] != l->seasons || e[2] != l->group || e[3] != l->room || !is_boss(e[4])) continue;
    Boss *b = find(e[4], e[5], e[14], true);
    if (!b || e[6] < b->phase) continue;
    if (e[6] > b->phase) {              // over there it has got up again already
      if (b->seen && b->most && !counts(b->id)) { if (kept != i) queue[kept] = queue[i]; kept++; continue; }           // here it will, and then this counts
      new_phase(b, e[6]);
    }
    int before = left_of(b);
    for (int p = 1; p <= NET_PLAYERS; p++) {
      uint16_t v = (uint16_t)(e[5 + p * 2] | e[6 + p * 2] << 8);
      if (v > WHOLE) v = WHOLE;
      if (v > b->took[p]) b->took[p] = v;
    }
    b->scaled = true;
    if (b->seen && left_of(b) < before) coop_sound(gb, SND_BOSS_DAMAGE);
    if (e[13] && b->seen) tell(b, l, false);
  }
  queued = kept;
}

// Whether what has fallen is up again, rather than doing what the game has it do when it falls: that sets its health, too.
static bool up_again(const Boss *b, const uint8_t *o) {
  enum { HARMLESS = 0x04 };
  if (b->absent) return true;
  if (game_seasons) return b->id == GLEEOK && b->form >= 2 && o[MODE] != HARMLESS;            // a head that has found back to its neck
  return b->id == PUMPKIN_HEAD && b->form == 1;
}

// It falls by another's blow. Some do it only if their own code has seen the last one.
static void fall(GB *gb, const Boss *b, uint8_t *o) {
  enum { STOP_MUSIC = 0xf0, BY_A_SEED = 0x40, RED_FACE = 0x10, DEAD_FACE = 0xff, TWINROVA_FALLS = 216, OCTOGON_BELOW = 0x2d, OCTOGON_ABOVE = 0x36 };
  o[HEALTH] = 0;
  o[COLLISIONS] &= 0x7f;
  if (b->id == TWINROVA) o[VAR32] |= BY_A_SEED;
  if (b->id == MERGED_TWINROVA) {
    o[VAR34] = 0;
    o[SUBSTATE] = 0;
    o[COUNTER1] = TWINROVA_FALLS;
    coop_sound(gb, STOP_MUSIC);
  }
  if (game_seasons) return;
  if (b->id == OCTOGON) {               // both rooms of his
    gb->wram[0][(wGroup5RoomFlags & 0xfff) + OCTOGON_BELOW] |= 0x80;
    gb->wram[0][(wGroup5RoomFlags & 0xfff) + OCTOGON_ABOVE] |= 0x80;
  }
  if (b->id == HEAD_THWOMP) {           // he drops to the ground first, and no longer blocks the way
    o[HEALTH] = DEAD_FACE;
    o[STATE] = RED_FACE;
    o[SUBSTATE] = 1;
    o[COUNTER1] = 0xff;
    o[SPEED_Z] = o[SPEED_Z + 1] = 0;
    for (int i = 0; i < 6; i++) gb->wram[0][(wRoomCollisions & 0xfff) + 0x46 + i / 3 * 0x10 + i % 3] = 0;
  }
}

// One with a count of its own. False: there is nothing to it just now.
static bool step_count(GB *gb, Boss *b, uint8_t *o, int players) {
  bool twinrova = b->id == MERGED_TWINROVA;
  uint8_t *count = &o[twinrova ? VAR34 : VAR35];
  if (!twinrova) {
    if (o[STATE] < FIRST_PHASE || o[STATE] >= FIRST_PHASE + PHASES || !o[HEALTH]) return false;
    if (o[STATE] - FIRST_PHASE > b->phase) { new_phase(b, (uint8_t)(o[STATE] - FIRST_PHASE)); b->health = *count; }
  }
  int at = twinrova ? b->phase : o[STATE] - FIRST_PHASE;
  bool behind = at < b->phase;          // the others are through with this one
  if (b->done && !behind) return true;
  if (!b->most) { b->most = twinrova ? SEEDS : BLOWS; b->health = *count; }
  int off = twinrova ? b->health - *count : *count - b->health;
  if (off > 0 && !behind) take(b, share(off, b->most, players));
  b->health = *count;
  int rest = behind ? 0 : left_of(b);
  if (rest < WHOLE / 512) rest = 0;
  if (!b->scaled) { b->done = twinrova ? !*count : *count >= BLOWS; return true; }
  if (rest) { b->health = *count = twinrova ? HELD : 0; return true; }
  if (holds_link(gb)) return true;
  if (twinrova) {
    enum { SWAPS_ROOM = 0x0a };
    if (o[STATE] <= SWAPS_ROOM || W8(wPaletteThread_mode)) return true;
    fall(gb, b, o);
  } else if (at == SEED_PHASE) {                                // the game waits for one more seed there
    if (o[SUBSTATE] < 2) return true;                           // and counts none before that
    o[2] = 0x10;
    o[STATE]++;
    o[SUBSTATE] = 0;
    *count = 0;
  } else b->health = *count = BLOWS;
  if (!behind) b->done = true;
  return true;
}

static void step_health(GB *gb, Boss *b, uint8_t *o, int players) {
  uint8_t now = o[HEALTH];
  // Head Thwomp marks with 0xff that he is dead; and what the game fells along with another part has not been hit
  bool fell_by_itself = (!game_seasons && b->id == HEAD_THWOMP && now == 0xff) || (!now && b->health && !o[INVINCIBLE]);
  if (b->done) {
    if (!now || !up_again(b, o)) return;
    new_phase(b, (uint8_t)(b->phase + 1));
    b->most = b->health = now;
  }
  if (!b->most || now > b->health) {
    if (!fell_by_itself && now > b->most) b->most = now;
    if (!fell_by_itself) b->health = now;
  }
  if (fell_by_itself) take(b, WHOLE);
  else if (now < b->health) {
    int off = b->health - now;
    if (now && off > b->blow) b->blow = (uint8_t)off;
    if (!now && off < b->blow) off = b->blow;                   // more than there was left
    take(b, share(off, b->most, players));
  }
  b->health = now;
  if (fell_by_itself || (!b->scaled && !now)) { b->done = true; take(b, WHOLE); return; }
  if (!b->scaled) return;
  int rest = left_of(b), want = (rest * b->most + WHOLE - 1) / WHOLE;
  if (rest < WHOLE / 512) want = 0;                             // what rounding leaves
  // The game must not see it fall before its time: some do so at once.
  if (want && want <= b->blow && b->blow < b->most && share(b->blow, b->most, players) < rest - WHOLE / 512) want = b->blow + 1;
  if (!want && (b->age < YOUNG || holds_link(gb))) want = 1;
  if (!want) { fall(gb, b, o); b->health = o[HEALTH]; b->done = true; return; }
  if (want < now && !o[INVINCIBLE]) o[INVINCIBLE] = FLASH;      // another's blow; short, or ours would not count for as long
  if (!now) o[COLLISIONS] |= 0x80;                              // it was dead already for the game
  b->health = o[HEALTH] = (uint8_t)want;
}

void coop_boss_frame(GB *gb, const PlayerState *l, bool on) {
  gBossBar.shown = false;
  if (!on || !l->in_game) { if (here || queued) coop_boss_clear(); return; }
  uint32_t room = 0x80000000u | (uint32_t)l->seasons << 16 | (uint32_t)l->group << 8 | l->room, others = 0;
  if (room != here) { int n = queued; coop_boss_clear(); queued = n; here = room; }
  int players = 1;
  for (int p = 1; p <= NET_PLAYERS; p++) if (coop_together(l, p)) { players++; others |= 1u << p; }
  bool came = (others & ~with) != 0;
  with = others;
  take_events(gb, l);
  int whole = 0, left = 0;
  uint8_t alive = 0;
  for (int i = 0; i < BOSSES; i++) {
    Boss *b = &bosses[i];
    b->seen = false;
    if (!b->used || b->slot == NOWHERE) continue;
    const uint8_t *o = &gb->wram[1][b->slot << 8 | 0x80];
    if (!o[0] || o[1] != b->id || form_of(o[1], o[2]) != b->form) b->absent = true;
  }
  bool claw = false;                    // Gohma's: the body's own life begins without it, whatever it had before
  for (int i = 0; i < 16 && game_seasons; i++) { const uint8_t *o = &gb->wram[1][i << 8 | 0x80]; claw |= o[0] && o[1] == GOHMA && o[2] == 3 && o[HEALTH]; }
  for (int i = 0; i < 16; i++) {
    uint8_t *o = &gb->wram[1][i << 8 | 0x80];
    if (!o[0] || !is_boss(o[1]) || only_a_part(o[1], o[2])) continue;
    uint8_t form = form_of(o[1], o[2]);
    bool count = counts(o[1]);
    if (!count) {
      enum { GOHMAS_OWN = 10 };
      if (o[HEALTH] == UNHURT) continue;
      if (game_seasons && o[1] == GOHMA && o[2] == 1 && (claw || o[HEALTH] > GOHMAS_OWN)) continue;
      if (!game_seasons && o[1] == VERAN && form && o[STATE] <= 1) continue;                    // on the way into that form she still has the turtle's
    }
    if (!o[STATE] || (!o[HEALTH] && !count)) {
      Boss *b = boss_in((uint8_t)i, o[1], form, false);
      // it was struck down here before the others' share counted for anything: it still stands while something is left
      if (!b || !b->most || !o[STATE] || b->absent) continue;
    }
    Boss *b = boss_in((uint8_t)i, o[1], form, true);
    if (!b || (!b->done && all_over(o[1]))) continue;
    b->seen = true;
    if (b->age < YOUNG) b->age++;
    if (others) b->scaled = true;
    bool first = !b->most;
    int was = b->shown;
    if (count) { if (!step_count(gb, b, o, players)) continue; }
    else step_health(gb, b, o, players);
    b->absent = false;
    if (first && others) tell(b, l, true);
    int rest = b->shown = b->done ? 0 : left_of(b);
    if (was != rest) fprintf(stderr, "multiplayer: boss %02x: %d %% left, %d of us\n", b->id, rest * 100 / WHOLE, players);
    uint16_t mine = b->took[me()];
    if (others && (mine != b->told || came) && tell(b, l, false)) b->told = mine;
    bool phases = count && b->id != MERGED_TWINROVA;            // Ramrock's four are one bar
    if (b->done && !phases) continue;
    alive = b->id;
    whole += WHOLE;
    left += phases ? ((PHASES - 1 - b->phase) * WHOLE + rest) / PHASES : rest;
  }
  // Of one with several parts those that have fallen are empty. Veran's other forms are not parts of her.
  for (int i = 0; i < BOSSES; i++) if (whole && bosses[i].used && bosses[i].done && bosses[i].id == alive && !counts(alive) && (game_seasons || alive != VERAN)) whole += WHOLE;
  if (whole && others) {
    gBossBar = (BossBar){.shown = true, .left = (float)left / (float)whole, .players = players};
    snprintf(gBossBar.what, sizeof gBossBar.what, "%s", players > 2 ? "x2,5" : "x1,75");
  }
}

// The dragon's claws turn blades away, but a seed or a beast can wear them down, and the game has no end for them: it jumps into nothing
// when their health runs out. So it never does.
void boss_parts_hold(GB *gb) {
  enum { LEFT_CLAW = 4, RIGHT_CLAW, LOW = 0x20, WHOLE_CLAW = 0x30 };
  for (int i = 0; i < 16 && game_seasons; i++) {
    uint8_t *o = &gb->wram[1][i << 8 | 0x80];
    if (o[0] && o[1] == DRAGON_ONOX && (o[2] == LEFT_CLAW || o[2] == RIGHT_CLAW) && o[STATE] && o[HEALTH] < LOW) o[HEALTH] = WHOLE_CLAW;
  }
}

// --- a bar for one's own fight ----------------------------------------------------------------------

// One for each form an enemy object has taken: what it began with stays known while it goes about in another one.
typedef struct { uint8_t slot, id, subid, most, health; bool used, lives; } Form;

void own_boss_bar_frame(GB *gb, uint32_t room, bool on) {
  enum { FORMS = 24, FORGET = 120 };
  static Form form[FORMS];
  static uint32_t where;
  static int gone;
  gOwnBossBar.shown = false;
  if (!on) return;
  if (room != where) { memset(form, 0, sizeof form); where = room; }
  for (int k = 0; k < FORMS; k++) form[k].lives = false;
  uint16_t slots = 0;                   // with something alive in them
  for (int i = 0; i < 16; i++) {
    const uint8_t *o = &gb->wram[1][i << 8 | 0x80];
    if (!o[0] || !is_boss(o[1]) || !o[4] || o[HEALTH] == UNHURT) continue;
    Form *f = NULL, *was = NULL, *free = NULL;
    for (int k = 0; k < FORMS; k++) {
      Form *q = &form[k];
      if (!q->used) { if (!free) free = q; continue; }
      if (q->slot != i || q->id != o[1]) continue;
      if (q->subid == o[2]) f = q; else if (q->health == o[HEALTH]) was = q;
    }
    if (!f) {
      if (!o[HEALTH] || !free) continue;
      f = free;
      *f = (Form){.used = true, .slot = (uint8_t)i, .id = o[1], .subid = o[2], .most = was ? was->most : 0};         // General Onox goes on with what he had
      if (was) was->used = false;
    }
    f->health = o[HEALTH];
    if (f->health > f->most) f->most = f->health;
    f->lives = true;
    if (f->health) slots |= (uint16_t)(1u << i);
  }
  int most = 0, left = 0;
  for (int k = 0; k < FORMS; k++) {
    Form *f = &form[k];
    if (!f->used || !(f->lives || (!f->health && !(slots >> f->slot & 1)))) continue;     // one of several that fell counts as empty
    most += f->most;
    left += f->health;
  }
  if (!slots) { if (++gone > FORGET) memset(form, 0, sizeof form); return; }
  gone = 0;
  gOwnBossBar = (BossBar){.shown = left > 0 && most > 0, .left = (float)left / (float)(most ? most : 1), .players = 0};
}
