#include "game/coop_carry.h"
#include "game/coop_boss.h"
#include "game/cross_items.h"
#include "game/game.h"
#include "game/loadout.h"
#include "game/rush.h"
#include <stdio.h>
#include <string.h>

// An event: E_CARRY, what, whom, number, y, x, direction (THROW: 0 up, then clockwise in eighths), group, room, seasons, with the Toss Ring
enum { ASK, YES, NO, THROW, DROP, OFF, DRAW, LET, SHOVE };      // OFF: from the one who was carried; the last ones: the magnet gloves
enum { LINK_NORMAL = 1, HANDS_FULL = 4, INVINCIBLE = 0x2b, BUTTONS = JOY_A | JOY_B, DIRS = JOY_UP | JOY_DOWN | JOY_LEFT | JOY_RIGHT };
enum { SIDESCROLL = 0x20, UNDERWATER = 0x40, T_FLIPPERS = 0x2e, TOSS_RING = 0x12, TILE_WATER = 0x07 };
enum { SND_THROW = 0x51, SND_BOMB_LAND = 0x52, SND_JUMP = 0x53, SND_PICKUP = 0x9c, SND_MAGNET = 0xaf, SND_PULL = 0x71, SND_GALE = 0x90 };
enum { BEAM = 112, BEAM_WIDE = 12, BEFORE = 16, FLOAT = 5, AGAIN = 400, LOST = 1300, SHOVE_EVERY = 900, LET_ALONE = 1500 };
enum { WAIT_FOR = 1500, FRESH = 8, NEAR = 3, FAR = 20, ASIDE = 9, HELD_Z = -13, LIFT = 8, GRIP = 4, HOP = 14, HOP_UP = 10, PATH = 200, QUEUE = 8 };
// wLinkGrabState has 2 and 3 for something lifted, with an object that the game then moves and puts down. With HANDS_FULL he only walks with his
// arms up and uses nothing, takes no stairs and speaks to nobody.

static struct {
  enum { FREE, ASKING, HOLDING, HELD, FLYING, DRAWN } is;
  int who;                      // the other one
  uint8_t number;
  uint64_t until;
  uint8_t group, room;
  int t, n;                     // frame, and frames of the way
  uint8_t y[PATH], x[PATH], bounce[PATH];
  int8_t z[PATH];
  bool whirls;                  // he turns round and round on the way
  uint64_t heard;               // DRAWN: the last word of the gloves
} K;
static struct { int who; uint8_t number; uint64_t next, shove; } magnet;          // our gloves have somebody
static uint64_t left_alone;             // until then they do not get us again: he has jumped off
static struct { uint8_t e[NET_EVENT_BYTES]; int from; uint64_t came; } queue[QUEUE];
static int queued;
static int by[NET_PLAYERS + 1];         // who carries that player
static struct { uint8_t now, was, swallow; int since; } pad;
static bool elsewhere;                  // a menu or a text box is open, opened in the moment he was lifted: the buttons are for that

void coop_carry_stop(void) {
  if (K.is != FREE) pad.swallow = pad.now & BUTTONS;
  memset(&K, 0, sizeof K);
  memset(by, 0, sizeof by);
  memset(&magnet, 0, sizeof magnet);
  left_alone = 0;
  queued = 0;
  elsewhere = false;
}

void coop_carry_event(const uint8_t e[NET_EVENT_BYTES], int from) {
  if (from < 1 || from > NET_PLAYERS || e[2] < 1 || e[2] > NET_PLAYERS || e[2] == from) return;
  if (e[1] == YES) by[from] = e[2];
  else if ((e[1] == THROW || e[1] == DROP) && by[e[2]] == from) by[e[2]] = 0;
  else if (e[1] == OFF) by[from] = 0;
  if (e[2] != gPlayer || queued == QUEUE) return;
  memcpy(queue[queued].e, e, NET_EVENT_BYTES);
  queue[queued].came = 0;
  queue[queued++].from = from;
}

uint8_t coop_carry_joy(uint8_t joy) {
  pad.now = joy;
  pad.swallow &= joy;
  if (elsewhere) return joy & (uint8_t)~pad.swallow;
  if (K.is == HELD || K.is == FLYING || K.is == DRAWN) return 0;
  if (K.is == ASKING || K.is == HOLDING) joy &= (uint8_t)~BUTTONS;
  return joy & (uint8_t)~pad.swallow;
}

