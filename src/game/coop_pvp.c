#include "game/coop_pvp.h"
#include "game/coop_carry.h"
#include "game/coop_share.h"
#include "game/game.h"
#include "game/loadout.h"
#include "game/rush.h"
#include <stdio.h>
#include <string.h>

// Events: E_PVP, what, whom (or whose), then
//   SWITCH: on
//   HIT: kind, damage in eighths of a heart, y, x it comes from, group, room, seasons
//   DROPS: number, group, room, seasons, y, x, fives, ones, and for each rupee where it comes to lie: 4 bits each for y and x, in steps of 4 pixels
//   CLAIM: number, which one         TAKEN: number, which one, by whom
//   BEATEN: how many rupees
enum { SWITCH, HIT, DROPS, CLAIM, TAKEN, BEATEN };
enum { HURTS, STUNS, BLOWS };
enum { LINK_NORMAL = 1, LINK_COLLAPSED = 0x14, STATE = 0x04, DIRECTION = 0x08, YH = 0x0b, XH = 0x0d, ZH = 0x0f, COUNTER1 = 0x06, COLLISION_TYPE = 0x24, DAMAGE_TO_APPLY = 0x25, RADIUS_Y = 0x26, RADIUS_X = 0x27,
       VAR2A = 0x2a, INVINCIBLE = 0x2b, KNOCKBACK_ANGLE = 0x2c, KNOCKBACK = 0x2d };
enum { SND_CLINK = 0x50, SND_DAMAGE_LINK = 0x5f, SND_RUPEE = 0x61, SND_LINK_FALL = 0x65 };
enum { ITEMS = 10, FIRST_ITEM = 6, BODY = 6, AGAIN_MS = 600, PENDING_MS = 400, STUN_FRAMES = 90, SAFE_MS = 1200, HARD = 8, KO_MS = 1500 };
enum { DROPS_MAX = 6, PIECES = 9, DROP_MS = 15000, BLINK_MS = 3000, RISE_FRAMES = 20, OWNER_WAITS = 1200, CLAIM_AGAIN = 1500, REACH = 10, QUEUE = 24, RUPEES_MAX = 999 };

static bool chosen, told_us, calm_due;       // calm_due: switched off since the last frame
static struct { uint8_t e[NET_EVENT_BYTES]; int from; } queue[QUEUE];
static int queued;
static struct { uint8_t id; uint64_t until[NET_PLAYERS + 1]; } struck[ITEMS];  // what each of our items has hit already
static struct { bool any; uint8_t kind, damage, y, x; int from; uint64_t until; } pending;
static struct { bool on; int frames; uint64_t safe_until; } stun;
static struct { int from, lost; uint8_t damage, angle; uint64_t until; } last_blow;         // lost: rupees, by this one
typedef struct {
  bool used;
  uint8_t owner, number, group, room, y, x, to_y[PIECES], to_x[PIECES], value[PIECES], slot[PIECES];
  bool seasons, gone[PIECES];
  int n, frames;
  uint64_t since, asked[PIECES];
} Drop;
static Drop drops[DROPS_MAX];
static char message[96];
static uint32_t dice = 1;

static unsigned roll(unsigned n) { dice = dice * 1103515245u + 12345u; return (dice >> 16) % n; }
static uint8_t *link(GB *gb) { return &gb->wram[1][w1Link_enabled & 0xfff]; }

// Off counts from this moment: what has struck and is not felt yet is forgotten, and the next frame undoes the rest (calm).
void coop_pvp_set(bool on) {
  if (chosen && !on) {
    int n = 0;
    for (int i = 0; i < queued; i++) if (queue[i].e[1] != HIT) queue[n++] = queue[i];
    queued = n;
    pending.any = false;
    calm_due = true;
  }
  chosen = on;
}
bool coop_pvp_chosen(void) { return chosen; }
bool coop_pvp_on(void) { return chosen && !rush_on(); }
void coop_pvp_stop(void) {
  memset(struck, 0, sizeof struck);
  memset(drops, 0, sizeof drops);
  memset(&pending, 0, sizeof pending);
  memset(&last_blow, 0, sizeof last_blow);
  stun.on = calm_due = false;
  queued = 0;
}

