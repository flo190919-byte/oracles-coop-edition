#include "game/rush.h"
#include "game/race.h"
#include "game/coop_world.h"
#include "game/cross_items.h"
#include "game/finale.h"
#include "game/game.h"
#include "game/loadout.h"
#include "game/pictures.h"
#include "game/rando.h"
#include "game/rings.h"
#include "game/rules.h"
#include "game/stats.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// room and place: where Link begins, on firm ground and away from the boss. also: a second room of the same fight. needs: what nobody gets
// through without, lent for the fight to whoever has not chosen it.
enum { N_LAUNCHER = 1, N_HOOK = 2, N_CANE = 4, N_GLOVES = 8, N_BOOMERANG = 16, N_ROD = 32, N_GLOVE = 64 };
typedef struct { bool seasons; uint8_t group, room, place, also; const char *name; uint8_t needs; } Fight;
// Four acts, from the first dungeon's to the last.
static const Fight acts[RUSH_FIGHTS] = {
  {true, 4, 0x12, 0x97, 0, "Aquamentus"}, {true, 4, 0x29, 0x97, 0, "Dodongo"}, {true, 4, 0x53, 0x97, 0, "Mothula"}, {false, 4, 0x13, 0x97, 0, "Pumpkin Head"}, {false, 6, 0x2b, 0x92, 0, "Head Thwomp"},
  {false, 4, 0x4a, 0x97, 0, "Shadow Hag", N_LAUNCHER}, {false, 4, 0x6b, 0x97, 0, "Eyesoar", N_HOOK}, {false, 4, 0xbf, 0x97, 0, "Smog", N_CANE}, {true, 4, 0x5f, 0x97, 0, "Gohma", N_LAUNCHER}, {true, 4, 0x8c, 0x97, 0, "Digdogger", N_GLOVES},
  {true, 4, 0xd5, 0x97, 0, "Manhandla", N_BOOMERANG}, {true, 5, 0x50, 0x87, 0, "Gleeok"}, {true, 5, 0x64, 0x97, 0, "Medusa Head", N_LAUNCHER}, {false, 5, 0x36, 0x57, 0x2d, "Octogon", N_LAUNCHER}, {false, 5, 0x62, 0x97, 0, "Plasmarine", N_HOOK}, {false, 5, 0x78, 0x97, 0, "Ramrock", N_LAUNCHER | N_GLOVE},
  {false, 4, 0xd4, 0x97, 0, "Veran"}, {true, 5, 0x91, 0x97, 0, "Onox", N_ROD}, {true, 5, 0x9e, 0x97, 0, "Twinrova & Ganon", N_LAUNCHER}};
static const uint8_t act_ends[] = {5, 10, 16, RUSH_FIGHTS};
static int act_of(int fight) { int a = 0; while (a < 3 && fight >= act_ends[a]) a++; return a + 1; }

// The runs of 1.2.0 go on as they were begun: one game after the other, with everything from the start.
static const Fight plain[RUSH_FIGHTS] = {
  {false, 4, 0x13, 0x97, 0, "Pumpkin Head"}, {false, 6, 0x2b, 0x92, 0, "Head Thwomp"}, {false, 4, 0x4a, 0x97, 0, "Shadow Hag"}, {false, 4, 0x6b, 0x97, 0, "Eyesoar"},
  {false, 4, 0xbf, 0x97, 0, "Smog"}, {false, 5, 0x36, 0x57, 0x2d, "Octogon"}, {false, 5, 0x62, 0x97, 0, "Plasmarine"}, {false, 5, 0x78, 0x97, 0, "Ramrock"}, {false, 4, 0xd4, 0x97, 0, "Veran"},
  {true, 4, 0x12, 0x97, 0, "Aquamentus"}, {true, 4, 0x29, 0x97, 0, "Dodongo"}, {true, 4, 0x53, 0x97, 0, "Mothula"}, {true, 4, 0x5f, 0x97, 0, "Gohma"},
  {true, 4, 0x8c, 0x97, 0, "Digdogger"}, {true, 4, 0xd5, 0x97, 0, "Manhandla"}, {true, 5, 0x50, 0x87, 0, "Gleeok"}, {true, 5, 0x64, 0x97, 0, "Medusa Head"}, {true, 5, 0x91, 0x97, 0, "Onox"},
  {true, 5, 0x9e, 0x97, 0, "Twinrova & Ganon"}};
#define fights (rush.old ? plain : acts)
#define VERAN (rush.old ? 8 : 16)
enum { ONOX = 17, LAST = 18, WON_FRAMES = 200, LOST_FRAMES = 150, HEARTS = 14, BEATEN = 0x80, ENEMY = 0x80, PATIENCE = 420, START_HEARTS = 5, MOST_HEARTS = 16, REST = 8 };
enum { STANDS, FALLEN, OVER, DEATH_FRAMES = 240, GONE_FRAMES = 1800, DOWN_AT = 6 };               // GONE_FRAMES: how long the fallen wait for those who lost the connection

typedef struct {
  uint8_t hearts, health, sword, bombs, worn, box[RING_BOX];
  bool launcher, cape, boomerang, cane, blue, red, potion;
  uint64_t rings;
} Gear;
static struct {
  bool on, old;
  char path[1300];
  int at, won, away, waited, settled;            // won: frames since the boss of now fell; away: how long Link has been elsewhere
  bool there, trip, asked;              // there: he has stood before this one
  uint32_t with;
  int told, ahead;              // ahead: how far another player is
  bool news;
  Gear gear;
  uint8_t mine;                 // containers among the rewards taken by us
  struct { bool known; uint8_t at, taken, hearts, down; } peer[NET_PLAYERS + 1];
  int taken;                    // rewards: as many as bosses, or it is time to choose
  bool fitted, world, lent;     // fitted: this world's Link has what the run says; lent: something of it only for now
  int empty;                    // for how long he has had no bombs or seeds
  int nowhere;                  // for how long no place was found there
  bool unsaved;
  int down, down_for;           // STANDS, FALLEN: out until the others have won this fight, OVER: the run is lost; and for how many frames
  int gone;                     // for how long nobody was there who could still win it
  bool through;                 // the others beat the last one while he lay there; told once
  bool met;                     // others have been here since the program began
  bool calm;                    // he was taken to where the podiums are to be
  bool fell_here;               // the last boss fell in our game, in the room Link is in
  struct { bool known, up; uint8_t group, room, at[3]; uint8_t offer[3], under[3]; int wait, round; bool others; char got[2][48]; } spot;     // the podiums: the place, and what lies on them; others: we wait for the other players; got: what he took
  int near;                     // the one Link stands before, -1
  bool held, ours;               // the A button: down; and that press was for a podium
  int press;                    // for how long that one is still waiting to be used
  uint8_t bag_b[2];             // what was in his left hand before a loan took its place
} rush = {.near = -1};

bool rush_on(void) { return rush.on && rando_on(); }
int rush_at(void) { return rush.at; }
const char *rush_name(int fight) { return fight >= 0 && fight < RUSH_FIGHTS ? fights[fight].name : ""; }
bool rush_in_seasons(int fight) { return fight >= RUSH_FIGHTS || fights[fight < 0 ? 0 : fight].seasons; }

static void store(void) { rush.unsaved = true; }              // once a frame at most, by rush_frame
static void write_down(void) {
  if (!rush.unsaved) return;
  rush.unsaved = false;
  FILE *f = rush.path[0] ? fopen(rush.path, "w") : NULL;
  if (!f) return;
  const Gear *g = &rush.gear;
  fprintf(f, "%d\n", rush.at);
  if (!rush.old) {
    fprintf(f, "%d %d %d\n%d %d %d %d %d %d %d %d %d %d %d %d %llu\n%d %d %d %d %d\n", rush.taken, 0, rush.mine, g->hearts, g->health, g->sword, g->bombs, g->launcher, g->cape, g->boomerang, g->cane, g->blue, g->red, g->potion, g->worn, (unsigned long long)g->rings,
            g->box[0], g->box[1], g->box[2], g->box[3], g->box[4]);
    for (int p = 1; p <= NET_PLAYERS; p++) fprintf(f, "%d\n", rush.peer[p].hearts);
    fprintf(f, "%d\n", rush.down);
  }
  fclose(f);
}
void rush_load(const char *dir) {
  write_down();
  memset(&rush, 0, sizeof rush);
  rush.near = -1;
  if (!rando_on() || rando_run()->mode != RANDO_RUSH) return;
  rush.on = true;
  rush.old = !(rando_run()->options & RANDO_CROSS);
  rush.gear = (Gear){.hearts = START_HEARTS, .health = START_HEARTS * 4, .sword = 1, .worn = RING_NONE, .box = {RING_NONE, RING_NONE, RING_NONE, RING_NONE, RING_NONE}};
  snprintf(rush.path, sizeof rush.path, "%srush.txt", dir);
  FILE *f = fopen(rush.path, "r");
  if (!f) return;
  if (fscanf(f, "%d", &rush.at) != 1 || rush.at < 0 || rush.at > RUSH_FIGHTS) rush.at = 0;
  int v[12], t, b, m, box[RING_BOX];
  unsigned long long rings;
  bool ok = !rush.old && fscanf(f, "%d %d %d", &t, &b, &m) == 3;            // b: what a try had begun with, up to 1.2.2
  for (int i = 0; i < 12 && ok; i++) ok = fscanf(f, "%d", &v[i]) == 1 && v[i] >= 0 && v[i] < 256;
  ok = ok && fscanf(f, "%llu", &rings) == 1;
  for (int i = 0; i < RING_BOX && ok; i++) ok = fscanf(f, "%d", &box[i]) == 1;
  if (ok && v[0] >= START_HEARTS && v[0] <= MOST_HEARTS && v[2] >= 1 && v[2] <= 3 && v[3] <= 2) {
    rush.gear = (Gear){.hearts = (uint8_t)v[0], .health = (uint8_t)v[1], .sword = (uint8_t)v[2], .bombs = (uint8_t)v[3], .launcher = v[4], .cape = v[5], .boomerang = v[6], .cane = v[7], .blue = v[8], .red = v[9], .potion = v[10], .worn = (uint8_t)v[11], .rings = rings};
    for (int i = 0; i < RING_BOX; i++) rush.gear.box[i] = (uint8_t)box[i];
    rush.mine = (uint8_t)m;
    rush.taken = t < 0 ? 0 : t > rush.at ? rush.at : t;
    int p = 1;
    while (p <= NET_PLAYERS && fscanf(f, "%d", &t) == 1) rush.peer[p++].hearts = (uint8_t)t;
    if (p > NET_PLAYERS && fscanf(f, "%d", &t) == 1 && t >= STANDS && t <= OVER) rush.down = t;           // since 1.2.3
  } else if (!rush.old) rush.at = 0;    // not whole: from the first
  fclose(f);
}

