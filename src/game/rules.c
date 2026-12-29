#include "game/rules.h"
#include "game/coop_world.h"
#include "game/difficulty.h"
#include "game/game.h"
#include "game/loadout.h"
#include "game/rando.h"
#include "game/rush.h"
#include "game/stats.h"
#include <stdio.h>
#include <string.h>

enum { T_HEARTS = 0x29, LOOSE_HEARTS = 0x08, BOUGHT_HEARTS = 0x0c, HEART_PRICE = 10, PART_DROP = 1, DROP_FAIRY = 0, DROP_HEART = 1, DROP_RUPEE = 2, DROP_5_RUPEES = 3, MOST_HEALTH = 64 };
enum { SND_RUPEE = 0x61, SND_FAIRY = 0x8c, SND_DING = 0xc8, SND_POOF = 0x98, SND_ERROR = 0x5a };

bool rule_on(int rule) { return gDifficulty.rules & rule; }

// --- hero mode --------------------------------------------------------------------------------------

static struct { bool refund, told; } hero;
void rules_treasure(GB *gb, uint8_t *id, uint8_t *param) {
  (void)gb;
  if (!rule_on(RULE_HERO) || *id != T_HEARTS || !*param || *param > BOUGHT_HEARTS) return;
  if (*param > LOOSE_HEARTS) hero.refund = true;
  *param = 0;
}
static void no_loose_hearts(GB *gb) {
  for (int i = 0; i < 16; i++) {
    uint8_t *o = &gb->wram[1][i << 8 | 0xc0];
    if (o[0] && o[1] == PART_DROP && o[2] == DROP_HEART) memset(o, 0, 64);
  }
}
static int rupees(GB *gb) { uint8_t lo = mem_rd(gb, wNumRupees), hi = mem_rd(gb, (uint16_t)(wNumRupees + 1)); return (lo & 15) + (lo >> 4) * 10 + (hi & 15) * 100; }
static void add_rupees(GB *gb, int by) {
  int n = rupees(gb) + by;
  if (n > 999) n = 999;
  mem_wr(gb, wNumRupees, (uint8_t)(n / 10 % 10 << 4 | n % 10));
  mem_wr(gb, (uint16_t)(wNumRupees + 1), (uint8_t)(n / 100));
  W8(wStatusBarNeedsRefresh) = 0xff;
}

// --- one bar for all --------------------------------------------------------------------------------

// The host's health is the one that counts. Whoever is hurt or healed tells it to all at once, and they do the same; what that leaves apart, by
// different rounding or because someone sat in a menu, the host puts right: it says how things stand together with how many
// of each player's changes that has in it, and who has told nothing since takes it over. All get the hearts of whoever has most.
// E_HEARTS: 1, how much (signed), the hearts with their pieces, 1 for a last blow, the number of the change (2 bytes) | 2, health, the hearts, then two bytes for each player.
enum { CHANGE = 1, STANDS = 2, EVERY = 90, LAST_BLOW = 1, FIND_FRAMES = 180 };
static struct {
  bool known, dead;
  int health, world, owed, kill, most;  // owed: the others' changes that are not applied yet; most: the hearts of whoever has most
  uint16_t told, heard[NET_PLAYERS + 1], waiting[NET_PLAYERS + 1];              // the numbers of the last changes: ours, theirs that are in our health, theirs that came
  bool stands, greet;                   // greet: the host is to hear which number we are at
  int stands_health, since, said, less;         // less: for how long we have had fewer hearts
  uint32_t with;
} bar;

static int hearts(GB *gb) { return W8(wLinkMaxHealth) + (W8(wNumHeartPieces) & 7); }

void rules_hearts_event(const uint8_t e[NET_EVENT_BYTES], int from) {
  if (from < 1 || from > NET_PLAYERS) return;
  int most = e[3] > MOST_HEALTH + 3 ? 0 : e[3];
  if (e[1] == CHANGE) {
    bar.owed += (int8_t)e[2];
    bar.waiting[from] = (uint16_t)(e[5] | e[6] << 8);
    if (e[4] & LAST_BLOW) bar.kill = 1;
  } else if (e[1] == STANDS && from == 1 && gPlayer > 1) {
    uint16_t in_it = (uint16_t)(e[4 + gPlayer * 2] | e[5 + gPlayer * 2] << 8);
    bar.stands = in_it == bar.told;
    bar.stands_health = e[2];
  }
  if (most > bar.most) bar.most = most;
}