bool coop_pvp_net(bool host, bool guest, bool came) {
  enum { ONCE_MORE = 300 };             // ticks: said again now and then, for one whose line was down for a moment
  static int told = -1, since;
  if (!host) told = -1;
  if (!guest) told_us = false;
  if (host && (came || told != chosen || ++since > ONCE_MORE)) {
    since = 0;
    uint8_t e[NET_EVENT_BYTES] = {E_PVP, SWITCH, 0, chosen};
    if (!coop_anyone() || net_send_event(e)) told = chosen; else told = -1;
  }
  bool news = guest && told_us;
  told_us = false;
  return news;
}

static void granted(uint8_t number, int i, int who);
void coop_pvp_event(const uint8_t e[NET_EVENT_BYTES], int from) {
  if (from < 1 || from > NET_PLAYERS) return;
  if (e[1] == SWITCH) {
    if (from != 1 || gPlayer == 1) return;
    told_us |= chosen != (e[3] != 0);
    coop_pvp_set(e[3] != 0);
    return;
  }
  if (e[1] == HIT && (e[2] != gPlayer || !chosen)) return;
  if (e[1] == CLAIM) { if (e[2] == gPlayer) granted(e[3], e[4], from); return; }
  if (queued == QUEUE) return;
  memcpy(queue[queued].e, e, NET_EVENT_BYTES);
  queue[queued++].from = from;
}

uint8_t coop_pvp_joy(uint8_t joy) { return stun.on ? 0 : joy; }

const char *coop_pvp_message(bool german) {
  (void)german;
  static char out[sizeof message];
  if (!message[0]) return NULL;
  memcpy(out, message, sizeof out);
  message[0] = 0;
  return out;
}
static bool german(GB *gb) { return W8(wActiveLanguage) == 2; }

// --- striking ---------------------------------------------------------------------------------------

// What an item object does to a player it touches now. False: nothing.
static bool effect_of(GB *gb, const uint8_t *o, uint8_t *kind, uint8_t *damage) {
  enum { L1_SWORD = 4, L2_SWORD, L3_SWORD, BIGGORON, SPIN, SWORD_HELD, FIST, EXPERT_PUNCH, BEAM = 0x19 };
  enum { PUNCH = 0x02, BOMB, CANE, SWORD, BOOMERANG, BIGGORON_SWORD = 0x0c, BOMBCHU, FOOLS_ORE = 0x1e, EMBER = 0x20, SCENT, GALE = 0x23, MYSTERY, SWORD_BEAM = 0x27, EXPLODING = 0xff };
  static const uint8_t blade[] = {4, 4, 6, 8};
  uint8_t type = o[COLLISION_TYPE] & 0x7f;
  *kind = HURTS;
  *damage = 0;
  if (!o[0] || !o[STATE]) return false;
  if (o[1] == GALE) { *kind = BLOWS; return true; }
  if (!(o[COLLISION_TYPE] & 0x80)) return false;
  switch (o[1]) {
  case SWORD: *damage = blade[W8(wSwordLevel) & 3]; if (type == SPIN) *damage *= 2; else if (type == SWORD_HELD) *damage = 4; return true;
  case BIGGORON_SWORD: *damage = type == SPIN ? 16 : 12; return true;
  case PUNCH: *damage = type == EXPERT_PUNCH ? 6 : 2; return true;
  case FOOLS_ORE: *damage = 12; return true;
  case SWORD_BEAM: case CANE: case EMBER: *damage = 4; return true;
  case BOMB: case BOMBCHU: *damage = HARD; return o[STATE] == EXPLODING;
  case BOOMERANG: case SCENT: case MYSTERY: *kind = STUNS; return true;
  }
  return false;
}