static bool owned(GB *gb, uint8_t t) { return mem_rd(gb, (uint16_t)(wObtainedTreasureFlags + t / 8)) >> (t % 8) & 1; }
static void bring(GB *gb, uint8_t t, uint8_t param) { if (!owned(gb, t)) coop_world_give(gb, t, param, 0xff); }

// All a fight can ask for, once for each world, and what is used up every time.
static void outfit(GB *gb) {
  bring(gb, 0x05, 2);                   // sword, shield, bombs, bracelet, boomerang, feather, satchel and its seeds
  bring(gb, 0x01, 2);
  bring(gb, 0x03, 0x10);
  bring(gb, 0x16, 2);
  bring(gb, 0x06, 2);
  bring(gb, 0x17, 2);
  bring(gb, 0x19, 1);
  for (uint8_t s = 0x20; s <= 0x24; s++) bring(gb, s, 0x20);
  bring(gb, 0x2e, 0);                   // flippers
  if (game_seasons) {
    bring(gb, 0x08, 0);                 // magnetic gloves
    bring(gb, 0x13, 2);                 // slingshot
    bring(gb, 0x07, 0);                 // the rod
    W8(wSlingshotLevel) = 2;
    W8(wBoomerangLevel) = W8(wFeatherLevel) = 2;
  } else {
    bring(gb, 0x0a, 2);                 // switch hook, cane, shooter, mermaid suit
    bring(gb, 0x04, 0);
    bring(gb, 0x0f, 0);
    bring(gb, 0x4a, 0);
    W8(wSwitchHookLevel) = W8(wBraceletLevel) = 2;
  }
  if (W8(wSwordLevel) < 2) W8(wSwordLevel) = 2;
  if (W8(wShieldLevel) < 2) W8(wShieldLevel) = 2;
  W8(wSeedSatchelLevel) = 2;
  W8(wMaxBombs) = W8(wNumBombs) = 0x30;
  for (int i = 0; i < 5; i++) mem_wr(gb, (uint16_t)(wNumEmberSeeds + i), 0x50);
  if (W8(wLinkMaxHealth) < HEARTS * 4) W8(wLinkMaxHealth) = HEARTS * 4;
  W8(wLinkHealth) = W8(wLinkMaxHealth);
  // the sword in his hand; the rest he takes himself
  if (W8(wInventoryA) != 0x05 && W8(wInventoryB) != 0x05) for (int i = 0; i < 16; i++) {
    uint16_t at = (uint16_t)(wInventoryStorage + i);
    if (mem_rd(gb, at) == 0x05) { mem_wr(gb, at, W8(wInventoryA)); W8(wInventoryA) = 0x05; break; }
  }
  W8(wStatusBarNeedsRefresh) = 0xff;
}

// --- what the run says he has ------------------------------------------------------------------------

enum { T_SHIELD = 0x01, T_BOMBS = 0x03, T_CANE = 0x04, T_SWORD = 0x05, T_BOOMERANG = 0x06, T_ROD = 0x07, T_GLOVES = 0x08, T_HOOK = 0x0a, T_SHOOTER = 0x0f, T_SLINGSHOT = 0x13, T_BRACELET = 0x16, T_FEATHER = 0x17, T_SATCHEL = 0x19,
       T_EMBER = 0x20, T_SCENT = 0x21, T_PEGASUS = 0x22, T_FLIPPERS = 0x2e, T_POTION = 0x2f, T_SUIT = 0x4a };
enum { SND_FILLED_HEART = 0x8b, SND_GET = 0x4c, SND_APPEAR = 0x98 };

static void take_away(GB *gb, uint8_t t) {
  uint16_t at = (uint16_t)(wObtainedTreasureFlags + t / 8);
  mem_wr(gb, at, (uint8_t)(mem_rd(gb, at) & ~(1u << t % 8)));
  if (t >= LOADOUT_ITEMS) return;
  if (W8(wInventoryA) == t) W8(wInventoryA) = 0;
  if (W8(wInventoryB) == t) W8(wInventoryB) = 0;
  for (int i = 0; i < 16; i++) if (mem_rd(gb, (uint16_t)(wInventoryStorage + i)) == t) mem_wr(gb, (uint16_t)(wInventoryStorage + i), 0);
}
static void set_thing(GB *gb, uint8_t t, bool have, uint8_t param) {
  if (!have) { take_away(gb, t); return; }
  if (!owned(gb, t)) coop_world_give(gb, t, param, 0xff);
  if (t < LOADOUT_ITEMS) loadout_put_item(gb, t);
}
// Into the left hand, or the right one when the sword is not in it; what was there goes to where this one came from.
static void to_hand(GB *gb, uint8_t t) {
  if (!t || W8(wInventoryA) == t || W8(wInventoryB) == t) return;
  for (int i = 0; i < 16; i++) {
    uint16_t at = (uint16_t)(wInventoryStorage + i);
    if (mem_rd(gb, at) != t) continue;
    CrossHand *ours = &gCross[game_seasons ? 1 : 0][HAND_B];
    if (ours->item) cross_equip(gb, HAND_B, 0, 0);
    uint16_t hand = W8(wInventoryB) == T_SWORD && W8(wInventoryA) != T_SWORD ? wInventoryA : wInventoryB;
    mem_wr(gb, at, mem_rd(gb, hand));
    mem_wr(gb, hand, t);
    return;
  }
}
static uint8_t bcd(int n) { return (uint8_t)(n / 10 << 4 | n % 10); }
static uint8_t launcher(void) { return game_seasons ? T_SLINGSHOT : T_SHOOTER; }
static bool shared_bar(void) { return rule_on(RULE_HEARTS) && rush.with; }
static int hearts(void) {
  int n = rush.gear.hearts;
  if (rule_on(RULE_HEARTS)) for (int p = 1; p <= NET_PLAYERS; p++) if (p != gPlayer) n += rush.peer[p].hearts;
  return n > MOST_HEARTS ? MOST_HEARTS : n;
}

static void set_health(GB *gb, int to) {
  W8(wLinkMaxHealth) = (uint8_t)(hearts() * 4);
  W8(wNumHeartPieces) = 0;
  if (to > hearts() * 4) to = hearts() * 4;
  if (to < 4) to = 4;
  W8(wLinkHealth) = rush.gear.health = (uint8_t)to;
  rules_health_set(gb);
  W8(wStatusBarNeedsRefresh) = 0xff;
}