static void tell_change(GB *gb, int by, bool last) {
  uint8_t e[NET_EVENT_BYTES] = {E_HEARTS, CHANGE, (uint8_t)(int8_t)(by > 127 ? 127 : by < -127 ? -127 : by), (uint8_t)hearts(gb), last ? LAST_BLOW : 0, (uint8_t)(bar.told + 1), (uint8_t)((bar.told + 1) >> 8)};
  if (net_send_event(e)) { bar.told++; bar.stands = bar.greet = false; }
}
static void tell_stands(GB *gb) {
  uint8_t e[NET_EVENT_BYTES] = {E_HEARTS, STANDS, W8(wLinkHealth), (uint8_t)hearts(gb)};
  for (int p = 2; p <= NET_PLAYERS; p++) { e[4 + p * 2] = (uint8_t)bar.heard[p]; e[5 + p * 2] = (uint8_t)(bar.heard[p] >> 8); }
  if (net_send_event(e)) { bar.since = 0; bar.said = W8(wLinkHealth) << 8 | hearts(gb); }
}

void rules_health_set(GB *gb) { if (bar.known) { bar.health = W8(wLinkHealth); bar.dead = false; bar.owed = bar.kill = 0; } }

static void one_bar(GB *gb, uint32_t with) {
  int now = W8(wLinkHealth) > MOST_HEALTH ? MOST_HEALTH : W8(wLinkHealth), world = game_seasons != 0;
  bool alive = now && !W8(wLinkDeathTrigger);
  if (with & ~bar.with) bar.since = EVERY;
  if (gPlayer > 1 && with & ~bar.with & 1u << 1) bar.greet = true;              // he may have begun anew, or we have
  bar.with = with;
  if (!bar.known || bar.world != world || !with) {              // what he brought from the other world is no change
    bar.known = true;
    bar.world = world;
    bar.health = now;
    bar.dead = !alive;
    if (!with) { bar.owed = bar.kill = bar.most = 0; bar.stands = false; memset(bar.waiting, 0, sizeof bar.waiting); memset(bar.heard, 0, sizeof bar.heard); bar.told = 0; }
    return;
  }
  if (bar.dead) {                       // the game puts him back on his feet: with as much as it likes
    if (!alive) return;
    bar.dead = false;
    bar.health = now;
    bar.owed = bar.kill = 0;            // what fell on him when he was down already
    if (bar.stands && !bar.stands_health) bar.stands = false;
    bar.since = EVERY;
  } else if (now != bar.health) {
    tell_change(gb, now - bar.health, !alive);
    bar.health = now;
  }
  if (!alive) { bar.dead = true; bar.stands = false; if (gPlayer == 1) tell_stands(gb); return; }
  if (!loadout_can_take(gb)) return;
  // a piece that one has found may be on its way to us as a find of its own: that comes first, or it would count twice
  if (bar.most <= hearts(gb)) bar.less = 0;
  else if (loadout_can_give(gb) && ++bar.less > FIND_FRAMES) {
    bar.less = 0;
    int most = bar.most;
    W8(wLinkMaxHealth) = (uint8_t)(most & ~3);
    W8(wNumHeartPieces) = most & 3;
    W8(wStatusBarNeedsRefresh) = 0xff;
  }
  int max = W8(wLinkMaxHealth), want = now;
  if (bar.owed || bar.kill) {
    want = now + bar.owed;
    if (bar.kill) want = 0;
    bar.owed = bar.kill = 0;
  }
  memcpy(bar.heard, bar.waiting, sizeof bar.heard);
  if (bar.greet) tell_change(gb, 0, false);
  if (gPlayer > 1 && bar.stands) { want = bar.stands_health; bar.stands = false; }
  if (want > max) want = max;
  if (want < 4 && now >= want && rush_safe()) want = now < 4 ? now : 4;         // a blow from the fight before that comes late
  if (want < 0) want = 0;
  if (want != now) {
    W8(wLinkHealth) = (uint8_t)want;    // the game sees to the rest: the potion, or his end
    if (want < now) { enum { SND_DAMAGE_LINK = 0x5f }; coop_sound(gb, SND_DAMAGE_LINK); }
    W8(wStatusBarNeedsRefresh) = 0xff;
    bar.health = want;
  }
  if (gPlayer == 1 && (++bar.since > EVERY || bar.said != (W8(wLinkHealth) << 8 | hearts(gb)))) tell_stands(gb);
}