static void strike(GB *gb, const PlayerState *l, uint64_t now) {
  enum { BOOMERANG = 0x06, FIRST_SEED = 0x20, LAST_SEED = 0x24, WIND = 4, HIGH = 14 };
  for (int i = 0; i < ITEMS; i++) {
    uint8_t *o = &gb->wram[1][(FIRST_ITEM + i) << 8], kind, damage;
    if (!o[0] || o[1] != struck[i].id) { memset(&struck[i], 0, sizeof struck[i]); struck[i].id = o[0] ? o[1] : 0; }
    if (!effect_of(gb, o, &kind, &damage)) continue;
    int ry = o[RADIUS_Y], rx = o[RADIUS_X];
    if (kind == BLOWS && ry < WIND) ry = rx = WIND;
    if (!ry && !rx) continue;
    for (int p = 1; p <= NET_PLAYERS; p++) {
      if (!coop_together(l, p) || gRemote[p].now.crossing || !gRemote[p].now.link.visible || now < struck[i].until[p]) continue;
      int y, x, z = gRemote[p].now.link.z - (int8_t)o[ZH];
      coop_remote_position(p, now, &y, &x);
      y = (y >> 8) - o[YH]; x = (x >> 8) - o[XH];
      if (y >= ry + BODY || y <= -ry - BODY || x >= rx + BODY || x <= -rx - BODY || z > HIGH || z < -HIGH) continue;
      bool own = o[1] < BOOMERANG || o[1] == 0x0c;            // in his hand: it comes from him, not from the blade
      if (o[1] == 0x03) own = false;
      uint8_t e[NET_EVENT_BYTES] = {E_PVP, HIT, (uint8_t)p, kind, damage, own ? l->link.y : o[YH], own ? l->link.x : o[XH], l->group, l->room, l->seasons};
      if (!net_send_event(e)) continue;
      struck[i].until[p] = now + AGAIN_MS;
      if (o[STATE] == 1 && (o[1] == BOOMERANG || (o[1] >= FIRST_SEED && o[1] <= LAST_SEED))) o[VAR2A] = 0x80;        // it has hit something: back it comes, or it goes off
      fprintf(stderr, "multiplayer: item %02x hits player %d\n", o[1], p);
    }
  }
}

// --- being hit --------------------------------------------------------------------------------------

// The direction from there to here, 0 up and then clockwise to 31
static uint8_t angle_from(int dy, int dx) {
  static const uint8_t in_eighth[] = {0, 1, 2, 2, 3, 4};       // by the slope, up to 45 degrees
  int ay = dy < 0 ? -dy : dy, ax = dx < 0 ? -dx : dx, small = ay < ax ? ay : ax, large = ay < ax ? ax : ay;
  if (!large) return 16;
  int a = in_eighth[small * 5 / large];
  if (ax > ay) a = 8 - a;                                      // from upwards to the side
  if (dy > 0) a = 16 - a;
  if (dx < 0) a = 32 - a;
  return (uint8_t)(a & 31);
}

static bool out_of_play(GB *gb, const PlayerState *l) {
  return !l->in_game || l->crossing || W8(wLinkDeathTrigger) || W8(wDisabledObjects) || W8(wInShop) || W8(wTextIsActive) || !loadout_can_give(gb);
}