// Exactly what he has chosen, and what is lent for this fight: no less, and no more.
static void fit_out(GB *gb, uint8_t needs) {
  const Gear *g = &rush.gear;
  bool s = game_seasons;
  int w = s ? 1 : 0;
  set_thing(gb, T_SWORD, true, 1);
  set_thing(gb, T_SHIELD, true, 1);
  set_thing(gb, T_FEATHER, true, 1);
  set_thing(gb, T_BRACELET, true, 1);
  set_thing(gb, T_BOMBS, true, 0x10);
  set_thing(gb, T_SATCHEL, true, 1);
  set_thing(gb, T_EMBER, true, 0x20);
  set_thing(gb, T_PEGASUS, true, 0x20);
  set_thing(gb, T_SCENT, g->launcher, 0x20);
  set_thing(gb, 0x23, false, 0);
  set_thing(gb, 0x24, false, 0);
  if (W8(wSatchelSelectedSeeds) >= 5 || !owned(gb, (uint8_t)(T_EMBER + W8(wSatchelSelectedSeeds)))) W8(wSatchelSelectedSeeds) = 0;
  if (W8(wShooterSelectedSeeds) >= 5 || !owned(gb, (uint8_t)(T_EMBER + W8(wShooterSelectedSeeds)))) W8(wShooterSelectedSeeds) = 0;
  set_thing(gb, T_FLIPPERS, true, 0);
  set_thing(gb, launcher(), g->launcher || needs & N_LAUNCHER, 1);
  set_thing(gb, T_POTION, g->potion, 1);
  set_thing(gb, 0x15, false, 0);
  W8(wSwordLevel) = g->sword;
  W8(wShieldLevel) = 1;
  W8(wSeedSatchelLevel) = 1;
  uint8_t loan = needs & N_LAUNCHER && !g->launcher ? launcher() : 0;
  if (s) {
    set_thing(gb, T_GLOVES, needs & N_GLOVES, 0);
    set_thing(gb, T_ROD, needs & N_ROD, 0);
    set_thing(gb, T_BOOMERANG, g->boomerang || needs & N_BOOMERANG, 2);
    W8(wSlingshotLevel) = g->launcher || needs & N_LAUNCHER ? 1 : 0;
    W8(wBoomerangLevel) = g->boomerang || needs & N_BOOMERANG ? 2 : 0;
    W8(wFeatherLevel) = g->cape ? 2 : 1;
    if (needs & N_GLOVES) loan = T_GLOVES;
    if (needs & N_ROD) loan = T_ROD;
    if (needs & N_BOOMERANG && !g->boomerang) loan = T_BOOMERANG;
  } else {
    set_thing(gb, T_SUIT, true, 0);
    set_thing(gb, T_BOOMERANG, false, 0);
    set_thing(gb, T_HOOK, needs & N_HOOK, 2);
    set_thing(gb, T_CANE, g->cane || needs & N_CANE, 0);
    W8(wSwitchHookLevel) = needs & N_HOOK ? 2 : 0;
    W8(wBraceletLevel) = needs & N_GLOVE ? 2 : 1;
    if (needs & N_HOOK) loan = T_HOOK;
    if (needs & N_CANE && !g->cane) loan = T_CANE;
  }
  rush.lent = loan || needs & N_GLOVE;
  for (int h = 0; h < HANDS; h++) if (gCross[w][h].item && !rush_has(!s, gCross[w][h].item)) cross_equip(gb, h, 0, 0);
  // the sword in the right hand, and what is lent in the left; after that what was there before
  if (!W8(wInventoryA) && !gCross[w][HAND_A].item) {
    if (W8(wInventoryB) == T_SWORD) W8(wInventoryB) = 0;
    else for (int i = 0; i < 16; i++) if (mem_rd(gb, (uint16_t)(wInventoryStorage + i)) == T_SWORD) mem_wr(gb, (uint16_t)(wInventoryStorage + i), 0);
    W8(wInventoryA) = T_SWORD;
  }
  if (loan) { if (!rush.bag_b[w]) rush.bag_b[w] = W8(wInventoryB); to_hand(gb, loan); }
  else if (!W8(wInventoryB) && !gCross[w][HAND_B].item) { to_hand(gb, rush.bag_b[w] && owned(gb, rush.bag_b[w]) ? rush.bag_b[w] : T_FEATHER); rush.bag_b[w] = 0; }
  W8(wMaxBombs) = W8(wNumBombs) = bcd(10 + 10 * g->bombs);
  for (int i = 0; i < 5; i++) mem_wr(gb, (uint16_t)(wNumEmberSeeds + i), owned(gb, (uint8_t)(T_EMBER + i)) ? 0x20 : 0);
  // the rings are in the box already
  W8(wRingBoxLevel) = 3;
  for (int i = 0; i < 8; i++) mem_wr(gb, (uint16_t)(wRingsObtained + i), (uint8_t)(g->rings >> i * 8));
  for (int i = 0; i < RING_BOX; i++) mem_wr(gb, (uint16_t)(wRingBoxContents + i), g->box[i]);
  W8(wActiveRing) = g->worn;
  rush.fitted = true;
  rush.world = s;
  W8(wStatusBarNeedsRefresh) = 0xff;
}

bool rush_has(bool seasons, uint8_t item) {
  const Gear *g = &rush.gear;
  return rush_on() && !rush.old && (seasons ? (item == X_FEATHER && g->cape) || (item == X_BOOMERANG && g->boomerang) : item == X_CANE && g->cane);
}
int rush_tunic(void) { return !rush_on() || rush.old ? 0 : rush.gear.red ? 2 : rush.gear.blue ? 1 : 0; }
bool rush_chooses(void) { return rush_on() && !rush.old; }
int rush_taken_damage(int eighths) { return rush_on() && !rush.old && rush.gear.blue ? (eighths + 1) / 2 : eighths; }
uint8_t rush_dealt_damage(uint8_t item, uint8_t damage) {
  if (!rush_on() || rush.old || !(damage & 0x80)) return damage;
  int hit = -(int8_t)damage;
  if (item == T_BOMBS) hit += hit * rush.gear.bombs / 2;
  if (rush.gear.red) hit *= 2;
  return (uint8_t)-(hit > 127 ? 127 : hit);
}

// --- the rewards --------------------------------------------------------------------------------------

typedef enum { NOTHING, HEART, HEAL, BLUE, SWORD, RED, BOMBS, LAUNCHER, CAPE, BOOMERANG, CANE, RING } Reward;                // RING: and the ring's number
enum { R_POWER1 = 0x01, R_POWER2, R_POWER3, R_ARMOR1, R_ARMOR2, R_ARMOR3, R_RED = 0x07, R_BLUE, R_GREEN, R_BLAST = 0x0c, R_RANG1, R_HEART1 = 0x13, R_HEART2, R_CHARGE = 0x16, R_LIGHT1, R_LIGHT2, R_BOMBPROOF = 0x30, R_ENERGY };
static const struct { uint8_t ring; const char *name[2], *about[2]; } rings[] = {
  {R_POWER1, {"Attack Ring", "Angriffsring"}, {"Your sword hits harder, but you take a little more.", "Dein Schwert trifft härter, dafür steckst du etwas mehr ein."}},
  {R_ARMOR1, {"Armor Ring", "Schutzring"}, {"You take less damage, but your sword is a little weaker.", "Du nimmst weniger Schaden, dein Schwert ist etwas schwächer."}},
  {R_ENERGY, {"Energy Ring", "Energiering"}, {"Hold the sword button: beams instead of a spin.", "Schwertknopf halten: Strahlen statt Wirbelattacke."}},
  {R_HEART1, {"Heart Ring", "Herzring"}, {"Hearts come back slowly while you fight.", "Beim Kämpfen kommen langsam Herzen zurück."}},
  {R_CHARGE, {"Charge Ring", "Laderring"}, {"The spin attack is ready much sooner.", "Die Wirbelattacke ist viel schneller bereit."}},
  {R_LIGHT1, {"Light Ring", "Lichtring"}, {"Sword beams with two hearts missing, too.", "Schwertstrahlen auch, wenn zwei Herzen fehlen."}},
  {R_POWER2, {"Attack Ring Lv. 2", "Angriffsring Lvl 2"}, {"Your sword hits much harder, but you take more.", "Dein Schwert trifft viel härter, dafür steckst du mehr ein."}},
  {R_ARMOR2, {"Armor Ring Lv. 2", "Schutzring Lvl 2"}, {"You take clearly less damage, but your sword is weaker.", "Du nimmst deutlich weniger Schaden, dein Schwert ist schwächer."}},
  {R_HEART2, {"Heart Ring Lv. 2", "Herzring Lvl 2"}, {"Hearts come back faster while you fight.", "Beim Kämpfen kommen schneller Herzen zurück."}},
  {R_BOMBPROOF, {"Bombproof Ring", "Bombenschutzring"}, {"Your own bombs don't hurt you.", "Deine eigenen Bomben tun dir nichts."}},
  {R_BLAST, {"Blast Ring", "Sprengring"}, {"Your bombs do more damage.", "Deine Bomben richten mehr Schaden an."}},
  {R_POWER3, {"Attack Ring Lv. 3", "Angriffsring Lvl 3"}, {"Your sword hits hardest, but you take much more.", "Dein Schwert trifft am härtesten, dafür steckst du viel mehr ein."}},
  {R_ARMOR3, {"Armor Ring Lv. 3", "Schutzring Lvl 3"}, {"You take far less damage, but your sword is much weaker.", "Du nimmst viel weniger Schaden, dein Schwert ist viel schwächer."}},
  {R_LIGHT2, {"Light Ring Lv. 2", "Lichtring Lvl 2"}, {"Sword beams with three hearts missing, too.", "Schwertstrahlen auch, wenn drei Herzen fehlen."}},
  {R_GREEN, {"Green Ring", "Grüner Ring"}, {"A bit more sword damage, a bit less for you.", "Etwas mehr Schwertschaden, etwas weniger für dich."}},
  {R_BLUE, {"Blue Ring", "Blauer Ring"}, {"You take half the damage.", "Du nimmst nur halben Schaden."}},
  {R_RED, {"Red Ring", "Roter Ring"}, {"Your sword does twice the damage.", "Dein Schwert macht doppelten Schaden."}}};
enum { RINGS_HERE = sizeof rings / sizeof *rings };
static bool has_ring(int i) { return rush.gear.rings >> rings[i].ring & 1; }