// --- chaos ------------------------------------------------------------------------------------------

enum { SPEED_FRAMES = 600, MIRROR_FRAMES = 480, RAIN_DROPS = 16, RAIN_EVERY = 9 };
static struct { int what, rain, mirror, wait; bool trip, asked; } chaos = {.what = -1};
static const char *said[2];
static uint32_t dice;

static uint32_t roll(void) { dice = dice * 1664525u + 1013904223u; return dice >> 8; }
static uint32_t mixed_up(uint32_t v) { v ^= v >> 16; v *= 0x7feb352du; v ^= v >> 15; v *= 0x846ca68bu; return v ^ v >> 16; }
// How many chests lie between one event and the next: from the run and the count, so that in a race it is the same for all.
static int chests_to(int events) { return 10 + (int)(mixed_up(rando_id() * 31u + (uint32_t)events * 7919u + 5u) % 6); }

void rules_chest(GB *gb) {
  (void)gb;
  int at = stats_chest();
  if (!rule_on(RULE_CHAOS) || at < chests_to(stats()->chaos)) return;
  dice = mixed_up(rando_id() + (uint32_t)stats()->chaos * 104729u);
  chaos.what = (int)(roll() % CHAOS_EVENTS);
  chaos.wait = 30;
  stats_chaos();
}
void rules_chaos(ChaosEvent what) { chaos.what = what; chaos.wait = 0; }

uint8_t rules_joy(uint8_t joy) {
  if (!chaos.mirror) return joy;
  uint8_t dirs = JOY_LEFT | JOY_RIGHT | JOY_UP | JOY_DOWN;
  return (uint8_t)((joy & ~dirs) | (joy & JOY_LEFT ? JOY_RIGHT : 0) | (joy & JOY_RIGHT ? JOY_LEFT : 0) | (joy & JOY_UP ? JOY_DOWN : 0) | (joy & JOY_DOWN ? JOY_UP : 0));
}

static bool somewhere(GB *gb, int near_, int far_, uint8_t *y, uint8_t *x) {
  const uint8_t *link = &gb->wram[1][w1Link_enabled & 0xfff];
  for (int k = 0; k < 40; k++) {
    int dy = (int)(roll() % (2 * far_ + 1)) - far_, dx = (int)(roll() % (2 * far_ + 1)) - far_, at_y = link[0x0b] + dy, at_x = link[0x0d] + dx;
    if (dy * dy + dx * dx < near_ * near_ || at_y < 0x18 || at_x < 0x18 || at_y > W8(wRoomHeight) * 8 - 0x18 || at_x > W8(wRoomWidth) * 8 - 0x18 || !coop_can_stand(gb, at_y, at_x)) continue;
    *y = (uint8_t)at_y;
    *x = (uint8_t)at_x;
    return true;
  }
  return false;
}
static uint8_t *room_for(GB *gb, uint8_t page) {
  for (int i = 0; i < 16; i++) if (!gb->wram[1][i << 8 | page]) { uint8_t *o = &gb->wram[1][i << 8 | page]; memset(o, 0, 64); return o; }
  return NULL;
}
static void drop(GB *gb, uint8_t what) {
  uint8_t y, x, *o;
  if (!somewhere(gb, 0, 44, &y, &x) || !(o = room_for(gb, 0xc0))) return;
  o[0] = 1;
  o[1] = PART_DROP;
  o[2] = what;
  o[0x0b] = y;
  o[0x0d] = x;
  o[0x0f] = (uint8_t)-0x38;
}
static bool enemies(GB *gb) {
  enum { KEESE = 0x32 };
  int n = 0;
  for (int k = 0; k < 2; k++) {
    uint8_t y, x, *o;
    if (!somewhere(gb, 28, 56, &y, &x) || !(o = room_for(gb, 0x80))) break;
    o[0] = 1;
    o[1] = KEESE;
    o[0x0b] = y;
    o[0x0d] = x;
    W8(wNumEnemies)++;                  // as it goes down again with each that falls
    n++;
  }
  return n > 0;
}