static void lose_rupees(GB *gb, const PlayerState *l, int most, int least) {
  int have = coop_rupees(gb), n = least + (int)roll((unsigned)(most - least + 1));
  if (n > have) n = have;
  if (n < 1) return;
  Drop *d = NULL;
  for (int i = 0; i < DROPS_MAX; i++) if (!drops[i].used) { d = &drops[i]; break; }
  if (!d) return;
  static uint8_t number;
  int fives = n / 5, ones = n % 5;
  if (fives + ones > PIECES) { fives = PIECES - ones; n = fives * 5 + ones; }           // 30 are six, 29 are nine
  uint8_t e[NET_EVENT_BYTES] = {E_PVP, DROPS, (uint8_t)gPlayer, ++number, l->group, l->room, l->seasons, l->link.y, l->link.x, (uint8_t)(fives << 4 | ones)};
  static const int8_t round_[16][2] = {{-4, 0}, {-3, 2}, {-3, 3}, {-2, 3}, {0, 4}, {2, 3}, {3, 3}, {3, 2}, {4, 0}, {3, -2}, {3, -3}, {2, -3}, {0, -4}, {-2, -3}, {-3, -3}, {-3, -2}};
  int at = (int)roll(16), step = 16 / (fives + ones);
  for (int i = 0; i < fives + ones; i++) {
    int best_y = 0, best_x = 0;
    for (int far_ = 4 + (int)roll(3); far_ > 0 && !best_y && !best_x; far_--) for (int turn = 0; turn < 4 && !best_y && !best_x; turn++) {
      const int8_t *r = round_[(at + i * step + turn) & 15];
      int dy = r[0] * far_ / 4, dx = r[1] * far_ / 4;
      if (coop_can_stand(gb, l->link.y + dy * 4, l->link.x + dx * 4) && coop_can_pass(gb, l->link.y + dy * 2, l->link.x + dx * 2)) { best_y = dy; best_x = dx; }
    }
    e[10 + i] = (uint8_t)((best_y + 8) << 4 | (best_x + 8));
  }
  if (!net_send_event(e)) return;
  coop_set_rupees(gb, coop_rupees(gb) - n);
  fprintf(stderr, "multiplayer: loses %d rupees\n", n);
  memcpy(queue[queued < QUEUE ? queued : QUEUE - 1].e, e, NET_EVENT_BYTES);             // and for ourselves the same way
  queue[queued < QUEUE ? queued : QUEUE - 1].from = gPlayer;
  if (queued < QUEUE) queued++;
}

static void be_hit(GB *gb, const PlayerState *l, uint64_t now) {
  uint8_t *o = link(gb);
  if (!pending.any) return;
  if (now > pending.until || !coop_pvp_on()) { pending.any = false; return; }
  if (stun.on && pending.kind != STUNS && o[STATE] == LINK_COLLAPSED) { o[COUNTER1] = 0; return; }      // a blow wakes him, and counts when he is up
  if (stun.on || out_of_play(gb, l) || o[STATE] != LINK_NORMAL || l->riding || coop_carry_busy()) return;
  pending.any = false;
  if (o[INVINCIBLE]) return;
  uint8_t angle = angle_from(l->link.y - pending.y, l->link.x - pending.x);
  if (W8(wUsingShield) && pending.damage < HARD && pending.kind != BLOWS && (((angle + 20) >> 3) & 3) == (o[DIRECTION] & 3)) { coop_sound(gb, SND_CLINK); return; }
  fprintf(stderr, "multiplayer: hit by player %d, kind %d, damage %d\n", pending.from, pending.kind, pending.damage);
  if (pending.kind == BLOWS) { coop_carry_blow(gb, l, (angle + 2) >> 2 & 7); return; }
  if (pending.kind == STUNS) {
    if (now < stun.safe_until || W8(wLinkInAir) || W8(wLinkSwimmingState) || W8(wLinkGrabState)) return;
    stun.on = true;
    W8(wcc50) = 0;                      // lying down
    W8(wLinkForceState) = LINK_COLLAPSED;
    coop_sound(gb, SND_LINK_FALL);
    return;
  }
  bool hard = pending.damage >= HARD;
  o[DAMAGE_TO_APPLY] = (uint8_t)-pending.damage;
  o[INVINCIBLE] = hard ? 0x2a : 0x22;
  o[KNOCKBACK_ANGLE] = angle;
  o[KNOCKBACK] = hard ? 0x15 : 0x0f;
  o[VAR2A] = 0x80;
  coop_sound(gb, SND_DAMAGE_LINK);
  last_blow.from = pending.from;
  last_blow.until = now + KO_MS;
  last_blow.damage = o[DAMAGE_TO_APPLY];
  last_blow.angle = angle;
  last_blow.lost = coop_rupees(gb);
  if (hard) lose_rupees(gb, l, 10, 1);
  last_blow.lost -= coop_rupees(gb);
}

