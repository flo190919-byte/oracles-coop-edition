#include "game/coop_hook.h"
#include "game/cross_items.h"
#include "game/game.h"
#include "game/loadout.h"
#include <stdio.h>
#include <string.h>

// An event: E_HOOK, what, whom, number, y, x, direction, group, room, seasons
enum { ASK_SWAP, ASK_PULL, SWAPPED };
enum { SWITCH_HOOK = 0x0a, EXTENDING = 1, RETRACTING = 2, REACH = 9, WAIT_FOR = 1500, SND_SWITCH2 = 0x8e, LINK_NORMAL = 1 };
enum { LIFT = 8, PULL_SPEED = 3, IN_FRONT = 14, PATH = 200 };

static struct {
  bool asked;                   // we did, and wait for the answer
  uint8_t number, whom;
  uint64_t until;
  bool todo;                    // an event for this frame's Link
  uint8_t event[NET_EVENT_BYTES];
  int from;
  uint64_t todo_until;
  enum { STILL, LIFTING, PULLED } move;
  int t, n;                     // frame of the move, points of the way
  uint8_t group, room, to_y, to_x, y[PATH], x[PATH];
} hook;

void coop_hook_stop(void) { memset(&hook, 0, sizeof hook); }

void coop_hook_event(const uint8_t e[NET_EVENT_BYTES], int from) {
  if (e[2] != gPlayer || hook.todo) return;
  memcpy(hook.event, e, NET_EVENT_BYTES);
  hook.from = from;
  hook.todo = true;
  hook.todo_until = 0;
}

static uint8_t *link(GB *gb) { return &gb->wram[1][w1Link_enabled & 0xfff]; }

static bool send(int what, int whom, uint8_t number, uint8_t y, uint8_t x, const PlayerState *local) {
  uint8_t e[NET_EVENT_BYTES] = {E_HOOK, (uint8_t)what, (uint8_t)whom, number, y, x, local->direction, local->group, local->room, local->seasons};
  return net_send_event(e);
}

static void lift_to(GB *gb, const PlayerState *local, uint8_t y, uint8_t x) {
  hook.move = LIFTING;
  hook.t = 0;
  hook.group = local->group;
  hook.room = local->room;
  hook.to_y = y;
  hook.to_x = x;
  coop_sound(gb, SND_SWITCH2);
}

// Along the line to the place in front of the other: over water and holes, up to a wall, and only as far as the last place to
// stand on.
static bool pull_to(GB *gb, const PlayerState *local, int y, int x) {
  int fy = local->link.y, fx = local->link.x, dy = y - fy, dx = x - fx, ay = dy < 0 ? -dy : dy, ax = dx < 0 ? -dx : dx, steps = ay > ax ? ay : ax;
  hook.n = 0;
  for (int i = 1; i <= steps && i <= PATH; i++) {
    int py = fy + (dy * i * 2 + (dy < 0 ? -steps : steps)) / (steps * 2), px = fx + (dx * i * 2 + (dx < 0 ? -steps : steps)) / (steps * 2);
    if (!coop_can_pass(gb, py, px)) break;
    hook.y[i - 1] = (uint8_t)py;
    hook.x[i - 1] = (uint8_t)px;
    if (coop_can_stand(gb, py, px)) hook.n = i;
  }
  if (!hook.n) return false;
  hook.move = PULLED;
  hook.t = 0;
  hook.group = local->group;
  hook.room = local->room;
  coop_sound(gb, SND_SWITCH2);
  return true;
}