static uint8_t *link(GB *gb) { return &gb->wram[1][w1Link_enabled & 0xfff]; }

static bool send(int what, int whom, uint8_t number, int direction, bool ring, const PlayerState *l) {
  uint8_t e[NET_EVENT_BYTES] = {E_CARRY, (uint8_t)what, (uint8_t)whom, number, l->link.y, l->link.x, (uint8_t)direction, l->group, l->room, l->seasons, ring};
  return net_send_event(e);
}

void coop_carry_let_be(GB *gb) { if (W8(wLinkGrabState) == HANDS_FULL && (K.is == FREE || K.is == ASKING)) W8(wLinkGrabState) = 0; }

static void end(GB *gb) {
  if (W8(wLinkGrabState) == HANDS_FULL) W8(wLinkGrabState) = 0;
  if ((K.is == HELD || K.is == FLYING || K.is == DRAWN) && link(gb)[4] == LINK_NORMAL) { link(gb)[0x0e] = link(gb)[0x0f] = link(gb)[0x14] = link(gb)[0x15] = 0; W8(wLinkInAir) = 0; }
  pad.swallow = pad.now & BUTTONS;
  by[gPlayer] = 0;
  if (K.is == HOLDING && by[K.who] == gPlayer) by[K.who] = 0;
  K.is = FREE;
}

// Nothing else goes on: no scene, no box, no menu, no boss, not from the side and not under water.
static bool quiet(GB *gb) {
  return loadout_can_give(gb) && !W8(wDisabledObjects) && !W8(wMenuDisabled) && !W8(wInShop) && link(gb)[4] == LINK_NORMAL && !W8(wLinkDeathTrigger) &&
         !W8(wLinkSwimmingState) && !(W8(wTilesetFlags) & (SIDESCROLL | (game_seasons ? 0 : UNDERWATER))) && !rush_on() && !coop_boss_in_room(gb);
}

// --- where he comes down ----------------------------------------------------------------------------

static uint8_t rom_at(const GB *gb, uint8_t bank, uint16_t a) {
  size_t at = a < 0x4000 ? a : (size_t)bank * 0x4000 + (a & 0x3fff);
  return at < gb->rom_size ? gb->rom[at] : 0;
}

// Water he can swim in: not the sea, which takes the mermaid suit, nor currents and whirlpools.
static bool can_swim(GB *gb, int y, int x) {
  if (!(gb->wram[0][(wObtainedTreasureFlags & 0xfff) + T_FLIPPERS / 8] >> T_FLIPPERS % 8 & 1)) return false;
  uint8_t tile = mem_rd(gb, (uint16_t)(wRoomLayout + (((y + 5) & 0xf0) | (x >> 4 & 0x0f)))), bank = SYMBANK(tileTypesTable);
  uint16_t t = (uint16_t)(SYM(tileTypesTable) + W8(wActiveCollisions) * 2), list = (uint16_t)(rom_at(gb, bank, t) | rom_at(gb, bank, (uint16_t)(t + 1)) << 8);
  for (int i = 0; i < 64; i++, list += 2) {
    uint8_t v = rom_at(gb, bank, list);
    if (!v) return false;
    if (v == tile) return rom_at(gb, bank, (uint16_t)(list + 1)) == TILE_WATER && coop_can_pass(gb, y, x);
  }
  return false;
}

static bool inside(GB *gb, int y, int x) { return y >= 10 && x >= 10 && y <= W8(wRoomHeight) * 8 - 12 && x <= W8(wRoomWidth) * 8 - 10; }
static bool lands(GB *gb, int y, int x) { return inside(gb, y, x) && (coop_can_stand(gb, y, x) || can_swim(gb, y, x)); }

// Nothing solid between the two: holes and water may be.
static bool open_way(GB *gb, int y, int x, int to_y, int to_x) {
  int dy = to_y - y, dx = to_x - x, n = (dy < 0 ? -dy : dy) > (dx < 0 ? -dx : dx) ? (dy < 0 ? -dy : dy) : (dx < 0 ? -dx : dx);
  for (int i = 2; i <= n; i += 2) if (!coop_can_pass(gb, y + dy * i / n, x + dx * i / n)) return false;
  return true;
}
// The nearest place to stand on, or to swim, that is not behind a wall from where he is; false when there is none anywhere near.
static bool nearest(GB *gb, int from_y, int from_x, int *y, int *x) {
  int best = 1 << 30, by_ = *y, bx = *x;
  for (int dy = -48; dy <= 48; dy += 2) for (int dx = -48; dx <= 48; dx += 2) {
    int d = dy * dy + dx * dx;
    if (d < best && lands(gb, *y + dy, *x + dx) && open_way(gb, from_y, from_x, *y + dy, *x + dx)) { best = d; by_ = *y + dy; bx = *x + dx; }
  }
  *y = by_; *x = bx;
  return best < 1 << 30;
}

