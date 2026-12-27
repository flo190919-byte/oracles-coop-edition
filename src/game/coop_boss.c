#include "game/coop_boss.h"
#include "game/game.h"
#include <stdio.h>
#include <string.h>

// An event: E_BOSS, world, group, room, id, subid, how often it has got up again, then what each player has taken off it (2 bytes,
// WHOLE is the boss), whether an answer is wanted, and which of those alike. The sums only ever grow, so an event that comes late or twice changes nothing.
enum { WHOLE = 0x7000, BOSSES = 10, QUEUE = 64, COLLISIONS = 0x24, HEALTH = 0x29, INVINCIBLE = 0x2b, UNHURT = 0x7f, YOUNG = 4, SND_BOSS_DAMAGE = 0x63, FLASH = 0x18 };
enum { FIRST_BOSS = 0x70, LAST_BOSS = 0x7f, SMOG = 0x7c, LAST_FINAL_BOSS = 0x07 };

BossBar gBossBar, gOwnBossBar;

typedef struct {
  uint8_t age;                  // frames it is here, up to YOUNG
  bool used, seen, scaled;      // scaled: somebody else was here, so what the game takes off is only a part of it
  uint8_t id, subid, nth, phase, health, most, blow;   // health: what we left in the object; blow: the hardest one that did not end it
  uint16_t took[NET_PLAYERS + 1];
  int shown;                    // what was left the last time
  uint16_t told;                // of our own
} Boss;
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

static bool tell(const Boss *b, const PlayerState *l, bool ask) {
  uint8_t e[NET_EVENT_BYTES] = {E_BOSS, l->seasons, l->group, l->room, b->id, b->subid, b->phase};
  for (int p = 1; p <= NET_PLAYERS; p++) { e[5 + p * 2] = (uint8_t)b->took[p]; e[6 + p * 2] = (uint8_t)(b->took[p] >> 8); }
  e[13] = ask;
  e[14] = b->nth;
  return net_send_event(e);
}

// Gohma's claw and Veran the spider hold Link, and some have a scene first in which he stands still. Were it to fall then by another's blow, nobody
// would let go of him again: it stands until it has. (YOUNG: such a scene begins only with its second frame.)
static bool holds_link(GB *gb) { enum { LINK_GRABBED = 0x0d }; return gb->wram[1][(w1Link_enabled & 0xfff) + 4] == LINK_GRABBED || W8(wDisabledObjects); }

static int left_of(const Boss *b) {
  int left = WHOLE;
  for (int p = 1; p <= NET_PLAYERS; p++) left -= b->took[p];
  return left < 0 ? 0 : left;
}

static Boss *boss_for(uint8_t id, uint8_t subid, uint8_t nth, bool make) {
  Boss *free = NULL;
  for (int i = 0; i < BOSSES; i++) {
    if (bosses[i].used && bosses[i].id == id && bosses[i].subid == subid && bosses[i].nth == nth) return &bosses[i];
    if (!bosses[i].used && !free) free = &bosses[i];
  }
  if (!make || !free) return NULL;
  *free = (Boss){.used = true, .id = id, .subid = subid, .nth = nth, .shown = WHOLE};
  return free;
}

static void take_events(GB *gb, const PlayerState *l) {
  int kept = 0;
  for (int i = 0; i < queued; i++) {
    const uint8_t *e = queue[i].e;
    if (e[1] != l->seasons || e[2] != l->group || e[3] != l->room || !is_boss(e[4])) continue;
    Boss *b = boss_for(e[4], e[5], e[14], true);
    if (!b || e[6] < b->phase) continue;
    if (e[6] > b->phase) {              // over there it has got up again already
      if (b->seen && b->most) { if (kept != i) queue[kept] = queue[i]; kept++; continue; }           // here it will, and then this counts
      b->phase = e[6];
      memset(b->took, 0, sizeof b->took);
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
  for (int i = 0; i < BOSSES; i++) bosses[i].seen = false;
  for (int i = 0; i < 16; i++) {
    uint8_t *o = &gb->wram[1][i << 8 | 0x80];
    if (!o[0] || !is_boss(o[1])) continue;
    uint8_t nth = 0;
    for (int k = 0; k < i; k++) { const uint8_t *q = &gb->wram[1][k << 8 | 0x80]; nth += q[0] && q[1] == o[1] && q[2] == o[2]; }
    if (o[HEALTH] == UNHURT) continue;
    if (!o[4] || !o[HEALTH]) {
      Boss *b = boss_for(o[1], o[2], nth, false);
      // it was struck down here before the others' share counted for anything: it still stands while something is left
      if (!b || !b->most || !b->scaled || !o[4] || o[HEALTH]) continue;
    }
    Boss *b = boss_for(o[1], o[2], nth, true);
    if (!b) continue;
    b->seen = true;
    if (b->age < YOUNG) b->age++;
    uint8_t now = o[HEALTH];
    int was = b->shown;
    if (!b->most) {                     // the first we see of it
      b->most = b->health = now;
      if (others) tell(b, l, true);
    } else if (now > b->health) {       // it gets up with new health
      if (now > b->most || left_of(b) == 0) { b->phase++; memset(b->took, 0, sizeof b->took); b->told = 0; }
      b->most = b->health = now;
    }
    if (others) b->scaled = true;
    if (now < b->health) {
      int off = b->health - now;
      if (now && off > b->blow) b->blow = (uint8_t)off;
      if (!now && off < b->blow) off = b->blow;                 // more than there was left
      int hit = (int)((float)off * WHOLE / (float)b->most / coop_boss_scale(players) + 0.5f);
      int most = WHOLE - b->took[gPlayer ? gPlayer : 1];
      b->took[gPlayer ? gPlayer : 1] += (uint16_t)(hit > most ? most : hit);
    }
    int rest = left_of(b);
    b->shown = rest;
    if (b->scaled) {
      uint8_t want = (uint8_t)((rest * b->most + WHOLE - 1) / WHOLE);
      if (rest && rest < WHOLE / 512) want = 0;                 // what rounding leaves
      if (!want && now && (b->age < YOUNG || holds_link(gb))) want = 1;
      if (want < now && !o[INVINCIBLE]) o[INVINCIBLE] = FLASH;  // another's blow
      if (want != now) o[HEALTH] = want;
      if (want && !now) o[COLLISIONS] |= 0x80;                  // it was dead already for the game
      if (!want) o[COLLISIONS] &= 0x7f;
      b->health = want;
    } else b->health = now;
    if (was != rest) fprintf(stderr, "multiplayer: boss %02x: %d %% left, %d of us\n", b->id, rest * 100 / WHOLE, players);
    uint16_t mine = b->took[gPlayer ? gPlayer : 1];
    if (others && (mine != b->told || came) && tell(b, l, false)) b->told = mine;
    whole += WHOLE;
    left += rest;
  }
  if (whole && others) {
    gBossBar = (BossBar){.shown = true, .left = (float)left / (float)whole, .players = players};
    snprintf(gBossBar.what, sizeof gBossBar.what, "%s", players > 2 ? "x2,5" : "x1,75");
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