static void answer(GB *gb, const PlayerState *local) {
  const uint8_t *e = hook.event;
  hook.todo = false;
  if (e[7] != local->group || e[8] != local->room || e[9] != local->seasons) return;
  if (e[1] == SWAPPED) {
    if (!hook.asked || e[3] != hook.number || hook.from != hook.whom) return;
    hook.asked = false;
    if (coop_can_stand(gb, e[4], e[5])) lift_to(gb, local, e[4], e[5]);
    return;
  }
  if (e[1] == ASK_SWAP) {
    if (!coop_can_stand(gb, e[4], e[5]) || !send(SWAPPED, hook.from, e[3], local->link.y, local->link.x, local)) return;
    lift_to(gb, local, e[4], e[5]);
  } else if (e[1] == ASK_PULL) {
    static const int8_t dy[4] = {-IN_FRONT, 0, IN_FRONT, 0}, dx[4] = {0, IN_FRONT, 0, -IN_FRONT};
    if (!pull_to(gb, local, e[4] + dy[e[6] & 3], e[5] + dx[e[6] & 3])) return;
  } else return;
  fprintf(stderr, "multiplayer: %s by player %d's hook\n", e[1] == ASK_SWAP ? "swapped" : "pulled", hook.from);
}

static bool moving(GB *gb, const PlayerState *local) {
  uint8_t *o = link(gb);
  bool end = !local->in_game || local->group != hook.group || local->room != hook.room || o[4] != LINK_NORMAL || W8(wLinkDeathTrigger) || !loadout_can_give(gb);
  if (!end && hook.move == LIFTING) {
    hook.t++;
    int z = hook.t <= LIFT ? hook.t : 2 * LIFT - hook.t;
    if (hook.t == LIFT) { o[0x0b] = hook.to_y; o[0x0a] = 0; o[0x0d] = hook.to_x; o[0x0c] = 0; o[0x08] ^= 2; }
    else if (hook.t < LIFT) { o[0x0b] = local->link.y; o[0x0d] = local->link.x; }
    else { o[0x0b] = hook.to_y; o[0x0d] = hook.to_x; }
    o[0x0f] = (uint8_t)-(z * 2);
    end = hook.t >= 2 * LIFT;
  } else if (!end) {
    hook.t += PULL_SPEED;
    int i = (hook.t < hook.n ? hook.t : hook.n) - 1;
    o[0x0b] = hook.y[i];
    o[0x0d] = hook.x[i];
    o[0x0a] = o[0x0c] = 0;
    end = i == hook.n - 1;
    o[0x0f] = end ? 0 : 0xfa;           // above the ground, so what he passes over does not have him
  }
  if (end) { hook.move = STILL; if (o[4] == LINK_NORMAL) o[0x0f] = 0; }
  return true;
}

bool coop_hook_frame(GB *gb, const PlayerState *local, uint64_t now) {
  if (!threads_parked(gb)) return hook.move != STILL;
  if (hook.move) return moving(gb, local);
  if (hook.asked && now > hook.until) hook.asked = false;
  if (hook.todo) {
    if (!hook.todo_until) hook.todo_until = now + WAIT_FOR;
    if (now > hook.todo_until) hook.todo = false;
    else if (local->solid && loadout_can_give(gb)) { answer(gb, local); if (hook.move) return true; }
  }
  if (hook.asked || !local->in_game) return false;
  uint8_t *o = &gb->wram[1][0x600];     // the item in use
  if (!o[0] || o[1] != SWITCH_HOOK || o[4] != EXTENDING) return false;
  for (int p = 1; p <= NET_PLAYERS; p++) {
    if (!coop_together(local, p) || !gRemote[p].now.solid) continue;
    int y, x;
    coop_remote_position(p, now, &y, &x);
    y = o[0x0b] - (y >> 8);
    x = o[0x0d] - (x >> 8);
    if (y > REACH || y < -REACH || x > REACH || x < -REACH) continue;
    bool pull = (local->seasons ? cross_hook_level() : W8(wSwitchHookLevel)) >= 2;
    if (!send(pull ? ASK_PULL : ASK_SWAP, p, ++hook.number, local->link.y, local->link.x, local)) break;
    hook.asked = !pull;
    hook.whom = (uint8_t)p;
    hook.until = now + WAIT_FOR;
    o[0x24] &= 0x7f;                    // back it comes, as from anything it can't take along
    o[4] = RETRACTING;
    o[5] = 0;
    break;
  }
  return false;
}