static uint32_t mixed(uint32_t v) { v ^= v >> 16; v *= 0x7feb352du; v ^= v >> 15; v *= 0x846ca68bu; return v ^ v >> 16; }
// One of up to ten with their weights. The run and the fight say which, and with others in it also whose podiums they are: each is as far on from
// the one before him as there are players, so that two who have the same things don't find the same. Alone nothing is added.
typedef struct { uint8_t what[24], weight[24]; int n; } Bag;
static void in(Bag *b, int what, int weight) { if (b->n < 24) { b->what[b->n] = (uint8_t)what; b->weight[b->n++] = (uint8_t)weight; } }
static uint8_t draw(const Bag *b, int round, int side) {
  int all = 0;
  for (int i = 0; i < b->n; i++) all += b->weight[i];
  if (!all) return NOTHING;
  int at = (int)(mixed(rando_id() * 31u + (uint32_t)round * 7919u + (uint32_t)side * 104729u + 77u) % (uint32_t)all), i = 0;
  const RandoRun *run = rando_run();
  at = (at + all * (run->player - 1) / run->players) % all;
  while (at >= b->weight[i]) at -= b->weight[i++];
  return b->what[i];
}
static void offers(int round, uint8_t out[3]) {                // round: the boss that fell, from 0
  const Gear *g = &rush.gear;
  int act = act_of(round);
  Bag left = {.n = 0}, middle = {.n = 0}, right = {.n = 0};
  if (hearts() < MOST_HEARTS) in(&left, HEART, 5);
  in(&left, HEAL, 3);
  if (act >= 2 && !g->blue) in(&left, BLUE, 4);
  int best = act >= 3 ? 3 : 2;
  if (g->sword < best) in(&middle, SWORD, 5);
  if (act >= 2 && !g->red) in(&middle, RED, 3);
  if (g->bombs < 2) in(&middle, BOMBS, 3);
  if (!g->launcher) in(&middle, LAUNCHER, 4);
  if (!middle.n) for (int i = 0; i < RINGS_HERE; i++) if (!has_ring(i) && (rings[i].ring == R_POWER2 || rings[i].ring == R_POWER3 || rings[i].ring == R_BLAST || rings[i].ring == R_RED)) in(&middle, RING + i, 1);
  if (!g->cape) in(&right, CAPE, 3);
  if (!g->boomerang) in(&right, BOOMERANG, 3);
  if (!g->cane) in(&right, CANE, 2);
  for (int i = 0; i < 4; i++) if (!has_ring(i)) in(&right, RING + i, 2);
  if (right.n < 3) for (int i = 4; i < RINGS_HERE; i++) if (!has_ring(i)) in(&right, RING + i, 1);
  out[0] = draw(&left, round, 0);
  out[1] = middle.n ? draw(&middle, round, 1) : (uint8_t)(out[0] == HEAL && hearts() < MOST_HEARTS ? HEART : HEAL);
  out[2] = right.n ? draw(&right, round, 2) : HEAL;
  if (out[2] == out[1]) {                       // the same ring twice
    Bag rest = {.n = 0};
    for (int i = 0; i < right.n; i++) if (right.what[i] != out[1]) in(&rest, right.what[i], right.weight[i]);
    out[2] = rest.n ? draw(&rest, round, 3) : HEAL;
  }
}

static void reward_text(uint8_t what, bool de, const char **name, const char **about) {
  static const char *const texts[RING][4] = {
    [NOTHING] = {"", "", "", ""},
    [HEART] = {"Heart Container", "One more heart for the rest of the run, already filled.", "Herzcontainer", "Ein Herz mehr für den ganzen Lauf, schon gefüllt."},
    [HEAL] = {"Full Healing & Potion", "All hearts at once, and a potion that gets you back on your feet.", "Volle Heilung & Trank", "Sofort alle Herzen, dazu ein Trank, der dich wieder aufrichtet."},
    [BLUE] = {"Blue Tunic", "You take only half the damage.", "Blaue Tunika", "Du nimmst nur noch halben Schaden."},
    [RED] = {"Red Tunic", "Everything you hit with does twice the damage.", "Rote Tunika", "Alles, womit du triffst, macht doppelten Schaden."},
    [BOMBS] = {"Bomb Upgrade", "Ten more bombs, and each does half as much damage again.", "Bomben-Upgrade", "Zehn Bomben mehr, und jede richtet mehr Schaden an."},
    [LAUNCHER] = {"Slingshot / Seed Shooter", "Shoots seeds from afar, in both worlds. With Scent Seeds.", "Schleuder / Samenblaster", "Verschießt Kerne aus der Ferne, in beiden Welten. Mit Duft-Kernen."},
    [CAPE] = {"Roc's Cape", "Hold the button in the air and you glide on.", "Greifenmantel", "Knopf in der Luft halten, und du gleitest weiter."},
    [BOOMERANG] = {"Magic Boomerang", "Stuns and hits; you steer it in flight.", "Magischer Bumerang", "Betäubt und trifft, im Flug kannst du ihn lenken."},
    [CANE] = {"Cane of Somaria", "Conjures a block: cover, step or missile.", "Somaria-Stab", "Zaubert einen Block: Deckung, Stufe oder Wurfgeschoss."}};
  if (what >= RING) { *name = rings[what - RING].name[de]; *about = rings[what - RING].about[de]; return; }
  if (what == SWORD) {
    bool master = rush.gear.sword >= 2 || act_of(rush.taken) >= 3;
    *name = master ? de ? "Masterschwert (Lvl 3)" : "Master Sword (Lv. 3)" : de ? "Edelschwert (Lvl 2)" : "Noble Sword (Lv. 2)";
    *about = de ? "Härtere Schläge, und Strahlen bei vollen Herzen." : "Harder blows, and beams with full hearts.";
    return;
  }
  *name = texts[what][de ? 2 : 0];
  *about = texts[what][de ? 3 : 1];
}

static void take_reward(GB *gb, uint8_t what) {
  Gear *g = &rush.gear;
  int health = W8(wLinkHealth);
  uint8_t hand = 0;
  switch (what) {
  case HEART: g->hearts++; rush.mine++; health += 4; break;
  case HEAL: health = MOST_HEARTS * 4; g->potion = true; break;
  case BLUE: g->blue = true; break;
  case RED: g->red = true; break;
  case SWORD: g->sword = act_of(rush.taken) >= 3 || g->sword >= 2 ? 3 : 2; break;
  case BOMBS: g->bombs++; break;
  case LAUNCHER: g->launcher = true; hand = launcher(); break;
  case CAPE: g->cape = true; hand = X_FEATHER; break;
  case BOOMERANG: g->boomerang = true; hand = X_BOOMERANG; break;
  case CANE: g->cane = true; hand = X_CANE; break;
  default:
    if (what < RING || what >= RING + RINGS_HERE) break;
    uint8_t ring = rings[what - RING].ring;
    g->rings |= 1ull << ring;
    for (int i = 0; i < RING_BOX; i++) if (g->box[i] == RING_NONE) { g->box[i] = ring; if (g->worn == RING_NONE) g->worn = ring; break; }
  }
  if (what == HEART && !shared_bar() && health > hearts() * 4) health = hearts() * 4;
  fit_out(gb, 0);
  bool full = what == HEAL || what == HEART;
  if (full) {                           // with one bar for all this is told to the others as any healing is
    W8(wLinkMaxHealth) = (uint8_t)(hearts() * 4);
    W8(wLinkHealth) = g->health = (uint8_t)(health > hearts() * 4 ? hearts() * 4 : health);
  }
  if (hand && (game_seasons ? hand == X_CANE : hand == X_FEATHER || hand == X_BOOMERANG)) cross_equip(gb, HAND_B, hand, 2);
  else to_hand(gb, hand);
  coop_sound(gb, SND_GET);
}

// --- the podiums --------------------------------------------------------------------------------------

enum { WIDE = 16, SIDE_VIEW = 0x20, CALM_AGES = 0x13, CALM_SEASONS = 0x12, CALM_PLACE = 0x97, APART = 3, AFTER_CHOICE = 60, REACH = 22, PRESS_KEPT = 15, SHUT_AFTER = 90 };
static bool stands(GB *gb, int pos) { return coop_can_stand(gb, (pos & 0xf0) + 8, (pos & 15) * 16 + 8); }