static void say(const char *de, const char *en) { said[0] = en; said[1] = de; }
static void happen(GB *gb, bool can_travel) {
  int what = chaos.what;
  chaos.what = -1;
  bool side_view = W8(wTilesetFlags) & 0x20;
  if (what == CHAOS_TRIP && !can_travel) what = CHAOS_MIRROR;
  if ((what == CHAOS_RAIN || what == CHAOS_ENEMY) && side_view) what = CHAOS_FAIRY;
  if (what == CHAOS_ENEMY && !enemies(gb)) what = CHAOS_SPEED;
  switch (what) {
  case CHAOS_RAIN: chaos.rain = RAIN_DROPS * RAIN_EVERY; coop_sound(gb, SND_DING); say("Chaos-Truhe: Es regnet Rubine!", "Chaos chest: it rains rupees!"); break;
  case CHAOS_FAIRY: W8(wLinkHealth) = W8(wLinkMaxHealth); W8(wStatusBarNeedsRefresh) = 0xff; coop_sound(gb, SND_FAIRY); say("Chaos-Truhe: Eine Fee heilt dich ganz!", "Chaos chest: a fairy heals you completely!"); break;
  case CHAOS_SPEED: mem_wr(gb, wPegasusSeedCounter, SPEED_FRAMES & 0xff); mem_wr(gb, (uint16_t)(wPegasusSeedCounter + 1), SPEED_FRAMES >> 8); coop_sound(gb, SND_DING); say("Chaos-Truhe: Schnell wie der Wind!", "Chaos chest: fast as the wind!"); break;
  case CHAOS_MIRROR: chaos.mirror = MIRROR_FRAMES; coop_sound(gb, SND_ERROR); say("Chaos-Truhe: Alles verkehrt herum, 8 Sekunden lang!", "Chaos chest: everything is the wrong way round for 8 seconds!"); break;
  case CHAOS_ENEMY: coop_sound(gb, SND_POOF); say("Chaos-Truhe: Da war noch jemand drin!", "Chaos chest: somebody else was in there!"); break;
  case CHAOS_TRIP: chaos.trip = true; say("Chaos-Truhe: Ab in die andere Welt!", "Chaos chest: off to the other world!"); break;
  }
  fprintf(stderr, "chaos: event %d\n", what);
}
bool rules_wants_trip(void) { bool t = chaos.trip; chaos.trip = false; return t; }

// --- all of it --------------------------------------------------------------------------------------

void rules_reset(void) {
  memset(&bar, 0, sizeof bar);
  memset(&chaos, 0, sizeof chaos);
  memset(&hero, 0, sizeof hero);
  chaos.what = -1;
  said[0] = said[1] = NULL;
}

const char *rules_message(bool german) {
  const char *s = said[german];
  said[0] = said[1] = NULL;
  return s;
}

void rules_frame(GB *gb, uint32_t together, bool can_travel) {
  if (chaos.mirror) chaos.mirror--;
  if (!threads_parked(gb)) return;                      // the game is behind with this frame: what happened in it is seen in the next one
  if (!loadout_file_running(gb)) { bar.known = false; return; }
  if (rule_on(RULE_HERO)) {
    no_loose_hearts(gb);
    if (hero.refund && loadout_can_give(gb)) {
      hero.refund = false;
      add_rupees(gb, HEART_PRICE);
      say("Heldenmodus: Gekaufte Herzen heilen nicht, 10 Rubine zurück", "Hero mode: bought hearts don't heal, 10 rupees back");
    }
  }
  one_bar(gb, rule_on(RULE_HEARTS) ? together : 0);
  if (chaos.rain && loadout_can_give(gb)) if (chaos.rain-- % RAIN_EVERY == 0) { drop(gb, roll() % 4 ? DROP_RUPEE : DROP_5_RUPEES); if (chaos.rain % 27 == 0) coop_sound(gb, SND_RUPEE); }
  if (chaos.what >= 0 && loadout_can_give(gb) && !W8(wDisabledObjects) && --chaos.wait <= 0) happen(gb, can_travel);
}