static void step_to(int i, int y, int x, int z) { K.y[i] = (uint8_t)y; K.x[i] = (uint8_t)x; K.z[i] = (int8_t)z; K.bounce[i] = 0; }

static void begin(const PlayerState *l) { K.is = FLYING; K.t = 0; K.whirls = false; K.group = l->group; K.room = l->room; by[gPlayer] = 0; }

// A hop down to the ground, beside where he is.
static void hop(GB *gb, const PlayerState *l, int y, int x) {
  int fy = l->link.y, fx = l->link.x, fz = l->link.z;
  if (!nearest(gb, fy, fx, &y, &x)) { y = fy; x = fx; if (!nearest(gb, fy, fx, &y, &x)) { y = gRemote[K.who].now.link.y; x = gRemote[K.who].now.link.x; } }
  K.n = HOP;
  for (int i = 1; i <= HOP; i++) step_to(i - 1, fy + (y - fy) * i / HOP, fx + (x - fx) * i / HOP, i == HOP ? 0 : fz * (HOP - i) / HOP - HOP_UP * 4 * i * (HOP - i) / (HOP * HOP) - 1);
  K.bounce[HOP - 1] = 1;
  begin(l);
  coop_sound(gb, SND_JUMP);
}

// A bomb's way (itemBeginThrow and what follows, weight 0), in 1/256 pixels, from over the head of the one who throws. He flies over holes,
// lava and water. Anything solid stops him in front of it, and from there he comes straight down. Where he touches the ground and could not
// be there, he is at once back at the last place before it where he can.
static void fly(GB *gb, const PlayerState *l, int y, int x, int from_z, int eighth, int up, bool ring) {
  static const int16_t dy[8] = {-256, -181, 0, 181, 256, 181, 0, -181}, dx[8] = {0, 181, 256, 181, 0, -181, -256, -181};
  enum { GRAVITY = 0x1c, SPEED = 0x180, RING_SPEED = 0x280, SLOW = 0x80, BACK = 8, REACH = 64, RING_REACH = 104 };
  int py = y * 256, px = x * 256, z = from_z * 256, v = -up, speed = ring ? RING_SPEED : SPEED, safe_y = y, safe_x = x;
  if (!lands(gb, y, x) && !nearest(gb, y, x, &safe_y, &safe_x)) { safe_y = K.who ? gRemote[K.who].now.link.y : y; safe_x = K.who ? gRemote[K.who].now.link.x : x; }
  bool wall = false;
  eighth &= 7;
  for (K.n = 0; K.n < PATH;) {
    int ny = py + dy[eighth] * speed / 256, nx = px + dx[eighth] * speed / 256;
    if (!wall && !(inside(gb, ny >> 8, nx >> 8) && coop_can_pass(gb, ny >> 8, nx >> 8))) {
      wall = true;
      if (v < 0) v = 0;
      int back_y = (py >> 8) - safe_y, back_x = (px >> 8) - safe_x;             // not half on it either
      if (back_y * back_y + back_x * back_x <= BACK * BACK) { py = safe_y * 256; px = safe_x * 256; }
    }
    if (!wall) { py = ny; px = nx; }
    if (lands(gb, py >> 8, px >> 8)) { safe_y = py >> 8; safe_x = px >> 8; }
    z += v;
    bool ground = z >= 0;
    if (ground) z = 0; else v += GRAVITY;
    step_to(K.n++, py >> 8, px >> 8, ground ? 0 : z >> 8 ? z >> 8 : -1);
    if (!ground) continue;
    K.bounce[K.n - 1] = 1;
    if (!wall && !lands(gb, py >> 8, px >> 8)) {          // a hole: as far as a bomb goes in all he may still get to its other side, low over it
      int far_y = (py >> 8) - y, far_x = (px >> 8) - x, gone = far_y * far_y + far_x * far_x, reach = ring ? RING_REACH : REACH, steps = 0;
      for (int ty = py, tx = px; gone < reach * reach;) {
        ty += dy[eighth] * speed / 256; tx += dx[eighth] * speed / 256;
        far_y = (ty >> 8) - y; far_x = (tx >> 8) - x; gone = far_y * far_y + far_x * far_x;
        if (!inside(gb, ty >> 8, tx >> 8) || !coop_can_pass(gb, ty >> 8, tx >> 8)) break;
        steps++;
        if (!lands(gb, ty >> 8, tx >> 8)) continue;
        K.bounce[K.n - 1] = 0;
        K.z[K.n - 1] = -1;
        for (int i = 1; i <= steps && K.n < PATH; i++) { py += dy[eighth] * speed / 256; px += dx[eighth] * speed / 256; step_to(K.n++, py >> 8, px >> 8, i == steps ? 0 : -1 - 12 * i * (steps - i) / (steps * steps)); }
        safe_y = py >> 8; safe_x = px >> 8;
        K.bounce[K.n - 1] = 1;
        break;
      }
      if (safe_y == py >> 8 && safe_x == px >> 8) break;
    }
    if (safe_y != py >> 8 || safe_x != px >> 8) { K.y[K.n - 1] = (uint8_t)safe_y; K.x[K.n - 1] = (uint8_t)safe_x; break; }
    if (wall || can_swim(gb, py >> 8, px >> 8) || v / 2 < SLOW) break;
    v = -v / 2;
    speed = speed / 2 & ~0x1f;
  }
  if (K.n == PATH) { K.y[K.n - 1] = (uint8_t)safe_y; K.x[K.n - 1] = (uint8_t)safe_x; }
  K.z[K.n - 1] = 0;
  begin(l);
}