// Three tiles in a row near the middle of the room, with room before them, and a way there for Link.
static bool find_places(GB *gb, uint8_t out[3]) {
  int high = W8(wRoomHeight) / 2, wide = W8(wRoomWidth) / 2, best = 1 << 20;
  if (W8(wTilesetFlags) & SIDE_VIEW || high < 5 || wide < 9) return false;
  const uint8_t *link = &gb->wram[1][w1Link_enabled & 0xfff];
  int start = (link[0x0b] & 0xf0) | link[0x0d] >> 4;
  bool ok[256] = {0}, seen[256];
  for (int y = 0; y < high; y++) for (int x = 0; x < wide; x++) ok[y << 4 | x] = stands(gb, y << 4 | x);
  ok[start] = true;
  // the plain ground is what there is most of; spikes and the like can be walked on, too
  const uint8_t *tiles = &gb->wram[0][wRoomLayout & 0xfff];
  int many[256] = {0}, plain_ = 0;
  for (int i = 0; i < 256; i++) if (ok[i]) many[tiles[i]]++;
  for (int i = 0; i < 256; i++) if (many[i] > many[plain_]) plain_ = i;
  for (int r = 1; r < high - 1; r++) for (int c = APART; c < wide - APART; c++) {
    int p[3] = {r << 4 | (c - APART), r << 4 | c, r << 4 | (c + APART)}, far_ = abs(r * 2 + 1 - high) * 3 + abs(c * 2 + 1 - wide);
    bool good = true;
    for (int i = 0; i < 3 && good; i++) { good = ok[p[i]] && ok[p[i] + 16]; far_ += ((tiles[p[i]] != plain_) + (tiles[p[i] + 16] != plain_)) * 100; }
    good = good && far_ < best;
    if (!good) continue;
    uint8_t todo[256];
    int n = 0, at = 0;
    memset(seen, 0, sizeof seen);
    for (int i = 0; i < 3; i++) seen[p[i]] = true;
    todo[n++] = (uint8_t)start;
    seen[start] = true;
    while (at < n) {
      int t = todo[at++], next[4] = {t - 16, t + 16, (t & 15) ? t - 1 : -1, (t & 15) < 15 ? t + 1 : -1};
      for (int i = 0; i < 4; i++) if (next[i] >= 0 && next[i] < 256 && !seen[next[i]] && ok[next[i]]) { seen[next[i]] = true; todo[n++] = (uint8_t)next[i]; }
    }
    if (!seen[p[0] + 16] || !seen[p[1] + 16] || !seen[p[2] + 16]) continue;
    best = far_;
    for (int i = 0; i < 3; i++) out[i] = (uint8_t)p[i];
  }
  return best < 1 << 20;
}

static uint8_t *flags_of(GB *gb, const Fight *f) { return &gb->wram[0][(f->group & 1 ? 0xa00 : 0x900) | f->room]; }

static void free_link(GB *gb) { W8(wDisabledObjects) = W8(wMenuDisabled) = W8(wDisableLinkCollisionsAndMenu) = W8(wLinkImmobilized) = 0; }
// Before he is taken somewhere else: nothing of what he was doing comes along, no raised shield, half a swing or fixed look (clearAllParentItems).
static void let_go(GB *gb) {
  enum { FIRST_PARENT = 2, LAST_PARENT = 5 };
  free_link(gb);
  W8(wLinkForceState) = W8(wLinkGrabState) = W8(wLinkGrabState2) = 0;
  W8(wLinkInAir) = W8(wLinkSwimmingState) = 0;
  W8(wUsingShield) = W8(wcc63) = W8(wMagnetGloveState) = W8(wLinkUsingItem1) = W8(wLinkTurningDisabled) = 0;
  for (int i = FIRST_PARENT; i <= LAST_PARENT; i++) memset(&gb->wram[1][i << 8], 0, 64);
  uint8_t *link = &gb->wram[1][w1Link_enabled & 0xfff];
  link[4] = 1;
  link[5] = link[0x0e] = link[0x0f] = 0;
}

// Nobody leaves an arena on foot. The way in falls shut behind him as ever; once the boss lies there, what would open the doors is gone, and
// whatever is still open at the edge of the room is a wall.
static void shut(GB *gb, bool over) {
  enum { SCRIPT = 0x20, DOOR = 0x1e, WALL = 0x0f, TOP = 12 };
  if (over) for (int i = 0; i < 16; i++) { uint8_t *o = &gb->wram[1][i << 8 | 0x40]; if (o[0] && (o[1] == DOOR || o[1] == SCRIPT)) memset(o, 0, 64); }
  int high = W8(wRoomHeight) / 2, wide = W8(wRoomWidth) / 2;
  uint8_t *walls = &gb->wram[0][wRoomCollisions & 0xfff], *link = &gb->wram[1][w1Link_enabled & 0xfff];
  if (high < 5 || high > 11 || wide < 9 || wide > 15) return;
  bool side = W8(wTilesetFlags) & SIDE_VIEW;
  if (side && link[0x0b] < TOP) link[0x0b] = TOP;
  for (int y = 0; y < high; y++) for (int x = 0; x < wide; x++) {
    if (x && x < wide - 1 && (side || (y && y < high - 1))) continue;
    if (abs(link[0x0b] - y * 16 - 8) >= 16 || abs(link[0x0d] - x * 16 - 8) >= 16) walls[y << 4 | x] = WALL;         // not where he stands himself
  }
}

// A hole with a floor below it is a hole like any other here: he gets up again at the edge of the same arena.
static void no_way_down(GB *gb) {
  enum { FALLS = 2, HOLE = 1, HOLE_WITH_A_FLOOR = 2 };
  if (gb->wram[1][(w1Link_enabled & 0xfff) + 4] == FALLS && W8(wActiveTileType) == HOLE_WITH_A_FLOOR) W8(wActiveTileType) = HOLE;
}

static void to_the_fight(GB *gb, const Fight *f) {
  int side = gPlayer > 1 ? f->room == 0x36 ? 0 : gPlayer - 1 : 0;               // side by side, where there is room
  uint8_t place = (uint8_t)(f->place + (gPlayer == 3 ? -1 : side));
  *flags_of(gb, f) &= (uint8_t)~BEATEN;
  if (f->also) gb->wram[0][(f->group & 1 ? 0xa00 : 0x900) | f->also] &= (uint8_t)~BEATEN;
  // Octogon goes on with what the room before his has put there: his health, his place, that he is new here
  static const uint8_t octogon[] = {0, 0, 0xff, 0x28, 0x28, 0x78, 0xff};
  memset(&gb->wram[0][wTmpcfc0 & 0xfff], 0, 0x20);
  if (f->also) memcpy(&gb->wram[0][(wTmpcfc0 & 0xfff) + 0x10], octogon, sizeof octogon);
  let_go(gb);
  W8(wScreenTransitionDirection) = 0;           // from there he walks in: up
  const uint8_t to[] = {(uint8_t)(0x80 | f->group), f->room, 0, place, 1};      // group, room, transition, position, transition 2
  memcpy(&gb->wram[0][wWarpDestGroup & 0xfff], to, sizeof to);
}
// Where he gets up again: in the same place, group, room, season, facing, y, x.
static void back_here(GB *gb, const Fight *f) {
  const uint8_t at[] = {f->group, f->room, 0, 0, (uint8_t)((f->place & 0xf0) | 8), (uint8_t)(f->place << 4 | 8)};
  memcpy(&gb->wram[0][wDeathRespawnBuffer_group & 0xfff], at, sizeof at);
}

static bool fell(GB *gb, int fight) {
  enum { VERAN_LAST = 0x02, VERAN_FALLS = 0x0a, DRAGON_ONOX = 0x05, ONOX_FALLS = 0x0e };
  if (fight == LAST) return stats_ganon_fell(gb);
  if (fight != VERAN && fight != ONOX) return *flags_of(gb, &fights[fight]) & BEATEN;
  for (int i = 0; i < 16; i++) {
    const uint8_t *o = &gb->wram[1][i << 8 | ENEMY];
    if (o[0] && (fight == VERAN ? o[1] == VERAN_LAST && !o[2] && o[4] == VERAN_FALLS : o[1] == DRAGON_ONOX && o[2] == 1 && o[4] == ONOX_FALLS)) return true;
  }
  return finale_won(fight == ONOX);
}

static void go_on(int to) {
  if (to <= rush.at) return;
  if (rush.at <= VERAN && to > VERAN) finale_won_now(false);
  if (rush.at <= ONOX && to > ONOX) finale_won_now(true);
  rush.at = to > RUSH_FIGHTS ? RUSH_FIGHTS : to;
  rush.won = rush.away = rush.waited = 0;
  rush.there = rush.asked = rush.fell_here = rush.calm = false;
  rush.nowhere = 0;
  rush.spot.known = rush.spot.up = rush.spot.others = false;
  store();
  fprintf(stderr, "rush: %d of %d\n", rush.at, RUSH_FIGHTS);
}

// One more is beaten, here or in another player's game: two hearts come back.
static void beaten(GB *gb, int to, bool here) {
  int n = to - rush.at;
  if (n <= 0) return;
  go_on(to);
  rush.fell_here = here;
  if (rush.fitted && W8(wLinkHealth) && !W8(wLinkDeathTrigger) && (!shared_bar() || gPlayer == 1)) {
    int h = W8(wLinkHealth) + REST * n;
    W8(wLinkHealth) = rush.gear.health = (uint8_t)(h > W8(wLinkMaxHealth) ? W8(wLinkMaxHealth) : h);
    W8(wStatusBarNeedsRefresh) = 0xff;
    coop_sound(gb, SND_FILLED_HEART);
  } else rush.gear.health = (uint8_t)(rush.gear.health + REST * n > hearts() * 4 ? hearts() * 4 : rush.gear.health + REST * n);
  store();
}