static void stunned(GB *gb, uint64_t now) {
  uint8_t *o = link(gb);
  if (!stun.on) { stun.frames = 0; return; }
  stun.frames++;
  if (o[STATE] == LINK_COLLAPSED) {
    if (stun.frames > STUN_FRAMES) o[COUNTER1] = 0; else if (o[COUNTER1] > STUN_FRAMES) o[COUNTER1] = STUN_FRAMES;
    return;
  }
  if (stun.frames < 4 && W8(wLinkForceState) == LINK_COLLAPSED) return;     // the game takes it up with its next frame
  stun.on = false;
  stun.safe_until = now + SAFE_MS;
}

// Friendly fire has been switched off: he gets up, stands still and is on the ground. Rupees that lie about stay, somebody has lost them.
static void calm(GB *gb, const PlayerState *l, uint64_t now) {
  uint8_t *o = link(gb);
  if (last_blow.from && now <= last_blow.until) {
    if (o[DAMAGE_TO_APPLY] && o[DAMAGE_TO_APPLY] == last_blow.damage) o[DAMAGE_TO_APPLY] = 0;
    if (o[KNOCKBACK] && o[KNOCKBACK_ANGLE] == last_blow.angle) o[KNOCKBACK] = 0;
  }
  if (stun.on && o[STATE] != LINK_COLLAPSED && W8(wLinkForceState) == LINK_COLLAPSED) { W8(wLinkForceState) = 0; stun.on = false; }
  if (stun.on) stun.frames = STUN_FRAMES;
  coop_carry_calm(gb, l);
  memset(&last_blow, 0, sizeof last_blow);
  memset(struck, 0, sizeof struck);
  fprintf(stderr, "multiplayer: friendly fire is over\n");
}

// Whether he has fallen by the blow of another player just now
static void defeated(GB *gb, const PlayerState *l, uint64_t now) {
  if (!last_blow.from) return;
  if (now > last_blow.until) { last_blow.from = 0; return; }
  if (!W8(wLinkDeathTrigger) && W8(wLinkHealth)) return;
  int before = coop_rupees(gb);
  lose_rupees(gb, l, 30 - last_blow.lost, 10);              // 30 in all at the most
  uint8_t e[NET_EVENT_BYTES] = {E_PVP, BEATEN, (uint8_t)last_blow.from, (uint8_t)(before - coop_rupees(gb))};
  net_send_event(e);
  snprintf(message, sizeof message, german(gb) ? "%s hat dich besiegt" : "%s has beaten you", coop_name(last_blow.from, german(gb)));
  fprintf(stderr, "multiplayer: beaten by player %d\n", last_blow.from);
  last_blow.from = 0;
}

// --- rupees on the ground ---------------------------------------------------------------------------