static void thrown(GB *gb, const PlayerState *l, int y, int x, int eighth, bool ring) { enum { UP = 0xf0 }; fly(gb, l, y, x, HELD_Z - (eighth & 3 ? 1 : 0), eighth, UP, ring); }

bool coop_carry_busy(void) { return K.is == HELD || K.is == FLYING || K.is == DRAWN; }
bool coop_carry_blow(GB *gb, const PlayerState *l, int direction) {
  enum { HIGH = 0x1c0 };
  if (coop_carry_busy() || W8(wLinkGrabState) || W8(wLinkSwimmingState) || W8(wTilesetFlags) & (SIDESCROLL | (game_seasons ? 0 : UNDERWATER))) return false;
  if (K.is != FREE) end(gb);
  K.who = 0;
  fly(gb, l, l->link.y, l->link.x, 0, direction, HIGH, false);
  K.whirls = true;
  coop_sound(gb, SND_GALE);
  return true;
}

void coop_carry_calm(GB *gb, const PlayerState *l) { if (K.is == FLYING && K.whirls) hop(gb, l, l->link.y, l->link.x); }

// --- each frame -------------------------------------------------------------------------------------

static void put(GB *gb, int y, int x, int z) {
  uint8_t *o = link(gb);
  o[0x0b] = (uint8_t)y; o[0x0d] = (uint8_t)x; o[0x0f] = (uint8_t)z;
  o[0x0a] = o[0x0c] = o[0x0e] = o[0x14] = o[0x15] = 0;          // and does not fall by himself
  o[INVINCIBLE] = 0xfe;                 // counts up to 0, without a flash
  W8(wLinkGrabState) = HANDS_FULL;
}

static bool with_us(const PlayerState *l, int p) { return coop_together(l, p) && !gRemote[p].now.crossing && !l->crossing; }