static bool lies_there(int p) { return rush.peer[p].known && (rush.peer[p].down == OVER || (rush.peer[p].down && rush.peer[p].at == rush.at)); }
static bool still_stands(int p) { return rush.with >> p & 1 && gRemote[p].now.in_game && !lies_there(p); }
static bool may_return(int p) { return p != gPlayer && !(rush.with >> p & 1) && rush.peer[p].known && !lies_there(p); }        // he stood when the connection to him broke
static bool chooses(int p) { return rush.with >> p & 1 && gRemote[p].now.in_game && rush.peer[p].known && rush.peer[p].taken < rush.at; }         // also when his boss is still falling
static bool others_choose(void) {
  for (int p = 1; p <= NET_PLAYERS; p++) if (chooses(p)) return true;
  return false;
}
static bool at_podiums(void) { return rush.on && !rush.old && !rush.down && rush.at < RUSH_FIGHTS && (rush.taken < rush.at || (rush.spot.known && (rush.spot.wait > 0 || rush.spot.others || others_choose()))); }

bool rush_safe(void) { return rush_on() && !rush.down && (rush.won || at_podiums()); }

static bool in_scene(GB *gb) { return !loadout_can_give(gb); }
static void warp_to(GB *gb, uint8_t group, uint8_t room, uint8_t place) {
  let_go(gb);
  W8(wScreenTransitionDirection) = 0;           // from there he walks in: up
  const uint8_t to[] = {(uint8_t)(0x80 | group), room, 0, place, 1};            // group, room, transition, position, transition 2
  memcpy(&gb->wram[0][wWarpDestGroup & 0xfff], to, sizeof to);
}

static void no_containers(GB *gb) {     // what a boss leaves behind in a dungeon: here there are the podiums
  enum { TREASURE = 0x60 };
  for (int i = 0; i < 16; i++) { uint8_t *o = &gb->wram[1][i << 8 | 0x40]; if (o[0] && o[1] == TREASURE) memset(o, 0, 64); }
}

// Nobody is to be bothered while he chooses: what is left of the boss and its helpers goes, what they dropped stays.
static void no_enemies(GB *gb) {
  enum { PART = 0xc0, DROPPED = 1 };
  for (int i = 0; i < 16; i++) {
    uint8_t *o = &gb->wram[1][i << 8 | ENEMY], *p = &gb->wram[1][i << 8 | PART];
    if (o[0]) memset(o, 0, 64);
    if (p[0] && p[1] != DROPPED) memset(p, 0, 64);
  }
  W8(wNumEnemies) = 0;
}

static void podiums(GB *gb) {
  bool seasons, here = rush.spot.known && W8(wActiveGroup) == rush.spot.group && W8(wActiveRoom) == rush.spot.room && rush.world == (game_seasons != 0) && rush.fitted;
  uint8_t *link = &gb->wram[1][w1Link_enabled & 0xfff];
  rush.near = -1;
  if (!here) {
    if (rush.spot.known) { if (++rush.away < LOST_FRAMES / 3) return; rush.spot.known = false; }
    // where the last boss stood, so that all meet there; or, where there is no room for it, in the arena of the first boss of the world that is next
    const Fight *was = &acts[rush.at - 1];
    int last = rush.at - 1;
    bool calm = last == 4 || last == 13 || last == VERAN || last == ONOX || rush.nowhere > PATIENCE;        // from the side, under water, and where a scene follows
    seasons = calm ? acts[rush.at].seasons : was->seasons;
    uint8_t group = calm ? 4 : was->group, room = calm ? seasons ? CALM_SEASONS : CALM_AGES : was->room;
    if (seasons != (game_seasons != 0)) { rush.calm = rush.fell_here = false; if (!rush.asked) rush.trip = rush.asked = true; return; }
    if ((rush.fell_here || rush.calm) && rush.fitted && W8(wActiveGroup) == group && W8(wActiveRoom) == room) {
      rush.away = 0;
      shut(gb, true);
      if (in_scene(gb)) return;
      if (!find_places(gb, rush.spot.at)) { rush.nowhere++; return; }
      rush.spot.group = group;
      rush.spot.room = room;
    } else {
      if (rush.calm && ++rush.away < LOST_FRAMES) return;
      if (in_scene(gb) && ++rush.waited < PATIENCE) return;
      *flags_of(gb, &(Fight){.group = group, .room = room}) |= BEATEN;
      fit_out(gb, 0);
      set_health(gb, rush.gear.health);
      warp_to(gb, group, room, calm ? CALM_PLACE : was->place);
      rush.fell_here = false;
      rush.calm = true;
      rush.away = rush.waited = 0;
      return;
    }
    fit_out(gb, 0);
    rush.spot.known = true;
    rush.spot.up = false;
    rush.spot.wait = 0;
    rush.away = rush.waited = 0;
  }
  rush.away = 0;
  shut(gb, true);
  if (in_scene(gb) && !rush.spot.up) return;
  if (!in_scene(gb)) free_link(gb);           // a boss that fell in the middle of something may have left him held
  no_enemies(gb);
  if (!rush.spot.up) {
    if (rush.taken < rush.at) offers(rush.taken, rush.spot.offer);
    rush.spot.round = rush.taken;
    rush.spot.up = true;
    rush.press = 0;
    if (rush.taken < rush.at) for (int i = 0; i < 3; i++) {             // nobody stands in one; from now on it is a wall as any other
      int dy = link[0x0b] - (rush.spot.at[i] & 0xf0) - 8, dx = link[0x0d] - (rush.spot.at[i] & 15) * 16 - 8;
      if (abs(dy) < 14 && abs(dx) < 13) link[0x0b] = (uint8_t)((rush.spot.at[i] & 0xf0) + 24);
    }
    for (int i = 0; i < 3; i++) rush.spot.under[i] = gb->wram[0][(wRoomCollisions & 0xfff) + rush.spot.at[i]];
    coop_sound(gb, SND_APPEAR);
  }
  if (rush.taken == rush.spot.round && rush.taken < rush.at) for (int i = 0; i < 3; i++) {
    gb->wram[0][(wRoomCollisions & 0xfff) + rush.spot.at[i]] = 0x0f;
    int dy = link[0x0b] - (rush.spot.at[i] & 0xf0) - 8, dx = link[0x0d] - (rush.spot.at[i] & 15) * 16 - 8;
    if (dy * dy + dx * dx < REACH * REACH && dy > -6) rush.near = i;
  }
  if (rush.spot.wait > 0) {
    if (--rush.spot.wait || rush.taken >= rush.at) return;
    rush.spot.up = false;               // one more to choose: a boss the others beat without us
    return;
  }
  if (rush.taken >= rush.at) {          // on they go together, a moment after the last one has chosen
    if (others_choose()) rush.spot.others = true;
    else if (rush.spot.others) { rush.spot.others = false; rush.spot.wait = AFTER_CHOICE; coop_sound(gb, SND_GET); }
    return;
  }
  if (rush.press) rush.press--;
  if (rush.press && rush.near >= 0 && !in_scene(gb)) {
    uint8_t what = rush.spot.offer[rush.near];
    const char *name, *about;
    reward_text(what, false, &name, &about);
    snprintf(rush.spot.got[0], sizeof rush.spot.got[0], "%s", name);
    reward_text(what, true, &name, &about);
    snprintf(rush.spot.got[1], sizeof rush.spot.got[1], "%s", name);
    take_reward(gb, what);
    fprintf(stderr, "rush: reward %d, %d of %d\n", what, rush.near + 1, 3);
    rush.taken++;
    rush.near = -1;
    rush.press = 0;
    for (int i = 0; i < 3; i++) gb->wram[0][(wRoomCollisions & 0xfff) + rush.spot.at[i]] = rush.spot.under[i];
    rush.spot.wait = AFTER_CHOICE;
    store();
  }
}

// What the run has to know of this world's Link.
static void look_after(GB *gb) {
  if (rush.world != (game_seasons != 0)) rush.fitted = false;
  if (!rush.fitted || W8(wLinkDeathTrigger) || !W8(wLinkHealth) || !loadout_can_take(gb)) return;
  Gear *g = &rush.gear;
  g->health = W8(wLinkHealth);
  g->potion = owned(gb, T_POTION);
  g->worn = W8(wActiveRing);
  for (int i = 0; i < RING_BOX; i++) g->box[i] = mem_rd(gb, (uint16_t)(wRingBoxContents + i));
  if (W8(wLinkMaxHealth) != hearts() * 4 && loadout_can_give(gb)) { W8(wLinkMaxHealth) = (uint8_t)(hearts() * 4); W8(wStatusBarNeedsRefresh) = 0xff; }
  // nobody is to stand there with nothing that works
  enum { AGAIN = 300 };
  bool bombs = !W8(wNumBombs), seeds = !mem_rd(gb, wNumEmberSeeds) && !mem_rd(gb, wNumPegasusSeeds);
  if (!bombs && !seeds) rush.empty = 0;
  else if (++rush.empty > AGAIN) {
    rush.empty = 0;
    if (bombs) W8(wNumBombs) = 4;
    if (seeds) mem_wr(gb, wNumEmberSeeds, 5);
    W8(wStatusBarNeedsRefresh) = 0xff;
  }
}

// A before a podium takes what is on it. That one press is ours until it is let go, and no other.
uint8_t rush_joy(uint8_t joy) {
  enum { A_BUTTON = 1 };
  bool a = joy & A_BUTTON;
  if (a && !rush.held && rush.near >= 0) { rush.press = PRESS_KEPT; rush.ours = true; }
  if (!a) rush.ours = false;
  rush.held = a;
  return rush.ours ? (uint8_t)(joy & ~A_BUTTON) : joy;
}

