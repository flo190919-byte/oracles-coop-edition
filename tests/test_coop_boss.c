// The health bar the players share in a boss's room (src/game/coop_boss.c), with its neighbours played by this file.
#include "../src/game/coop_boss.c"
#include <assert.h>
#include <stdlib.h>

int game_seasons, game_eu, gPlayer = 1;
static const uint32_t no_addresses[1 << 16];
const uint32_t *game_ram = no_addresses;        // all at 0: only that nobody is held counts here
RemotePlayer gRemote[NET_PLAYERS + 1];
static uint8_t sent[64][NET_EVENT_BYTES];
static int sent_n, here_n;
bool net_send_event(const uint8_t e[NET_EVENT_BYTES]) { if (sent_n < 64) memcpy(sent[sent_n++], e, NET_EVENT_BYTES); return true; }
bool coop_together(const PlayerState *l, int p) { (void)l; return p > 1 && p <= here_n; }
void coop_sound(GB *gb, uint8_t s) { (void)gb; (void)s; }

static GB *gb;
static const PlayerState at = {.in_game = true, .group = 4, .room = 0x13};
static uint8_t *boss(void) { return &gb->wram[1][0x380]; }
static void begin(int players, uint8_t health) {
  coop_boss_clear();
  memset(gb->wram[1], 0, sizeof gb->wram[1]);
  uint8_t *o = boss();
  o[0] = 1; o[1] = 0x7a; o[4] = 8; o[HEALTH] = health; o[COLLISIONS] = 0xfa;
  here_n = players;
  sent_n = 0;
  for (int i = 0; i < YOUNG; i++) coop_boss_frame(gb, &at, true);
}
static void hit(int d) { uint8_t *o = boss(); int h = o[HEALTH] - d; o[HEALTH] = (uint8_t)(h < 0 ? 0 : h); if (h <= 0) o[COLLISIONS] &= 0x7f; coop_boss_frame(gb, &at, true); }
static int hits(int d) { int n = 0; while (boss()[HEALTH] && n < 1000) { hit(d); n++; } return n; }
static void theirs(int took) {
  uint8_t e[NET_EVENT_BYTES] = {E_BOSS, 0, 4, 0x13, 0x7a, 0, 0};
  e[9] = (uint8_t)took; e[10] = (uint8_t)(took >> 8);
  coop_boss_event(e, 2);
  coop_boss_frame(gb, &at, true);
}

int main(void) {
  gb = calloc(1, sizeof *gb);
  begin(1, 40);
  assert(!gBossBar.shown && hits(2) == 20);     // alone it is the game's own fight
  begin(2, 40);
  assert(gBossBar.shown && gBossBar.players == 2 && sent_n);
  assert(hits(2) == 35);                        // 1.75 times 20
  assert(!(boss()[COLLISIONS] & 0x80));
  begin(3, 40);
  assert(hits(2) == 50);                        // 2.5 times
  // the other one's blows, told as a sum: twice the same changes nothing
  begin(2, 40);
  theirs(WHOLE / 2);
  assert(boss()[HEALTH] == 20 && boss()[INVINCIBLE] && gBossBar.left > 0.49f && gBossBar.left < 0.51f);
  theirs(WHOLE / 2);
  theirs(WHOLE / 4);
  assert(boss()[HEALTH] == 20);
  theirs(WHOLE);
  assert(!boss()[HEALTH]);                      // it falls here, too
  // while it holds Link it does not fall by another's blow, or nobody would let go of him
  begin(2, 40);
  gb->wram[1][4] = 0x0d;
  theirs(WHOLE);
  assert(boss()[HEALTH] == 1);
  coop_boss_frame(gb, &at, true);
  assert(boss()[HEALTH] == 1);
  gb->wram[1][4] = 1;
  W8(wDisabledObjects) = 1;                     // nor in the scene before the fight
  coop_boss_frame(gb, &at, true);
  assert(boss()[HEALTH] == 1);
  W8(wDisabledObjects) = 0;
  coop_boss_frame(gb, &at, true);
  assert(!boss()[HEALTH]);
  // a last blow of ours that would have felled it alone does not while the others' share is left
  begin(2, 4);
  hit(4);
  assert(boss()[HEALTH] && boss()[COLLISIONS] & 0x80);
  // it gets up again: a new bar
  begin(2, 8);
  hits(4);
  boss()[HEALTH] = 8;
  coop_boss_frame(gb, &at, true);
  assert(gBossBar.left == 1 && boss()[HEALTH] == 8);
  // the other one is a life further already: that counts when it gets up here
  uint8_t next[NET_EVENT_BYTES] = {E_BOSS, 0, 4, 0x13, 0x7a, 0, 2};
  next[9] = 0x00; next[10] = 0x38;              // half of it
  coop_boss_event(next, 2);
  coop_boss_frame(gb, &at, true);
  assert(gBossBar.left == 1);
  hits(8);
  boss()[HEALTH] = 8;
  coop_boss_frame(gb, &at, true);
  coop_boss_frame(gb, &at, true);
  assert(gBossBar.left > 0.49f && gBossBar.left < 0.51f && boss()[HEALTH] == 4);
  begin(2, 8);
  // another room's news, and what is no boss
  uint8_t e[NET_EVENT_BYTES] = {E_BOSS, 0, 4, 0x14, 0x7a, 0, 0};
  e[9] = 0xff; e[10] = 0x7f;
  coop_boss_event(e, 2);
  coop_boss_frame(gb, &at, true);
  assert(boss()[HEALTH] == 8);
  boss()[1] = 0x20;
  coop_boss_frame(gb, &at, true);
  assert(!gBossBar.shown);
  // switched off
  begin(2, 8);
  coop_boss_frame(gb, &at, false);
  assert(!gBossBar.shown);
  // one's own fight: forms of the same object, and several at once
  begin(1, 40);
  uint8_t *o = boss(), *p = o + 0x100;
  own_boss_bar_frame(gb, 1, true);
  assert(gOwnBossBar.shown && gOwnBossBar.left == 1);
  o[HEALTH] = 20;
  own_boss_bar_frame(gb, 1, true);
  assert(gOwnBossBar.left == 0.5f);
  o[2] = 1;                                     // another form that goes on with the same health
  own_boss_bar_frame(gb, 1, true);
  assert(gOwnBossBar.left == 0.5f);
  o[2] = 2; o[HEALTH] = 8;                      // one with its own, and back
  own_boss_bar_frame(gb, 1, true);
  assert(gOwnBossBar.left == 1);
  o[2] = 1; o[HEALTH] = 20;
  own_boss_bar_frame(gb, 1, true);
  assert(gOwnBossBar.left == 0.5f);
  memcpy(p, o, 0x40); p[HEALTH] = 40;
  own_boss_bar_frame(gb, 1, true);
  assert(gOwnBossBar.left == 60 / 80.f);
  o[HEALTH] = 0; own_boss_bar_frame(gb, 1, true); o[0] = 0;
  own_boss_bar_frame(gb, 1, true);
  assert(gOwnBossBar.shown && gOwnBossBar.left == 0.5f);     // the one that fell counts as empty
  p[0] = 0;
  own_boss_bar_frame(gb, 1, true);
  assert(!gOwnBossBar.shown);
  o[0] = 1; o[HEALTH] = 10;
  own_boss_bar_frame(gb, 2, true);              // elsewhere it begins anew
  assert(gOwnBossBar.shown && gOwnBossBar.left == 1);
  own_boss_bar_frame(gb, 2, false);
  assert(!gOwnBossBar.shown);
  free(gb);
  puts("coop_boss ok");
  return 0;
}