static void take_event(GB *gb, const PlayerState *l, const uint8_t *e, int from, bool can) {
  bool here = e[7] == l->group && e[8] == l->room && e[9] == l->seasons;
  switch (e[1]) {
  case ASK: {
    bool crossed = K.is == ASKING && K.who == from && from < gPlayer;           // both at once: the lower number has it
    if (!can || !here || !l->solid || W8(wLinkGrabState) || !with_us(l, from) || (K.is != FREE && !crossed) || !send(YES, from, e[3], 0, false, l)) { send(NO, from, e[3], 0, false, l); return; }
    K.is = HELD;
    K.who = from;
    K.number = e[3];
    K.t = 0;
    by[gPlayer] = from;
    W8(wLinkGrabState) = HANDS_FULL;
    fprintf(stderr, "multiplayer: lifted by player %d\n", from);
    return;
  }
  case YES:
    if (K.is == ASKING && K.who == from && K.number == e[3] && can && here && !W8(wLinkGrabState)) {
      K.is = HOLDING;
      K.t = 0;
      W8(wLinkGrabState) = HANDS_FULL;
      coop_sound(gb, SND_PICKUP);
      fprintf(stderr, "multiplayer: carries player %d\n", from);
    } else {
      if (K.is == ASKING && K.who == from) end(gb);
      by[from] = 0;
      send(DROP, from, e[3], 0, false, l);
    }
    return;
  case NO: if (K.is == ASKING && K.who == from && K.number == e[3]) end(gb); return;
  case OFF: if (K.is == HOLDING && K.who == from) end(gb); return;
  case DRAW:
    if (K.is == DRAWN && K.who == from) { K.heard = 0; return; }
    if (!can || !here || !l->solid || W8(wLinkGrabState) || !with_us(l, from) || K.is != FREE || left_alone) return;
    K.is = DRAWN;
    K.who = from;
    K.t = 0;
    K.heard = 0;
    coop_sound(gb, game_seasons ? SND_MAGNET : SND_PULL);          // the same number is a tune in Ages
    fprintf(stderr, "multiplayer: pulled by player %d's magnet gloves\n", from);
    return;
  case LET:
    if (K.is != DRAWN || K.who != from) return;
    hop(gb, l, l->link.y, l->link.x);
    fprintf(stderr, "multiplayer: let go by player %d, to %d %d\n", from, K.y[K.n - 1], K.x[K.n - 1]);
    return;
  case SHOVE: {
    enum { UP = 0xc0 };
    if (!can || !here || !l->solid || W8(wLinkGrabState) || !with_us(l, from) || K.is != FREE || left_alone) return;
    K.who = from;
    fly(gb, l, l->link.y, l->link.x, 0, e[6], UP, true);
    coop_sound(gb, SND_THROW);
    fprintf(stderr, "multiplayer: pushed by player %d's magnet gloves, to %d %d\n", from, K.y[K.n - 1], K.x[K.n - 1]);
    return;
  }
  case THROW: case DROP:
    if (K.is != HELD || K.who != from || K.number != e[3]) return;
    if (e[1] == THROW && here) thrown(gb, l, e[4], e[5], e[6], e[10]); else hop(gb, l, l->link.y, l->link.x);
    fprintf(stderr, "multiplayer: %s by player %d, to %d %d\n", e[1] == THROW ? "thrown" : "put down", from, K.y[K.n - 1], K.x[K.n - 1]);
    return;
  }
}

static int eighth_of(uint8_t joy, int direction) {
  int y = (joy & JOY_DOWN ? 1 : 0) - (joy & JOY_UP ? 1 : 0), x = (joy & JOY_RIGHT ? 1 : 0) - (joy & JOY_LEFT ? 1 : 0);
  if (!y && !x) return direction * 2;
  return !x ? (y < 0 ? 0 : 4) : x > 0 ? 2 + y : 6 - y;
}

static void look_for_one(GB *gb, const PlayerState *l, uint64_t now) {
  static const int8_t fy[4] = {-1, 0, 1, 0}, fx[4] = {0, 1, 0, -1};
  if (!(W8(wBraceletGrabbingNothing) & 0x80) || W8(wLinkGrabState) || !l->solid) return;       // the bracelet was used, and there is nothing else to take
  int d = l->direction, best = 0, best_far = FAR + 1;
  for (int p = 1; p <= NET_PLAYERS; p++) {
    if (!with_us(l, p) || !gRemote[p].now.solid || by[p]) continue;
    int y, x;
    coop_remote_position(p, now, &y, &x);
    y = (y >> 8) - l->link.y; x = (x >> 8) - l->link.x;
    int far_ = y * fy[d] + x * fx[d], aside = y * fx[d] + x * fy[d];
    if (far_ < NEAR || far_ >= best_far || aside > ASIDE || aside < -ASIDE) continue;
    best = p; best_far = far_;
  }
  if (!best || !send(ASK, best, (uint8_t)(K.number + 1), 0, false, l)) return;
  K.is = ASKING;
  K.who = best;
  K.number++;
  K.until = now + WAIT_FOR;
}

