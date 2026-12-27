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
static void frame(void) { coop_boss_frame(gb, &at, true); }
static void begin_as(int players, uint8_t id, uint8_t subid, uint8_t health) {
  coop_boss_clear();
  memset(gb->wram[1], 0, sizeof gb->wram[1]);
  uint8_t *o = boss();
  o[0] = 1; o[1] = id; o[2] = subid; o[4] = 8; o[VAR34] = id == MERGED_TWINROVA ? 5 : 0; o[HEALTH] = health; o[COLLISIONS] = 0xfa;
  here_n = players;
  sent_n = 0;
  for (int i = 0; i < YOUNG; i++) coop_boss_frame(gb, &at, true);
}
static void begin(int players, uint8_t health) { begin_as(players, 0x7a, 0, health); }
static void hit(int d) { uint8_t *o = boss(); int h = o[HEALTH] - d; o[HEALTH] = (uint8_t)(h < 0 ? 0 : h); o[INVINCIBLE] = 0x18; if (h <= 0) o[COLLISIONS] &= 0x7f; coop_boss_frame(gb, &at, true); }
static int hits(int d) { int n = 0; while (boss()[HEALTH] && n < 1000) { hit(d); n++; } return n; }
static void theirs(int took) {
  uint8_t e[NET_EVENT_BYTES] = {E_BOSS, 0, 4, 0x13, 0x7a, 0, 0};
  e[9] = (uint8_t)took; e[10] = (uint8_t)(took >> 8);
  coop_boss_event(e, 2);
  coop_boss_frame(gb, &at, true);
}

static void tell_us(uint8_t id, uint8_t form, uint8_t nth, uint8_t phase, int took) {
  uint8_t e[NET_EVENT_BYTES] = {E_BOSS, (uint8_t)at.seasons, 4, 0x13, id, form, phase};
  e[9] = (uint8_t)took; e[10] = (uint8_t)(took >> 8); e[14] = nth;
  coop_boss_event(e, 2);
  frame();
}

