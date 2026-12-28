// Friendly fire (src/game/coop_pvp.c), as the one who is hit sees it, with its neighbours played by this file.
#include "../src/game/coop_pvp.c"
#include <assert.h>
#include <stdlib.h>

int game_seasons, game_eu, gPlayer = 2;
static uint32_t addresses[1 << 16];
const uint32_t *game_ram = addresses;
RemotePlayer gRemote[NET_PLAYERS + 1];
static uint8_t sent[64][NET_EVENT_BYTES];
static int sent_n, rupees = 50, calmed, blown;
static bool rush;
bool net_send_event(const uint8_t e[NET_EVENT_BYTES]) { if (sent_n < 64) memcpy(sent[sent_n++], e, NET_EVENT_BYTES); return true; }
bool coop_anyone(void) { return true; }
bool coop_together(const PlayerState *l, int p) { (void)l; (void)p; return false; }
void coop_remote_position(int p, uint64_t now, int *y, int *x) { (void)p; (void)now; *y = *x = 0; }
const char *coop_name(int p, bool german_) { (void)p; (void)german_; return "?"; }
void coop_sound(GB *gb, uint8_t s) { (void)gb; (void)s; }
bool coop_can_stand(GB *gb, int y, int x) { (void)gb; (void)y; (void)x; return true; }
bool coop_can_pass(GB *gb, int y, int x) { (void)gb; (void)y; (void)x; return true; }
bool coop_carry_busy(void) { return false; }
bool coop_carry_blow(GB *gb, const PlayerState *l, int d) { (void)gb; (void)l; (void)d; blown++; return true; }
void coop_carry_calm(GB *gb, const PlayerState *l) { (void)gb; (void)l; calmed++; }
int coop_rupees(GB *gb) { (void)gb; return rupees; }
void coop_set_rupees(GB *gb, int n) { (void)gb; rupees = n; }
bool rush_on(void) { return rush; }
bool threads_parked(GB *gb) { (void)gb; return true; }
bool loadout_can_give(GB *gb) { (void)gb; return true; }

static GB *gb;
static uint64_t now = 100000;
static const PlayerState at = {.in_game = true, .solid = true, .room = 0x58, .link = {.y = 80, .x = 80}};
static void frame(void) { now += 17; coop_pvp_frame(gb, &at, true, now); }
static void turn(bool on) { coop_pvp_event((uint8_t[NET_EVENT_BYTES]){E_PVP, SWITCH, 0, on}, 1); }
static void blow(int kind, int damage) { coop_pvp_event((uint8_t[NET_EVENT_BYTES]){E_PVP, HIT, 2, (uint8_t)kind, (uint8_t)damage, 80, 60, 0, 0x58, 0}, 1); }
static void begin(void) {
  memset(gb->wram, 0, sizeof gb->wram);
  coop_pvp_stop();
  turn(true);
  link(gb)[STATE] = LINK_NORMAL;
  W8(wLinkHealth) = 12;
  sent_n = calmed = blown = 0;
  rupees = 50;
  rush = false;
  now += 10000;
  frame();
}

int main(void) {
  gb = calloc(1, sizeof *gb);
  // every address in use has a place of its own
  static const int used[] = {R_wLinkHealth, R_wLinkForceState, R_wcc50, R_wLinkDeathTrigger, R_wDisabledObjects, R_wInShop, R_wUsingShield, R_wLinkInAir,
                             R_wLinkSwimmingState, R_wLinkGrabState, R_wIsMaplePresent, R_wActiveGroup, R_wActiveRoom, R_wSwordLevel};
  for (size_t i = 0; i < sizeof used / sizeof *used; i++) addresses[used[i]] = 0xcc00u + (uint32_t)i;

  begin();                                      // a blow hurts and throws back
  blow(HURTS, 4); frame();
  assert(link(gb)[DAMAGE_TO_APPLY] == (uint8_t)-4 && link(gb)[KNOCKBACK] && link(gb)[INVINCIBLE]);
  turn(false); frame();                         // off: nothing is left of it, not even what the game has not felt yet
  assert(!link(gb)[DAMAGE_TO_APPLY] && !link(gb)[KNOCKBACK] && calmed == 1);
  blow(HURTS, 4); frame();
  assert(!link(gb)[DAMAGE_TO_APPLY]);
  W8(wLinkHealth) = 0; frame();                 // and whoever falls now has not fallen by it
  assert(rupees == 50 && !sent_n);

  begin();                                      // off while the blow is on its way, and on again at once
  blow(HURTS, 4); turn(false); turn(true); frame();
  assert(!link(gb)[DAMAGE_TO_APPLY] && !link(gb)[KNOCKBACK]);

  begin();                                      // stunned: off wakes him
  blow(STUNS, 0); frame();
  assert(stun.on && W8(wLinkForceState) == LINK_COLLAPSED && !coop_pvp_joy(0xff));
  W8(wLinkForceState) = 0; link(gb)[STATE] = LINK_COLLAPSED; link(gb)[COUNTER1] = 200; frame();
  assert(link(gb)[COUNTER1] == STUN_FRAMES);
  turn(false); frame();
  assert(!link(gb)[COUNTER1]);
  link(gb)[STATE] = LINK_NORMAL; frame();
  assert(!stun.on && coop_pvp_joy(0xff) == 0xff);
  begin();                                      // off before the game has even laid him down
  blow(STUNS, 0); frame(); turn(false); frame();
  assert(!stun.on && !W8(wLinkForceState));

  begin();                                      // hit while his menu was open: over
  blow(HURTS, 4); now += 3000; frame();
  assert(!link(gb)[DAMAGE_TO_APPLY]);
  begin(); rush = true;                         // and never in the boss rush
  blow(HURTS, 8); frame();
  assert(!link(gb)[DAMAGE_TO_APPLY] && rupees == 50);
  begin(); W8(wUsingShield) = 1; link(gb)[DIRECTION] = 3;         // the shield, towards him and away from him
  blow(HURTS, 4); frame();
  assert(!link(gb)[DAMAGE_TO_APPLY]);
  link(gb)[DIRECTION] = 1; blow(HURTS, 4); frame();
  assert(link(gb)[DAMAGE_TO_APPLY]);
  begin(); blow(BLOWS, 0); frame();
  assert(blown == 1);

  for (int k = 0; k < 200; k++) {               // a hard blow and a knockout: 1 to 30 in all, never more than he has
    begin(); rupees = k % 40;
    int had = rupees;
    blow(HURTS, 8); frame();
    int first = had - rupees;
    assert(first >= (had ? 1 : 0) && first <= 10);
    W8(wLinkHealth) = 0; frame();
    int lost = had - rupees, lying = 0;
    assert(rupees >= 0 && lost <= 30 && lost >= (had < 10 ? had : 10));
    frame();
    for (int d = 0; d < DROPS_MAX; d++) for (int i = 0; i < drops[d].n; i++) lying += drops[d].value[i];
    assert(lying == lost);
  }
  begin();                                      // two ask for the same piece, he answers while his own game stands still: the first has it
  blow(HURTS, 8); frame(); frame();
  uint8_t number = drops[0].number;
  sent_n = 0;
  coop_pvp_event((uint8_t[NET_EVENT_BYTES]){E_PVP, CLAIM, 2, number, 0}, 3);
  coop_pvp_event((uint8_t[NET_EVENT_BYTES]){E_PVP, CLAIM, 2, number, 0}, 1);
  assert(sent_n == 1 && sent[0][1] == TAKEN && sent[0][5] == 3 && drops[0].gone[0]);
  puts("coop_pvp ok");
  return 0;
}