// Our own magnet gloves: whom they have in front of them, with nothing solid between.
static void use_magnet(GB *gb, const PlayerState *l, bool can, uint64_t now) {
  static const int8_t fy[4] = {-1, 0, 1, 0}, fx[4] = {0, 1, 0, -1};
  enum { ON = 1, PULLS = 2 };
  int cross = game_seasons ? 0 : cross_magnet(gb), state = game_seasons ? W8(wMagnetGloveState) : 0;
  bool pulls = game_seasons ? state & PULLS : cross == 1, on = can && (game_seasons ? state & ON : cross != 0);
  if (magnet.who && (!on || !pulls || !with_us(l, magnet.who))) { send(LET, magnet.who, magnet.number, 0, false, l); magnet.who = 0; }
  if (!on) { magnet.shove = 0; return; }
  if (magnet.who) {
    if (now >= magnet.next && send(DRAW, magnet.who, magnet.number, 0, false, l)) magnet.next = now + AGAIN;
    return;
  }
  if (!pulls && now < magnet.shove) return;
  int d = l->direction, best = 0, best_far = BEAM + 1;
  for (int p = 1; p <= NET_PLAYERS; p++) {
    if (!with_us(l, p) || !gRemote[p].now.solid || by[p]) continue;
    int y, x;
    coop_remote_position(p, now, &y, &x);
    y >>= 8; x >>= 8;
    int dy = y - l->link.y, dx = x - l->link.x, far_ = dy * fy[d] + dx * fx[d], aside = dy * fx[d] + dx * fy[d];
    if (far_ < NEAR || far_ >= best_far || aside > BEAM_WIDE || aside < -BEAM_WIDE || !open_way(gb, l->link.y, l->link.x, y, x)) continue;
    best = p; best_far = far_;
  }
  if (!best || (pulls && best_far <= BEFORE + 4)) return;
  if (!send(pulls ? DRAW : SHOVE, best, ++magnet.number, d * 2, false, l)) return;
  if (pulls) { magnet.who = best; magnet.next = now + AGAIN; } else magnet.shove = now + SHOVE_EVERY;
}

// A step towards the place in front of the gloves. Over holes and water he floats; what is solid keeps him.
static void drawn_on(GB *gb, const PlayerState *l, uint64_t now) {
  static const int8_t fy[4] = {-1, 0, 1, 0}, fx[4] = {0, 1, 0, -1};
  int y, x, d = gRemote[K.who].now.direction & 3, at_y = l->link.y, at_x = l->link.x;
  coop_remote_position(K.who, now, &y, &x);
  y = (y >> 8) + fy[d] * BEFORE - at_y; x = (x >> 8) + fx[d] * BEFORE - at_x;
  bool tall = (y < 0 ? -y : y) >= (x < 0 ? -x : x);
  int most_y = tall ? 2 : 1, most_x = tall ? 1 : 2;
  y = y > most_y ? most_y : y < -most_y ? -most_y : y;
  x = x > most_x ? most_x : x < -most_x ? -most_x : x;
  if (y && inside(gb, at_y + y, at_x) && coop_can_pass(gb, at_y + y, at_x)) at_y += y;
  if (x && inside(gb, at_y, at_x + x) && coop_can_pass(gb, at_y, at_x + x)) at_x += x;
  if (K.t < FLOAT) K.t++;
  put(gb, at_y, at_x, -K.t);
}