static bool in_room(const Drop *d, const PlayerState *l) { return l->in_game && d->group == l->group && d->room == l->room && d->seasons == l->seasons; }
static Drop *drop_of(int owner, uint8_t number) {
  for (int i = 0; i < DROPS_MAX; i++) if (drops[i].used && drops[i].owner == owner && drops[i].number == number) return &drops[i];
  return NULL;
}
static uint8_t *piece(GB *gb, const Drop *d, int i) {           // its object, NULL when it has none (any more)
  enum { ITEM_DROP = 0x01, OURS = 0xa5, VAR3F = 0x3f };
  if (!d->slot[i]) return NULL;
  uint8_t *o = &gb->wram[1][(d->slot[i] & 15) << 8 | 0xc0];
  return o[0] && o[1] == ITEM_DROP && o[VAR3F] == OURS ? o : NULL;
}
static void picked(GB *gb, Drop *d, int i, int who) {
  uint8_t *o = in_room(d, &(PlayerState){.in_game = true, .group = W8(wActiveGroup), .room = W8(wActiveRoom), .seasons = game_seasons != 0}) ? piece(gb, d, i) : NULL;
  if (o) memset(o, 0, 64);
  d->gone[i] = true;
  if (who != gPlayer) return;
  int have = coop_rupees(gb);
  coop_set_rupees(gb, have + d->value[i] > RUPEES_MAX ? RUPEES_MAX : have + d->value[i]);
  coop_sound(gb, SND_RUPEE);
  fprintf(stderr, "multiplayer: picks up %d rupees\n", d->value[i]);
}
// Another one asks for a piece of ours. Answered at once, also while our menu is open; lie_about takes the piece away here.
static void granted(uint8_t number, int i, int who) {
  Drop *d = drop_of(gPlayer, number);
  if (!d || i >= d->n || d->gone[i]) return;
  uint8_t e[NET_EVENT_BYTES] = {E_PVP, TAKEN, d->owner, number, (uint8_t)i, (uint8_t)who};
  if (net_send_event(e)) d->gone[i] = true;
}
static void taken(GB *gb, Drop *d, int i, int who) {            // the owner's word: the first who asks has it
  uint8_t e[NET_EVENT_BYTES] = {E_PVP, TAKEN, d->owner, d->number, (uint8_t)i, (uint8_t)who};
  if (!coop_anyone() || net_send_event(e)) picked(gb, d, i, who);
}

static void lie_about(GB *gb, const PlayerState *l, uint64_t now) {
  enum { ITEM_DROP = 0x01, ONE = 0x02, FIVE = 0x03, OURS = 0xa5, VAR3F = 0x3f, SETTLED = 2, VISIBLE = 0x1a, HOP = 14 };
  for (int k = 0; k < DROPS_MAX; k++) {
    Drop *d = &drops[k];
    if (!d->used) continue;
    bool all = true, here = in_room(d, l) && !l->crossing;
    for (int i = 0; i < d->n; i++) all &= d->gone[i];
    if (all || now - d->since > DROP_MS) {
      for (int i = 0; i < d->n && here; i++) { uint8_t *o = piece(gb, d, i); if (o) memset(o, 0, 64); }
      memset(d, 0, sizeof *d);
      continue;
    }
    if (!here) { memset(d->slot, 0, sizeof d->slot); continue; }
    if (d->frames < RISE_FRAMES) d->frames++;
    for (int i = 0; i < d->n; i++) {
      uint8_t *o = piece(gb, d, i);
      if (d->gone[i]) { if (o) memset(o, 0, 64); d->slot[i] = 0; continue; }
      if (!o && !W8(wIsMaplePresent)) {
        d->slot[i] = 0;
        for (int s = 15; s >= 0 && !o; s--) {
          uint8_t *q = &gb->wram[1][s << 8 | 0xc0];
          if (q[0]) continue;
          o = q;
          memset(o, 0, 64);
          o[0] = 1; o[1] = ITEM_DROP; o[2] = d->value[i] == 5 ? FIVE : ONE; o[VAR3F] = OURS;
          d->slot[i] = (uint8_t)(0x10 | s);
        }
      }
      if (o) {                          // the game draws it; where it lies and who gets it is not its business
        int t = d->frames;
        o[YH] = (uint8_t)(d->y + (d->to_y[i] - d->y) * t / RISE_FRAMES);
        o[XH] = (uint8_t)(d->x + (d->to_x[i] - d->x) * t / RISE_FRAMES);
        if (o[STATE]) {
          o[STATE] = SETTLED;
          o[COUNTER1] = 0xf0;
          o[ZH] = (uint8_t)-(HOP * 4 * t * (RISE_FRAMES - t) / (RISE_FRAMES * RISE_FRAMES));
          o[ZH - 1] = o[0x14] = o[0x15] = 0;
          bool dark = now - d->since > DROP_MS - BLINK_MS && now / 80 & 1;
          o[VISIBLE] = (uint8_t)(dark ? o[VISIBLE] & 0x7f : o[VISIBLE] | 0x80);
        }
        o[COLLISION_TYPE] &= 0x7f;
      }
      int dy = l->link.y - d->to_y[i], dx = l->link.x - d->to_x[i];
      if (d->frames < RISE_FRAMES || !l->solid || stun.on || (d->owner == gPlayer && now - d->since < OWNER_WAITS) || dy > REACH || dy < -REACH || dx > REACH || dx < -REACH || W8(wLinkDeathTrigger)) continue;
      if (d->owner == gPlayer || !gRemote[d->owner].there) { taken(gb, d, i, gPlayer); continue; }
      if (now < d->asked[i]) continue;
      uint8_t e[NET_EVENT_BYTES] = {E_PVP, CLAIM, d->owner, d->number, (uint8_t)i};
      if (net_send_event(e)) d->asked[i] = now + CLAIM_AGAIN;
    }
  }
}

