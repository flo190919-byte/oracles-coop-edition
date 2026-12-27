#include "game/checkpoint.h"
#include "game/coop.h"
#include "game/game.h"
#include "game/loadout.h"
#include "game/rando.h"
#include "game/rush.h"
#include <stdio.h>
#include <string.h>

// wDeathRespawnBuffer: group, room, season, facing, y, x, then the companion Link left behind (its kind, group, room), whom he is (LINK:
// himself, not on an animal), a byte unused, and the companion's place.
enum { POINT = 6, LINK = w1Link_enabled >> 8, NOTES_NOTHING = 4, DOWN = 2, NO_DUNGEON = 0xff, TOGETHER_MS = 1500, AGE_MAX = 65535 };
typedef struct { uint8_t at[POINT]; uint64_t when; bool known; } Point;        // when: 0, before all others
static Point mine[2], theirs[NET_PLAYERS + 1][2];
static uint64_t together[NET_PLAYERS + 1];      // since when
static uint32_t told_to;                        // the players who know ours
static bool told[2];
static const GB *active;
static Point outside;                   // where he stood last under the open sky
static uint64_t clock_;                 // of the last frame

void checkpoint_clear(void) {
  memset(mine, 0, sizeof mine);
  memset(theirs, 0, sizeof theirs);
  memset(together, 0, sizeof together);
  memset(told, 0, sizeof told);
  memset(&outside, 0, sizeof outside);
  told_to = 0;
  active = NULL;
}

static void set(GB *gb, const uint8_t at[POINT]) {
  uint8_t *p = &gb->wram[0][wDeathRespawnBuffer_group & 0xfff];
  memcpy(p, at, POINT);
  p[6] = W8(wRememberedCompanionId);
  p[7] = W8(wRememberedCompanionGroup);
  p[8] = W8(wRememberedCompanionRoom);
  p[9] = LINK;
  p[11] = W8(wRememberedCompanionY);
  p[12] = W8(wRememberedCompanionX);
}

void checkpoint_warp(GB *gb) {
  if (gb != active || !coop_anyone() || rush_on()) return;                      // nor in widescreen's copy
  const uint8_t *to = &gb->wram[0][wWarpDestGroup & 0xfff];               // group, room, transition
  if (!outside.known || outside.at[0] != W8(wActiveGroup) || outside.at[1] != W8(wActiveRoom)) return;
  if (W8(wActiveGroup) >= 2 || (to[0] & 7) < 2 || (to[2] & 0x0f) != NOTES_NOTHING || W8(wLinkObjectIndex) != LINK) return;
  set(gb, outside.at);
}

// world, the point, how old it is in seconds (2 bytes, 65535: older than all), and the run it is about
void checkpoint_event(const uint8_t e[NET_EVENT_BYTES], int from) {
  if (e[0] != E_CHECKPOINT || from < 1 || from > NET_PLAYERS || (e[10] | e[11] << 8) != (uint16_t)rando_id()) return;
  Point *p = &theirs[from][e[1] & 1];
  uint64_t now = clock_, age = (uint64_t)(e[8] | e[9] << 8) * 1000;
  memcpy(p->at, e + 2, POINT);
  p->when = (e[8] & e[9]) == 0xff || age >= now ? 0 : now - age;
  p->known = true;
}

static bool tell(int g, uint64_t now) {
  uint64_t age = mine[g].when ? (now - mine[g].when) / 1000 : AGE_MAX;
  if (age > AGE_MAX) age = AGE_MAX;
  uint8_t e[NET_EVENT_BYTES] = {E_CHECKPOINT, (uint8_t)g};
  memcpy(e + 2, mine[g].at, POINT);
  e[8] = (uint8_t)age; e[9] = (uint8_t)(age >> 8);
  e[10] = (uint8_t)rando_id(); e[11] = (uint8_t)(rando_id() >> 8);
  return net_send_event(e);
}

static bool same_walls(const PlayerState *a, const PlayerState *b) {            // the same room, or the same dungeon
  if (!a->in_game || !b->in_game || a->seasons != b->seasons || a->run != b->run) return false;
  return (a->group == b->group && a->room == b->room) || (a->dungeon != NO_DUNGEON && a->dungeon == b->dungeon);
}

// Of two from save files nobody knows which is newer: that of the lower number counts, the host's before all.
static bool newer(const Point *q, int player, int g) { return q->when > mine[g].when || (!q->when && !mine[g].when && player < gPlayer); }

void checkpoint_frame(GB *gb, const PlayerState *local, bool shared, uint64_t now) {
  clock_ = now;
  if (!loadout_file_running(gb) || rush_on()) { active = NULL; return; }
  int g = game_seasons ? 1 : 0;
  bool news = active != gb && !mine[g].known;   // what the save file says: nobody knows how old it is
  active = gb;
  uint8_t *p = &gb->wram[0][wDeathRespawnBuffer_group & 0xfff];
  if (memcmp(mine[g].at, p, POINT) || !mine[g].known) {
    memcpy(mine[g].at, p, POINT);
    mine[g].when = news ? 0 : now;
    mine[g].known = true;
    told[g] = false;
  }
  if (threads_parked(gb) && loadout_can_give(gb) && W8(wActiveGroup) < 2) {
    const uint8_t *link = &gb->wram[1][w1Link_enabled & 0xfff];
    outside = (Point){{W8(wActiveGroup), W8(wActiveRoom), W8(wRoomStateModifier), DOWN, (uint8_t)((link[0x0b] & 0xf0) | 8), (uint8_t)((link[0x0d] & 0xf0) | 8)}, now, true};
  }
  if (!shared || !coop_anyone()) { told_to = 0; return; }
  uint32_t there = 0;
  for (int i = 1; i <= NET_PLAYERS; i++) if (gRemote[i].there && gRemote[i].now.in_game && gRemote[i].now.run == rando_id()) there |= 1u << i;
  if (there & ~told_to) told[0] = told[1] = false;
  told_to = there;
  for (int w = 0; there && w < 2; w++) if (mine[w].known && !told[w]) told[w] = tell(w, now);
  if (!threads_parked(gb) || !loadout_can_give(gb)) return;
  for (int i = 1; i <= NET_PLAYERS; i++) {
    if (!(there >> i & 1) || !same_walls(local, &gRemote[i].now)) { together[i] = 0; continue; }
    if (!together[i]) together[i] = now ? now : 1;
    const Point *q = &theirs[i][g];
    if (now - together[i] < TOGETHER_MS || !q->known || !newer(q, i, g) || !memcmp(q->at, mine[g].at, POINT)) continue;
    set(gb, q->at);
    mine[g] = *q;                       // as old as it is with him, so it does not come back as a new one
    fprintf(stderr, "checkpoint: that of player %d, room %x:%02x\n", i, q->at[0], q->at[1]);
  }
}
