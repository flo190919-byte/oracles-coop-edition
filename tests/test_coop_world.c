// What the other players did waits for Link here, not in the network's own queue, however long he stays away (src/game/coop_world.c).
#include "../src/game/coop_world.c"
#include <assert.h>

static void event(int type, int world, int a, int b, int c, int d, int f) {
  uint8_t e[NET_EVENT_BYTES] = {(uint8_t)type, (uint8_t)world, (uint8_t)a, (uint8_t)b, (uint8_t)c, (uint8_t)d, (uint8_t)f, 1};
  coop_world_event(e, 2);
}

int main(void) {
  game_seasons = 0;
  coop_world_clear();
  // an evening of tiles and switches in the other world: nothing of it is kept, the finds are
  for (int i = 0; i < 5000; i++) { event(E_TILE, 1, 4, i & 255, i % LAYOUT, 0x70, 0xa0); event(E_SWITCHES, 1, i & 7, 1, 0, 0, 1); }
  assert(waiting.n[1] == 0);
  for (int i = 0; i < 300; i++) event(E_FOUND, 1, 0, i & 255, 0xff, T_FEATHER, 1);
  assert(waiting.n[1] == 300);
  // in this one a tile counts by how it ends
  event(E_TILE, 0, 4, 1, 0x22, 0x0a, 0x0b);
  event(E_TILE, 0, 4, 1, 0x22, 0x0b, 0x0a);
  event(E_TILE, 0, 4, 1, 0x22, 0x0a, 0x0b);
  assert(waiting.n[0] == 1 && waiting.e[0][0][5] == 0x0a && waiting.e[0][0][6] == 0x0b);
  // and so do a dungeon's switches: changed bits at 3, their values at 6
  uint8_t on[NET_EVENT_BYTES] = {E_SWITCHES, 0, 3, 1, 0, 0, 1}, more[NET_EVENT_BYTES] = {E_SWITCHES, 0, 3, 2, 0, 0, 2}, off[NET_EVENT_BYTES] = {E_SWITCHES, 0, 3, 1, 0, 0, 0};
  coop_world_event(on, 2); coop_world_event(more, 3); coop_world_event(off, 2);
  assert(waiting.n[0] == 2 && waiting.e[0][1][3] == 3 && waiting.e[0][1][6] == 2);
  // it never runs over
  for (int i = 0; i < 5000; i++) { event(E_TILE, 0, 4, i >> 8, i % LAYOUT, i & 255, 0xa0); event(E_FLAGS, 0, 1, 0, 1, 2, i & 255); }
  assert(waiting.n[0] == WAITING);
  event(9, 0, 0, 0, 0, 0, 0);
  event(E_FOUND, 7, 0, 0, 0, 0, 0);
  coop_world_clear();
  assert(!waiting.n[0] && !waiting.n[1]);
  puts("coop_world ok");
  return 0;
}