static PodiumLook look_of(uint8_t what) {
  PodiumLook p = {.ring = -1};
  switch (what) {
  case HEART: p.picture = 0x3b; break;
  case HEAL: p.picture = SHOP_PICTURES + 7; break;
  case BLUE: p.tunic = 1; break;
  case RED: p.tunic = 2; break;
  case SWORD: p.picture = rush.gear.sword >= 2 || act_of(rush.taken) >= 3 ? 0x12 : 0x11; break;
  case BOMBS: p.picture = 0x05; break;
  case LAUNCHER: p.picture = 0x21; p.seasons = game_seasons; break;
  case CAPE: p.picture = 0x17; p.seasons = true; break;
  case BOOMERANG: p.picture = 0x1d; p.seasons = true; break;
  case CANE: p.picture = 0x17; break;
  default: if (what >= RING && what < RING + RINGS_HERE) p.ring = rings[what - RING].ring;
  }
  return p;
}
bool rush_podiums(GB *gb, PodiumLook out[3]) {
  if (!rush_on() || rush.old || !rush.spot.known || !rush.spot.up || rush.taken >= rush.at || rush.spot.wait > 0 || W8(wActiveGroup) != rush.spot.group || W8(wActiveRoom) != rush.spot.room || W8(wOpenedMenuType)) return false;
  for (int i = 0; i < 3; i++) {
    out[i] = look_of(rush.spot.offer[i]);
    out[i].y = (rush.spot.at[i] & 0xf0) + 8;
    out[i].x = (rush.spot.at[i] & 15) * 16 + 8;
    out[i].near = rush.near == i;
  }
  return true;
}
// With others: how many have chosen, of those who are here.
static void who_is_ready(bool de, RushBoard *b, bool chosen) {
  int all = 1, ready = chosen;
  for (int p = 1; p <= NET_PLAYERS; p++) if (rush.with >> p & 1 && gRemote[p].now.in_game) { all++; ready += !chooses(p); }
  if (all < 2) return;
  const char *what = !chosen ? de ? "Wähle deine Belohnung" : "Choose your reward" : ready < all ? de ? "Warte auf Mitspieler ..." : "Waiting for the others ..." : de ? "Alle haben gewählt" : "Everybody has chosen";
  snprintf(b->status, sizeof b->status, de ? "%s (%d/%d fertig)" : "%s (%d/%d ready)", what, ready, all);
}
bool rush_board(bool de, RushBoard *b) {
  memset(b, 0, sizeof *b);
  if (rush_on() && rush.down == FALLEN && rush.calm) {
    snprintf(b->title, sizeof b->title, "%s", de ? "Besiegt" : "Fallen");
    snprintf(b->name, sizeof b->name, de ? "Besiegt in Kampf %d von %d" : "Fallen in fight %d of %d", rush.at + 1, RUSH_FIGHTS);
    for (int p = 1, n = 0; p <= NET_PLAYERS; p++) if (still_stands(p)) {
      size_t at = strlen(b->line);
      snprintf(b->line + at, sizeof b->line - at, "%s%s", n++ ? ", " : de ? "Du kommst zurück, wenn der Boss fällt. Es kämpft noch: " : "You come back when the boss falls. Still fighting: ", coop_name(p, de));
    }
    if (!b->line[0]) snprintf(b->line, sizeof b->line, "%s", de ? "Niemand kämpft mehr. Warte auf die Verbindung zu den anderen." : "Nobody fights any more. Waiting for the others to connect.");
    return true;
  }
  if (!rush_on() || !at_podiums() || !rush.spot.known || !rush.spot.up) return false;
  const char *name, *about;
  if (rush.taken < rush.at && rush.spot.wait <= 0) {
    snprintf(b->title, sizeof b->title, de ? "Belohnung %d von %d" : "Reward %d of %d", rush.taken + 1, RUSH_FIGHTS - 1);
    who_is_ready(de, b, false);
    if (rush.near < 0 && b->status[0]) { snprintf(b->line, sizeof b->line, "%s", de ? "Diese drei sind nur für dich. Geh vor eins, um mehr zu lesen." : "These three are yours alone. Walk up to one to read more."); return true; }
    if (rush.near < 0) { snprintf(b->line, sizeof b->line, "%s", de ? "Wähle eins von dreien. Geh davor, um mehr zu lesen." : "Choose one of the three. Walk up to one to read more."); return true; }
    reward_text(rush.spot.offer[rush.near], de, &name, &about);
    snprintf(b->name, sizeof b->name, "%s", name);
    snprintf(b->line, sizeof b->line, "%s", about);
    snprintf(b->hint, sizeof b->hint, "%s", de ? "A: Nehmen" : "A: take it");
    return true;
  }
  snprintf(b->title, sizeof b->title, "%s", de ? "Gewählt" : "Chosen");
  snprintf(b->name, sizeof b->name, "%s", rush.spot.got[de]);
  who_is_ready(de, b, true);
  if (!others_choose()) {
    snprintf(b->line, sizeof b->line, de ? "Gleich geht es weiter. Boss %d von %d: %s" : "On we go. Boss %d of %d: %s", rush.at + 1, RUSH_FIGHTS, fights[rush.at].name);
    return true;
  }
  for (int p = 1, n = 0; p <= NET_PLAYERS; p++) if (chooses(p)) {
    size_t at = strlen(b->line);
    snprintf(b->line + at, sizeof b->line - at, "%s%s", n++ ? ", " : de ? "Es wählt noch: " : "Still choosing: ", coop_name(p, de));
  }
  return true;
}
void rush_build(bool de, char *out, size_t size) {
  const Gear *g = &rush.gear;
  size_t n = (size_t)snprintf(out, size, de ? "%d Herzen, Schwert Lvl %d" : "%d hearts, sword Lv. %d", hearts(), g->sword);
  const struct { bool have; const char *name[2]; } more[] = {{g->red, {"Red Tunic", "Rote Tunika"}}, {g->blue, {"Blue Tunic", "Blaue Tunika"}}, {g->bombs, {"more bombs", "mehr Bomben"}}, {g->launcher, {"Slingshot", "Schleuder"}}, {g->cape, {"Cape", "Mantel"}}, {g->boomerang, {"Boomerang", "Bumerang"}}, {g->cane, {"Cane", "Somaria-Stab"}}};
  for (size_t i = 0; i < sizeof more / sizeof *more && n < size; i++) if (more[i].have) n += (size_t)snprintf(out + n, size - n, ", %s", more[i].name[de]);
  int r = 0;
  for (int i = 0; i < RINGS_HERE; i++) r += has_ring(i);
  if (r && n < size) snprintf(out + n, size - n, r == 1 ? ", %d Ring" : de ? ", %d Ringe" : ", %d rings", r);
}

// --- the end of a run --------------------------------------------------------------------------------

static void lost(void) {
  rush.down = OVER;
  store();
  race_lost();
  fprintf(stderr, "rush: game over in fight %d of %d\n", rush.at + 1, RUSH_FIGHTS);
}
// Link has died, and no potion got him up: alone, or with one bar of life for all, that is the end of the run.
static void falls(GB *gb) {
  if (rush_safe()) {                    // the boss fell first
    W8(wGameOverScreenTrigger) = W8(wLinkDeathTrigger) = 0;
    let_go(gb);                         // or he would lie there for good
    W8(wLinkHealth) = rush.gear.health = 4;
    rules_health_set(gb);
    W8(wStatusBarNeedsRefresh) = 0xff;
    return;
  }
  rush.down_for = 0;
  rush.there = false;
  rush.near = -1;
  if (!rush.met || shared_bar()) { lost(); return; }
  rush.down = FALLEN;
  rush.gear.health = (uint8_t)(hearts() * 2);           // with that he comes back, should the others win
  store();
  fprintf(stderr, "rush: fallen in fight %d\n", rush.at + 1);
}
static void lies(GB *gb) {
  bool dead = W8(wLinkDeathTrigger);
  rush.down_for++;
  if (rush.down == FALLEN) {
    if (rush.ahead > rush.at && !(dead && rush.down_for < DEATH_FRAMES && !W8(wGameOverScreenTrigger))) {              // they did it: he is one of them again
      W8(wGameOverScreenTrigger) = W8(wLinkDeathTrigger) = 0;
      if (dead) { W8(wLinkHealth) = 4; let_go(gb); }
      rush.down = STANDS;
      rush.waited = PATIENCE;
      if (rush.ahead == RUSH_FIGHTS) { rush.through = true; go_on(RUSH_FIGHTS); } else beaten(gb, rush.ahead, false);
      if (rush.fitted) set_health(gb, rush.gear.health);
      return;
    }
    bool one = false, all = rush.with != 0;
    for (int p = 1; p <= NET_PLAYERS; p++) { one |= still_stands(p); all &= rush.with >> p & 1 ? rush.peer[p].known && rush.peer[p].down && !still_stands(p) : !may_return(p); }
    rush.gone = one ? 0 : rush.gone + 1;
    if (all || rush.gone > GONE_FRAMES) { lost(); return; }
  }
  bool scene = dead && rush.down_for < DEATH_FRAMES && !W8(wGameOverScreenTrigger);
  if (rush.down == OVER || scene || (!dead && (rush.calm || in_scene(gb)))) return;            // when it is over a page comes (rush_lost)
  // the others are still at it: he waits in a quiet place
  uint8_t room = game_seasons ? CALM_SEASONS : CALM_AGES;
  W8(wGameOverScreenTrigger) = W8(wLinkDeathTrigger) = 0;
  *flags_of(gb, &(Fight){.group = 4, .room = room}) |= BEATEN;
  W8(wLinkHealth) = 4;
  rules_health_set(gb);
  W8(wStatusBarNeedsRefresh) = 0xff;
  warp_to(gb, 4, room, CALM_PLACE);
  rush.calm = true;
}
bool rush_lost(GB *gb) { return rush_on() && rush.down == OVER && threads_parked(gb) && (!W8(wLinkDeathTrigger) || W8(wGameOverScreenTrigger) || rush.down_for >= DEATH_FRAMES); }
bool rush_through(void) { bool t = rush.through; rush.through = false; return t; }
bool rush_lasts(void) { return rush_chooses() && !rush.down && rush.at < RUSH_FIGHTS; }
void rush_give_up(GB *gb) {
  if (!rush_lasts()) return;
  rush.won = 0;
  falls(gb);
}
bool rush_lost_in(const char *dir) {
  char path[1300], line[80], last[80] = "";
  snprintf(path, sizeof path, "%srush.txt", dir);
  FILE *f = fopen(path, "r");
  int n = 0;
  if (!f) return false;
  while (fgets(line, sizeof line, f)) { n++; memcpy(last, line, sizeof last); }
  fclose(f);
  return n == 5 + NET_PLAYERS && atoi(last) == OVER;
}
void rush_pause(void) { if (rush_on() && !rush.old) { store(); write_down(); } }