static void take_event(GB *gb, const uint8_t *e, int from, const PlayerState *l, uint64_t now) {
  Drop *d;
  switch (e[1]) {
  case HIT:
    if (e[7] != l->group || e[8] != l->room || e[9] != l->seasons || (pending.any && pending.kind == HURTS)) return;
    pending.any = true;
    pending.kind = e[3]; pending.damage = e[4] > 32 ? 32 : e[4]; pending.y = e[5]; pending.x = e[6];
    pending.from = from;
    pending.until = now + PENDING_MS;
    return;
  case DROPS: {
    if (e[2] != from || drop_of(from, e[3])) return;
    d = NULL;
    for (int i = 0; i < DROPS_MAX && !d; i++) if (!drops[i].used) d = &drops[i];
    if (!d) return;
    int fives = e[9] >> 4, n = fives + (e[9] & 15);
    *d = (Drop){.used = true, .owner = (uint8_t)from, .number = e[3], .group = e[4], .room = e[5], .seasons = e[6] != 0, .y = e[7], .x = e[8], .n = n > PIECES ? PIECES : n, .since = now};
    for (int i = 0; i < d->n; i++) {
      d->value[i] = i < fives ? 5 : 1;
      d->to_y[i] = (uint8_t)(e[7] + ((e[10 + i] >> 4) - 8) * 4);
      d->to_x[i] = (uint8_t)(e[8] + ((e[10 + i] & 15) - 8) * 4);
    }
    return;
  }
  case TAKEN:
    if ((d = drop_of(e[2], e[3])) && e[4] < d->n && !d->gone[e[4]]) picked(gb, d, e[4], e[5]);
    return;
  case BEATEN:
    if (e[2] == gPlayer) snprintf(message, sizeof message, german(gb) ? "Du hast %s besiegt" : "You have beaten %s", coop_name(from, german(gb)));
    else snprintf(message, sizeof message, german(gb) ? "%s hat %s besiegt" : "%s has beaten %s", coop_name(e[2], german(gb)), coop_name(from, german(gb)));
    return;
  }
}

void coop_pvp_frame(GB *gb, const PlayerState *l, bool play, uint64_t now) {
  if (!play) { coop_pvp_stop(); return; }
  if (!threads_parked(gb)) return;
  dice += (uint32_t)now;
  static uint64_t last;
  bool away = now - last > PENDING_MS;  // his menu was open: what hit him meanwhile is long over
  last = now;
  int n = queued;
  uint8_t e[QUEUE][NET_EVENT_BYTES];
  int from[QUEUE];
  for (int i = 0; i < n; i++) { memcpy(e[i], queue[i].e, NET_EVENT_BYTES); from[i] = queue[i].from; }
  queued = 0;
  for (int i = 0; i < n; i++) if (!away || e[i][1] != HIT) take_event(gb, e[i], from[i], l, now);
  if (!l->in_game) { stun.on = false; return; }
  if (calm_due) { calm_due = false; calm(gb, l, now); }
  stunned(gb, now);
  be_hit(gb, l, now);
  defeated(gb, l, now);
  lie_about(gb, l, now);
  if (coop_pvp_on() && !out_of_play(gb, l)) strike(gb, l, now);
}