// Bosses that go from one form to the next
static void phases(void) {
  uint8_t *o = boss(), *p = o + 0x100;
  // Koume and Kotake: the other one's blow fells them only with the mark that their projectile leaves
  begin_as(2, TWINROVA, 1, 3);
  tell_us(TWINROVA, 1, 0, 0, WHOLE);
  assert(!o[HEALTH] && o[VAR32] & 0x40);
  o[HEALTH] = UNHURT;                           // the scene in which they become one
  frame(); frame();
  assert(o[HEALTH] == UNHURT && !gBossBar.shown);
  // Merged Twinrova: five seeds while she is stunned; between fire and ice nothing is lost, and what stuns her is nobody's business
  for (int players = 1; players <= 3; players++) {
    begin_as(players, MERGED_TWINROVA, 0, 20);
    o[STATE] = 0x0c;
    int seeds = 0;
    while (o[HEALTH] || o[VAR34]) {
      if (seeds % 2) { o[HEALTH] = 0; frame(); assert(!o[HEALTH] && o[VAR34]); o[HEALTH] = 20; frame(); assert(o[HEALTH] == 20); }
      o[2] ^= 1;
      if (!--o[VAR34]) o[HEALTH] = 0;
      frame();
      assert(++seeds < 20);
      assert(!o[VAR34] || players == 1 || gBossBar.left < 1);
    }
    assert(seeds == (players == 1 ? 5 : players == 2 ? 9 : 13));
    frame(); frame();
    assert(!o[HEALTH] && !o[VAR34] && !gBossBar.shown);
  }
  begin_as(2, MERGED_TWINROVA, 0, 20);
  o[STATE] = 0x0a;                              // not while the room changes
  tell_us(MERGED_TWINROVA, 0, 0, 0, WHOLE);
  assert(o[VAR34] && o[HEALTH]);
  o[STATE] = 0x0b;
  frame();
  assert(!o[VAR34] && !o[HEALTH] && o[COUNTER1] == 216);
  // Ganon goes on with 0x40 when he falls: that is not a new life
  begin_as(2, 0x04, 0, 100);
  tell_us(0x04, 0, 0, 0, WHOLE);
  assert(!o[HEALTH]);
  o[HEALTH] = 0x40; o[COLLISIONS] = 0;
  frame(); frame();
  assert(o[HEALTH] == 0x40 && !gBossBar.shown);
  // Veran: the spider here is the bee there; every one has a life of its own, the turtle's goes on
  begin_as(2, VERAN, 0, 20);
  hit(7);
  float turtle = gBossBar.left;
  uint8_t was = o[HEALTH];
  for (int i = 0; i < 3; i++) {
    o[2] = (uint8_t)(1 + i % 2); o[STATE] = 1;
    frame();
    o[HEALTH] = 12; o[STATE] = 2;
    frame();
    assert(gBossBar.left == 1 && o[HEALTH] == 12);
    for (int k = 0; k < YOUNG; k++) frame();
    tell_us(VERAN, 1, 0, (uint8_t)i, WHOLE);
    assert(!o[HEALTH]);
    o[2] = 0; o[STATE] = 9; o[HEALTH] = was;
    frame();
    assert(gBossBar.left == turtle && o[HEALTH] == was);
  }
  tell_us(VERAN, 0, 0, 0, WHOLE);
  assert(!o[HEALTH]);
  o[HEALTH] = 1; o[STATE] = 10;
  frame(); frame();
  assert(o[HEALTH] == 1 && !gBossBar.shown);
  // Ramrock: four phases of three blows each, his health is none
  for (int players = 1; players <= 3; players++) {
    begin_as(players, RAMROCK, 0, 4);
    int blows = 0;
    for (int phase = 0; phase < PHASES; phase++) {
      o[STATE] = (uint8_t)(FIRST_PHASE + phase); o[SUBSTATE] = 2; o[VAR35] = 0;
      frame();
      while (o[VAR35] < BLOWS && o[STATE] == FIRST_PHASE + phase) { o[VAR35]++; o[2]++; frame(); assert(++blows < 99); }
    }
    assert(blows == (players == 1 ? 12 : players == 2 ? 24 : 32) && o[HEALTH] == 4);
  }
  begin_as(2, RAMROCK, 0, 4);
  o[STATE] = FIRST_PHASE; o[SUBSTATE] = 2;
  frame();
  tell_us(RAMROCK, 0, 0, 2, WHOLE / 2);         // the others are two phases on
  assert(o[VAR35] == BLOWS);
  o[STATE]++; o[VAR35] = 0;
  frame();
  assert(o[VAR35] == BLOWS);
  o[STATE]++; o[VAR35] = 0;
  frame();
  assert(!o[VAR35] && gBossBar.left > 0.37f && gBossBar.left < 0.38f);
  // of two alike the second stays the second when the first has fallen
  begin_as(2, 0x7a, 2, 6);
  memcpy(p, o, 0x40);
  frame();
  tell_us(0x7a, 2, 0, 0, WHOLE);
  assert(!o[HEALTH] && p[HEALTH] == 6);
  o[0] = 0;
  frame(); frame();
  assert(p[HEALTH] == 6 && gBossBar.left == 0.5f);
  // Head Thwomp marks his death with 0xff, and falls to the ground first
  begin_as(2, HEAD_THWOMP, 0, 4);
  int n = 0;
  while (o[HEALTH] != 0xff && n < 20) { if (!--o[HEALTH]) o[HEALTH]--; o[INVINCIBLE] = 0x18; frame(); n++; }
  assert(n == 7);
  o[HEALTH] = 0; frame(); frame();
  assert(!o[HEALTH]);
  begin_as(2, HEAD_THWOMP, 0, 4);
  tell_us(HEAD_THWOMP, 0, 0, 0, WHOLE);
  assert(o[HEALTH] == 0xff && o[STATE] == 0x10 && o[SUBSTATE] == 1);
  // what the game fells along with another part is not brought back
  begin_as(2, 0x7a, 2, 6);
  o[INVINCIBLE] = 0; o[HEALTH] = 0; o[COLLISIONS] &= 0x7f;
  frame(); frame();
  assert(!o[HEALTH] && !(o[COLLISIONS] & 0x80));
  // Vire falls, and turns into bats with a health of 1
  begin_as(2, VIRE, 0, 18);
  hits(2);
  o[HEALTH] = 1; frame(); frame();
  assert(o[HEALTH] == 1);
  o[HEALTH] = 0; frame();
  assert(!o[HEALTH]);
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
  // it gets up again (Pumpkin Head's body): a new bar
  begin_as(2, 0x78, 1, 8);
  hits(4);
  boss()[HEALTH] = 8;
  coop_boss_frame(gb, &at, true);
  assert(gBossBar.left == 1 && boss()[HEALTH] == 8);
  // the other one is a life further already: that counts when it gets up here
  tell_us(0x78, 1, 0, 2, WHOLE / 2);
  assert(gBossBar.left == 1);
  hits(8);
  boss()[HEALTH] = 8;
  coop_boss_frame(gb, &at, true);
  coop_boss_frame(gb, &at, true);
  assert(gBossBar.left > 0.49f && gBossBar.left < 0.51f && boss()[HEALTH] == 5);           // 4, and one more than the hardest blow so far
  phases();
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