static void step(GB *gb) {
  if (!rush_on() || rush.at >= RUSH_FIGHTS || !threads_parked(gb) || !loadout_file_running(gb)) return;
  const Fight *f = &fights[rush.at];
  if (!rush.old) {
    no_containers(gb);
    if (rush.at < VERAN || at_podiums()) no_way_down(gb);
    if (W8(wLinkDeathTrigger) && !rush.down) falls(gb);
    if (rush.down) { lies(gb); return; }
    look_after(gb);
    if (rush.ahead > rush.at) { if (rush.ahead == RUSH_FIGHTS) go_on(rush.ahead); else beaten(gb, rush.ahead, false); if (rush.at >= RUSH_FIGHTS) return; }
    if (at_podiums()) { podiums(gb); return; }
    rush.near = -1;
  }
  if (W8(wLinkDeathTrigger)) { rush.there = false; rush.won = 0; }             // once he is up again it begins anew
  bool here = (rush.old || rush.fitted) && f->seasons == (game_seasons != 0) && W8(wActiveGroup) == f->group && W8(wActiveRoom) == f->room;
  if (here && rush.there && (rush.won || fell(gb, rush.at))) {
    if (!rush.old) shut(gb, true);
    // the last blow of the two rulers begins a long scene, which is not for here
    int wait = rush.at == VERAN || rush.at == ONOX ? 60 : WON_FRAMES;
    if (!rush.won) fprintf(stderr, "rush: %s is beaten\n", f->name);
    if (++rush.won < wait || (rush.at < VERAN && !loadout_can_give(gb) && rush.won < wait * 4)) return;
    if (rush.old || rush.at == LAST) go_on(rush.at + 1); else beaten(gb, rush.at + 1, true);
    return;
  }
  if (f->seasons != (game_seasons != 0)) {
    if (!rush.asked && !W8(wLinkDeathTrigger)) { rush.trip = rush.asked = true; }
    return;
  }
  if (here && rush.there) {
    rush.away = 0;
    if (!rush.old && rush.settled > SHUT_AFTER) shut(gb, false);        // until then the doors do it themselves, to be seen
    back_here(gb, f);
    // the boss waits for the door behind Link to fall shut, and nobody came through one
    if (++rush.settled > 50 && W8(wcc93) == 0x80 && W8(wLinkForceState) == 0) W8(wcc93) = 0;
    return;
  }
  rush.settled = 0;
  // Twinrova's part and the dragon's are played elsewhere, and a door may lead out: he is given time
  if (rush.there && ((f->also && W8(wActiveRoom) == f->also) || rush.at >= ONOX) && mem_rd(gb, wThreadStateBuffer + 15) != 0) {
    if (!rush.old && !in_scene(gb)) shut(gb, false);
    if (fell(gb, rush.at)) { if (rush.old || rush.at == LAST) go_on(rush.at + 1); else beaten(gb, rush.at + 1, false); }
    return;
  }
  if (rush.there && ++rush.away < LOST_FRAMES) return;
  if (!loadout_can_give(gb) && !((!rush.old || rush.at > VERAN) && !W8(wOpenedMenuType) && !W8(wTextIsActive) && loadout_file_running(gb) && ++rush.waited > PATIENCE)) return;
  if (rush.at == LAST) { W8(wIsLinkedGame) = 1; W8(wFileIsLinkedGame) |= 1; }
  if (rush.old) outfit(gb);
  else {
    fit_out(gb, f->needs);
    set_health(gb, rush.gear.health);
    store();
  }
  to_the_fight(gb, f);
  back_here(gb, f);
  rush.there = rush.news = true;
  rush.spot.known = rush.spot.up = rush.spot.others = rush.calm = false;
  rush.away = rush.waited = 0;
}
void rush_frame(GB *gb) { step(gb); write_down(); }
bool rush_wants_trip(void) { bool t = rush.trip; rush.trip = false; return t; }

void rush_net(uint32_t with) {
  if (!rush_on()) return;
  if (with & ~rush.with) rush.told = -1;
  rush.with = with;
  rush.met |= with != 0;
  int now = rush.at | rush.taken << 8 | rush.mine << 16 | rush.down << 24;
  if (!with || rush.told == now) return;
  uint8_t e[NET_EVENT_BYTES] = {E_RUSH};
  for (int i = 0; i < 4; i++) e[1 + i] = (uint8_t)(rando_id() >> i * 8);
  e[5] = (uint8_t)rush.at;
  e[6] = (uint8_t)rush.taken;
  e[7] = (uint8_t)(rush.mine | rush.down << DOWN_AT);
  if (net_send_event(e)) rush.told = now;
}
void rush_event(const uint8_t e[NET_EVENT_BYTES], int from) {
  uint32_t id = e[1] | (uint32_t)e[2] << 8 | (uint32_t)e[3] << 16 | (uint32_t)e[4] << 24;
  if (!rush_on() || id != rando_id() || e[5] > RUSH_FIGHTS || from < 1 || from > NET_PLAYERS) return;
  if (rush.old) { go_on(e[5]); return; }
  rush.peer[from].known = true;
  rush.peer[from].at = e[5];
  rush.peer[from].taken = e[6];
  int has = e[7] & ((1 << DOWN_AT) - 1);
  rush.peer[from].down = e[7] >> DOWN_AT;
  if (has <= MOST_HEARTS && has != rush.peer[from].hearts) { rush.peer[from].hearts = (uint8_t)has; store(); }
  if (rush.peer[from].down == OVER && e[5] == rush.at && !rush.down && rule_on(RULE_HEARTS)) { rush.down_for = 0; lost(); }            // the bar of all
  if (e[5] > rush.at) rush.ahead = e[5];        // rush_frame, which has the game, goes after them
}

const char *rush_message(bool de) {
  static char line[160];
  if (!rush.news || !rush_on() || rush.at >= RUSH_FIGHTS) return NULL;
  rush.news = false;
  if (rush.old) { snprintf(line, sizeof line, de ? "Boss %d von %d: %s" : "Boss %d of %d: %s", rush.at + 1, RUSH_FIGHTS, fights[rush.at].name); return line; }
  static const char *const things[][2] = {{"Slingshot", "Schleuder"}, {"Switch Hook", "Tauschhaken"}, {"Cane of Somaria", "Somaria-Stab"}, {"Magnetic Gloves", "Magnethandschuhe"}, {"Magic Boomerang", "Magischer Bumerang"}, {"Rod of Seasons", "Jahreszeitenstab"}, {"Power Glove", "Krafthandschuh"}};
  int needs = acts[rush.at].needs & (rush.gear.launcher ? ~N_LAUNCHER : ~0) & (rush.gear.cane ? ~N_CANE : ~0) & (rush.gear.boomerang ? ~N_BOOMERANG : ~0);
  int n = snprintf(line, sizeof line, de ? "Akt %d, Boss %d von %d: %s" : "Act %d, boss %d of %d: %s", act_of(rush.at), rush.at + 1, RUSH_FIGHTS, acts[rush.at].name);
  for (int i = 0, k = 0; i < 7; i++) if (needs >> i & 1) n += snprintf(line + n, sizeof line - (size_t)n, "%s%s", k++ ? ", " : de ? ". Geliehen: " : ". On loan: ", i == 0 && !acts[rush.at].seasons ? de ? "Samenblaster" : "Seed Shooter" : things[i][de]);
  return line;
}