static bool frame(GB *gb, const PlayerState *l, uint64_t now, uint8_t pressed, bool lift) {
  bool can = quiet(gb);
  if (left_alone && now > left_alone) left_alone = 0;
  while (queued) {
    if (!queue[0].came) queue[0].came = now;
    bool wait = !can && queue[0].e[1] != ASK && queue[0].e[1] != YES && (K.is == HELD || K.is == DRAWN) && link(gb)[4] == LINK_NORMAL && !loadout_can_give(gb);       // his menu is open
    if (wait) break;
    take_event(gb, l, queue[0].e, queue[0].from, can);
    memmove(queue, queue + 1, (size_t)--queued * sizeof *queue);
  }
  use_magnet(gb, l, can && K.is == FREE, now);
  switch (K.is) {
  case FREE: if (can && lift && pad.since < FRESH) look_for_one(gb, l, now); break;
  case ASKING: if (now > K.until) end(gb); break;
  case HOLDING:
    if (K.t < GRIP) { K.t++; W8(wLinkGrabState) = HANDS_FULL; }         // the bracelet lets go once, as its button is up for the game
    if (!with_us(l, K.who) || W8(wLinkGrabState) != HANDS_FULL || (!can && !W8(wTextIsActive) && !W8(wOpenedMenuType))) {
      send(DROP, K.who, K.number, 0, false, l);
      end(gb);
    } else if (can && pressed & BUTTONS && send(THROW, K.who, K.number, eighth_of(pad.now, l->direction), W8(wActiveRing) == TOSS_RING, l)) {
      coop_sound(gb, SND_THROW);
      end(gb);
    }
    break;
  case HELD: {
    if (link(gb)[4] != LINK_NORMAL) { send(OFF, K.who, K.number, 0, false, l); end(gb); break; }
    if (!loadout_can_give(gb)) return true;
    if (!can || !with_us(l, K.who) || pressed & BUTTONS) {
      send(OFF, K.who, K.number, 0, false, l);
      static const int8_t dy[4] = {-14, 0, 14, 0}, dx[4] = {0, 14, 0, -14};
      int d = l->direction;
      hop(gb, l, l->link.y + dy[d], l->link.x + dx[d]);
      return true;
    }
    int y, x, h = W8(wRoomHeight) * 8 - 12, w = W8(wRoomWidth) * 8 - 10;
    coop_remote_position(K.who, now, &y, &x);
    y >>= 8; x >>= 8;
    if (K.t < LIFT) { K.t++; y = l->link.y + (y - l->link.y) * K.t / LIFT; x = l->link.x + (x - l->link.x) * K.t / LIFT; }
    put(gb, y < 10 ? 10 : y > h ? h : y, x < 10 ? 10 : x > w ? w : x, HELD_Z * K.t / LIFT + gRemote[K.who].now.link.z);
    return true;
  }
  case DRAWN:
    if (link(gb)[4] != LINK_NORMAL) { end(gb); break; }
    if (!K.heard) K.heard = now;
    if (!loadout_can_give(gb)) return true;
    if (!can || !with_us(l, K.who) || now - K.heard > LOST || pressed & BUTTONS) {
      if (pressed & BUTTONS) left_alone = now + LET_ALONE;
      hop(gb, l, l->link.y, l->link.x);
      return true;
    }
    drawn_on(gb, l, now);
    return true;
  case FLYING:
    if (link(gb)[4] != LINK_NORMAL || l->group != K.group || l->room != K.room) { end(gb); break; }
    if (!loadout_can_give(gb)) return true;
    put(gb, K.y[K.t], K.x[K.t], K.z[K.t]);
    if (K.whirls && K.t % 4 == 3) link(gb)[8] = (link(gb)[8] + 1) & 3;
    if (K.bounce[K.t]) coop_sound(gb, SND_BOMB_LAND);
    if (++K.t >= K.n) end(gb);
    return true;
  }
  return false;
}

bool coop_carry_frame(GB *gb, const PlayerState *l, bool on, bool lift, uint64_t now) {
  if (!threads_parked(gb)) return coop_carry_busy();
  uint8_t pressed = pad.now & (uint8_t)~pad.was & (uint8_t)~pad.swallow;
  pad.was = pad.now;
  if (pressed & BUTTONS) pad.since = 0; else if (pad.since < FRESH) pad.since++;
  if (!on || !l->in_game) {
    if (K.is == HELD || K.is == HOLDING) send(K.is == HELD ? OFF : DROP, K.who, K.number, 0, false, l);
    if (K.is != FREE) end(gb);
    coop_carry_stop();
    return false;
  }
  for (int p = 1; p <= NET_PLAYERS; p++) if (by[p] && p != gPlayer && (!gRemote[p].there || (by[p] != gPlayer && !gRemote[by[p]].there))) by[p] = 0;
  elsewhere = !loadout_can_give(gb);
  bool moved = frame(gb, l, now, pressed, lift);
  coop_carry_let_be(gb);
  return moved;
}

void coop_carry_place(const PlayerState *l, int player, uint64_t now, int *y, int *x) {
  int p = by[player];
  if (!p || (p != gPlayer && !coop_together(l, p))) return;
  if (p == gPlayer) { if (K.is != HOLDING) return; *y = l->link.y * 256; *x = l->link.x * 256; }
  else coop_remote_position(p, now, y, x);
  *y += 256;                            // so he is drawn after him
}
