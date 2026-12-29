#include "game/rando.h"
#include "game/checkpoint.h"
#include "game/coop_world.h"
#include "game/game.h"
#include "game/gen.h"
#include "game/coop.h"
#include "game/coop_carry.h"
#include "game/coop_pvp.h"
#include "game/coop_hook.h"
#include "game/coop_boss.h"
#include "game/coop_share.h"
#include "game/finale.h"
#include "game/flutes.h"
#include "game/loadout.h"
#include "game/pictures.h"
#include "game/race.h"
#include "game/rules.h"
#include "game/rush.h"
#include "game/texts.h"
#include "net/net.h"
#include "game/story.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// One place, with what is there in the original game. rank: how many of the world's own key items
// (key: true; those outside the dungeons stand in the order the original game hands them out) are needed
// to be sure to get there. That is more than strictly necessary, and never less.
typedef struct {
  uint8_t group, room, treasure;        // the treasure object the game makes there, or a code below
  uint8_t rank;
  bool key;
  uint8_t id, param;                    // what it gives
  uint8_t gfx[2];                       // its picture in Ages and in Seasons
  const char *en, *de;
  uint32_t options;                     // mixed when this one of them is on
  uint8_t dungeon;                      // where it is, and whose key it is; 0xff: none
  uint8_t flags;
  const char *where;
} Check;
enum { CHESTS = RANDO_CHESTS, DUNGEONS = RANDO_DUNGEONS, GIFTS = RANDO_GIFTS, BOSSES = RANDO_BOSSES, GASHA = RANDO_GASHA, STORES = RANDO_STORES, SWORDS = RANDO_SWORDS, TOOLS = RANDO_TOOLS, TRADES = RANDO_TRADES };
enum { NEEDS_KEYS = 1, NEEDS_BOSS_KEY = 2,              // of its dungeon: all small keys, the big one
       NO_KEY_ITEM = 4,                                 // costs money or skill: nothing anybody has to have
       REPEATS = 8,                                     // the game gives it again and again; the first time counts
       BEFORE_SWORD = 16 };
enum { MAPLE = 0x7e, GASHA_NUT = 0x7f, SHOP_ITEM = 0x80, MARKET_ITEM = 0xc0 };        // treasure codes; the last two: | the shop object's subid
#include "game/rando_data.h"
#include "game/rando_places.h"
#include "game/rando_swordless.h"

enum { AGES_N = sizeof ages_checks / sizeof *ages_checks, SEASONS_N = sizeof seasons_checks / sizeof *seasons_checks,
       PLAYERS = 3, WORLDS = 2 * PLAYERS, PLACES = PLAYERS * (AGES_N + SEASONS_N) };
enum { T_BOMBS = 0x03, T_SWORD = 0x05, T_ROD = 0x07, T_SATCHEL = 0x19, T_FLUTE = 0x0e, T_ECHOES = 0x25, T_HARP = 0x11, T_EMBERS = 0x20, T_HEARTS = 0x29, T_FLIPPERS = 0x2e, T_SMALL_KEY = 0x30, T_BOSS_KEY = 0x31,
       T_ESSENCE = 0x40, T_TRADE = 0x41, T_GNARLED_KEY = 0x42, T_MERMAID_SUIT = 0x4a };
enum { MARK = 0xa7, OBJ_SHOP = 0x47, OBJ_TREASURE = 0x60, OBJ_ESSENCE = 0x7f, OBJ_MARKET = 0x81, OBJ_GASHA = 0xb6, OBJ_SWORD_CHEST = 0xc6, OBJ_EGG = 0x94, OBJ_MAKU_TREE = 0x87, OBJ_PORTAL = 0xe1, INTRO_DONE = 0x0a };
enum { V_SUBID = 2, V_ID = 0x30, V_GRAB = 0x32, V_PARAM = 0x34, V_TEXT = 0x35, V_38 = 0x38, V_PLACE = 0x3d, V_MARK = 0x3f };   // in a treasure object
enum { E_SETUP = 0x10, E_ITEM, E_FINALE = 0x13, E_HINT = 0x16, E_DOORS = 0x1f, ITEMS_AN_EVENT = 7, HINTS_AN_EVENT = 4 };

static struct {
  bool on;
  RandoRun run;
  int worlds, places;
  char dir[1100];
  uint32_t id;
  uint16_t item[PLACES];                // at place i lies what place item[i] has in the original game
  uint8_t sphere[PLACES];
  uint8_t price[PLACES];                // an entry of price_list, 0: the game's own
  uint8_t behind[PLAYERS][2][9];        // behind an entrance: world of the pair * 16 + dungeon
  uint8_t boss[PLAYERS][2][9];          // whose boss is at a dungeon's end
  uint16_t found[PLACES];               // the places found, by anybody, in the order we heard of it
  uint8_t finder[PLACES];               // by place: the player, 0 while nobody has
  int founds, sent;
  uint16_t incoming[2][PLACES];         // those whose thing is for our Ages, our Seasons
  int in_n[2];
  uint16_t canvas[16];                  // by object: the place whose thing is painted over it, plus one
  int nut;                              // the place whose thing came out of a gasha nut, plus one
  int quiet;                            // a place whose text box was just shown, plus one
  uint32_t with;
  GB *gb;                               // the active game
  int frames;
} R;
static struct { bool pending; RandoRun run; } invited;
// The entrances somebody went through: a bit for each, D1 first, by world; said: what the others have been told
static struct { uint8_t seen[2], said[2]; bool tell; } gates;
// The save of the world that is not active, when there is one
static struct { bool there, seasons; Progress p; } asleep;

static char message[128];

// --- the table --------------------------------------------------------------------------------------

// Places are numbered world by world; world = 2 * (player - 1), plus 1 for Seasons.
// Without their option the stores' places are not there at all, so a run without them is what it always was.
// Each table ends with the parts that come with a switch: the stores, in Seasons the chest of the first sword, and the trading sequence.
enum { AGES_BASE = AGES_N - TRADE_ROWS - AGES_STORES, SEASONS_BASE = SEASONS_N - TRADE_ROWS - 1 - SEASONS_STORES };
static int checks_n(int g) {
  int more = (R.run.options & STORES ? g ? SEASONS_STORES : AGES_STORES : 0) + (R.run.options & TRADES ? TRADE_ROWS : 0);
  return more + (g ? SEASONS_BASE + ((R.run.options & SWORDS) != 0) : (int)AGES_BASE);
}
static const Check *check(int g, int k) {
  int at = k, base = g ? SEASONS_BASE : AGES_BASE, stores = g ? SEASONS_STORES : AGES_STORES;
  if (at >= base && !(R.run.options & STORES)) at += stores;
  if (g && at >= base + stores && !(R.run.options & SWORDS)) at++;
  return g ? &seasons_checks[at] : &ages_checks[at];
}
static int world_size(int w) { return checks_n(w & 1); }
static int world_first(int w) { return w / 2 * (checks_n(0) + checks_n(1)) + (w & 1 ? checks_n(0) : 0); }
static int world_of(int place) {
  int w = 0;
  while (w + 1 < R.worlds && place >= world_first(w + 1)) w++;
  return w;
}
static const Check *check_of(int place) {
  int w = world_of(place), i = place - world_first(w);
  return check(w & 1, i);
}
// The three flutes take the place of some rupees; param: the animal's number in the game.
static const Check flutes[3] = {
  {0, 0, 0, 0, true, T_FLUTE, 0x0b, {0x23, 0x23}, "Ricky's Flute", "Rickys Flöte", RANDO_FLUTES, 0xff, 0, ""},
  {0, 0, 0, 0, true, T_FLUTE, 0x0c, {0x23, 0x23}, "Dimitri's Flute", "Dimitris Flöte", RANDO_FLUTES, 0xff, 0, ""},
  {0, 0, 0, 0, true, T_FLUTE, 0x0d, {0x23, 0x23}, "Moosh's Flute", "Mooshs Flöte", RANDO_FLUTES, 0xff, 0, ""}};
static const struct { bool seasons; uint8_t group, room; } flute_places[3] = {{false, 0, 0x49}, {true, 0, 0xf9}, {true, 5, 0xb4}};      // chests in Lynna City, Horon Village and the Woods of Winter
static int flute_slot(const Check *c) {
  bool ages = c >= ages_checks && c < ages_checks + AGES_N, seasons = c >= seasons_checks && c < seasons_checks + SEASONS_N;
  for (int k = 0; k < 3; k++) if ((flute_places[k].seasons ? seasons : ages) && c->group == flute_places[k].group && c->room == flute_places[k].room) return k;
  return -1;
}
// The first sword of Ages is Impa's, in the opening scenes; without it at the beginning it takes the place of some rupees.
static const Check ages_sword = {0, 0, 0, 0, true, T_SWORD, 0x01, {0x10, 0x10}, "Wooden Sword", "Holzschwert", RANDO_SWORDS, 0xff, 0, ""};
static bool sword_slot(const Check *c) { return c >= ages_checks && c < ages_checks + AGES_N && !c->group && c->room == 0x84; }      // the chest in the Fairies' Woods
// With RANDO_BAG these are found for both worlds, and the second of one of them is the better one in each world that has such a thing.
static bool in_bag(int id) { return R.run.options & RANDO_BAG && (id == T_BOMBS || id == 0x06 || id == 0x15 || id == 0x16 || id == 0x17 || id == T_SATCHEL || id == T_FLIPPERS); }
bool rando_bag(uint8_t id) { return R.on && in_bag(id); }
// So there are more than anyone needs. In the place of those that are too many there are rupees.
static const Check bag_rupees = {0, 0, 0, 0, false, 0x28, 0x0c, {0x2d, 0x2d}, "100 Rupees", "100 Rubine", CHESTS, 0xff, 0, ""};
static bool too_many(const Check *c) {
  if (!in_bag(c->id) || !c->key || !(R.run.options & c->options)) return false;
  bool seasons = c >= seasons_checks && c < seasons_checks + SEASONS_N;
  return seasons ? c->id == 0x15 || c->id == 0x16 || c->id == T_SATCHEL : c->id == 0x17;
}
// What place i has to give to the pool.
static const Check *thing_of(int i) {
  const Check *c = check_of(i);
  if (too_many(c)) return &bag_rupees;
  int k = R.run.options & RANDO_FLUTES ? flute_slot(c) : -1;
  return k >= 0 ? &flutes[k] : R.run.options & SWORDS && sword_slot(c) ? &ages_sword : c;
}
static const Check *thing_at(int place) { return thing_of(R.item[place]); }

static bool mixed(const Check *c) { return (R.run.options & c->options) != 0 || (R.run.options & RANDO_FLUTES && flute_slot(c) >= 0) || (R.run.options & SWORDS && sword_slot(c)); }

static uint64_t rng;
static uint32_t rnd(uint32_t n) {       // splitmix64
  uint64_t z = rng += 0x9e3779b97f4a7c15u;
  z = (z ^ z >> 30) * 0xbf58476d1ce4e5b9u;
  z = (z ^ z >> 27) * 0x94d049bb133111ebu;
  return (uint32_t)(((z ^ z >> 31) >> 32) * n >> 32);
}

// Two of the same kind are the same thing (the second one is the better version), so what counts is
// how many. The four seasons are four kinds, and so are each dungeon's keys and the essences. DONE + a
// dungeon is no thing: it says that Link got to that dungeon's end.
enum { DONE = 0xc0, FLUTE_KINDS = 0xc9, ANY_FLUTE = 0xcc, TRADE_KINDS = 0xd0, KINDS = 0xe0, NEEDS = 96 };     // one flute is as good as another, and good in both worlds
static int kind_of(const Check *c) {
  switch (c->id) {
  case T_ROD: return 0x80 + c->param;
  case T_SMALL_KEY: return 0x90 + c->dungeon;
  case T_BOSS_KEY: return 0xa0 + c->dungeon;
  case T_ESSENCE: return 0xb0 + c->param;
  case T_FLUTE: return FLUTE_KINDS + c->param - 0x0b;
  case T_TRADE: return TRADE_KINDS + c->param;
  }
  return c->id;
}

typedef struct { uint8_t n[WORLDS][KINDS]; } Have;
enum { BLADES = 4 };
typedef struct { int n; struct { uint8_t world, kind, count; } need[NEEDS]; int blades; struct { uint8_t world, list; } blade[BLADES]; uint8_t early; } Needs;              // world: of the pair
enum { MOST = (int)AGES_N > (int)SEASONS_N ? (int)AGES_N : (int)SEASONS_N };
static Needs needs[PLAYERS][2][MOST];

// The number a dungeon goes by: Ages counts the past of the sixth ($0c) and the Maku path ($0d) apart.
static int dungeon_of(const Check *c) { return c->dungeon == 0x0c ? 6 : c->dungeon == 0x0d || c->dungeon == 0xff ? 0 : c->dungeon; }

// --- entrances and bosses ---------------------------------------------------------------------------

// A dungeon's entrance: the room outside, where one comes out and how, and its first room.
typedef struct { uint8_t group, room, pos, how, in_group, in_room; } Door;
static const Door doors[2][9] = {
  {{0}, {0, 0x8d, 0x26, 0x1, 4, 0x24}, {1, 0x83, 0x25, 0x1, 4, 0x46}, {0, 0xba, 0x55, 0x1, 4, 0x66}, {0, 0x03, 0x35, 0xe, 4, 0x91},
   {0, 0x0a, 0x17, 0x1, 4, 0xbb}, {1, 0x0e, 0x16, 0x4, 5, 0x26}, {2, 0x90, 0x45, 0xe, 5, 0x56}, {1, 0x5c, 0x15, 0xe, 5, 0xaa}},
  {{0}, {0, 0x96, 0x44, 0x1, 4, 0x1c}, {0, 0x8d, 0x24, 0x1, 4, 0x39}, {0, 0x60, 0x25, 0x1, 4, 0x4b}, {0, 0x1d, 0x13, 0x1, 4, 0x81},
   {0, 0x8a, 0x25, 0x1, 4, 0xa7}, {0, 0x00, 0x34, 0x1, 4, 0xba}, {0, 0xd0, 0x34, 0x1, 5, 0x5b}, {1, 0x00, 0x23, 0x1, 5, 0x87}}};
// The rank after which each dungeon is done: that of its own treasure.
static const int8_t done[2][9] = {{1, 2, 4, 6, 8, 9, 10, 12, 13}, {-1, 0, 4, 6, 8, 10, 11, 12, 13}};

// The bosses that can fight elsewhere: the room must not be part of the fight. The others want water,
// bushes with bombs, a magnet ball, a tower to climb or a puzzle. needs: the kinds of things it takes to
// beat it besides a sword; from: not in a
// dungeon before this one, as it takes bombs, too. The game's rooms make them with six bytes: $f7, flags, id, subid, y, x.
typedef struct { uint8_t dungeon, bytes[6]; uint8_t needs[6]; const char *name; uint8_t from; } Boss;
static const Boss bosses[2][6] = {
  {{1, {0xf7, 0, 0x78, 0, 0x58, 0x78}, {0x16}, "Pumpkin Head", 0},
   {3, {0xf7, 0, 0x7a, 0, 0x58, 0xd8}, {0x19, 0x0f}, "Shadow Hag", 0},
   {4, {0xf7, 0, 0x7b, 0, 0x58, 0x78}, {0x0a}, "Eyesoar", 0},
   {8, {0xf7, 0, 0x07, 0, 0x48, 0x78}, {0x16, 0x16, 0x17, 0x19, 0x0f}, "Ramrock", 3}},
  {{1, {0xf7, 0, 0x78, 0, 0x50, 0xb0}, {0}, "Aquamentus", 0},
   {3, {0xf7, 0, 0x7a, 0, 0x50, 0x78}, {0x17}, "Mothula", 0},
   {4, {0xf7, 0, 0x7b, 0, 0x98, 0xc8}, {0x19, 0x13}, "Gohma", 0},
   {6, {0xf7, 0, 0x7d, 0, 0x58, 0x78}, {0x06, 0x06}, "Manhandla", 0},
   {7, {0xf7, 1, 0x06, 0, 0x1c, 0x78}, {0x17}, "Gleeok", 0},
   {8, {0xf7, 0, 0x7f, 0, 0x58, 0x78}, {0x17, 0x17}, "Medusa Head", 0}}};
static const char *const fixed_bosses[2][9] = {
  {NULL, NULL, "Head Thwomp", NULL, NULL, "Smog", "Octogon", "Plasmarine", NULL},
  {NULL, NULL, "Dodongo", NULL, NULL, "Digdogger", NULL, NULL, NULL}};
static const Boss *boss_of(int g, int d) {
  for (int i = 0; i < 6; i++) if (bosses[g][i].dungeon == d) return &bosses[g][i];
  return NULL;
}

// The entrances in an order Link can take them in: at every moment one that is open gets a dungeon, and
// the next ones open when the dungeons before them in their own world's story are done, which takes the
// ones before those. So there must always be an open entrance left for the next one.
static void draw_entrances(int pair) {
  uint8_t (*behind)[9] = R.behind[pair];
  for (int g = 0; g < 2; g++) for (int d = 1; d <= 8; d++) behind[g][d] = (uint8_t)(g << 4 | d);
  if (!(R.run.options & RANDO_ENTRANCES)) return;
again:;
  bool placed[2][9] = {{0}}, used[2][9] = {{0}};
  for (int left = 16; left; left--) {
    int through[2];                     // the dungeons done so far
    for (int g = 0; g < 2; g++) for (through[g] = 0; through[g] < 8 && placed[g][through[g] + 1]; through[g]++) {}
    int open[16], n = 0;
    for (int g = 0; g < 2; g++) for (int e = 1; e <= through[g] + 1 && e <= 8; e++) if (!used[g][e]) open[n++] = g << 4 | e;
    if (!n) goto again;
    // The next one of a world has to come when only one is open. With two open, any will do; mostly not at
    // once, or the rest of the order would be the same every time.
    bool next = left > 1 && (n == 1 || rnd(100) < 70);
    int fit[16], m = 0;
    for (int g = 0; g < 2; g++) for (int d = 1; d <= 8; d++) {
      if (placed[g][d]) continue;
      if (next && d != through[g] + 1) continue;
      fit[m++] = g << 4 | d;
    }
    if (!m) goto again;
    int e = 0, d = 0;
    for (int draw = 0; draw < 4 && e == d; draw++) { e = open[rnd((uint32_t)n)]; d = fit[rnd((uint32_t)m)]; }       // rather another than its own
    behind[e >> 4][e & 15] = (uint8_t)d;
    used[e >> 4][e & 15] = placed[d >> 4][d & 15] = true;
  }
}

static int entrance_of(int pair, int g, int d) {
  for (int w = 0; w < 2; w++) for (int e = 1; e <= 8; e++) if (R.behind[pair][w][e] == (g << 4 | d)) return w << 4 | e;
  return g << 4 | d;
}

// Things that stay where the original game has them may lie behind the very dungeon: then what beats the
// boss has to come before its end.
static bool boss_fits(int g, const Boss *b, int d) {
  int n = checks_n(g), rank = done[g][d] + 1;
  if (d < b->from) return false;
  for (int a = 0; a < 6 && b->needs[a]; a++) {
    int need = 0, had = 0;
    for (int k = 0; k <= a; k++) need += b->needs[k] == b->needs[a];
    for (int k = 0; k < n; k++) had += check(g, k)->key && check(g, k)->id == b->needs[a] && (mixed(check(g, k)) || check(g, k)->rank < rank);
    if (had < need) return false;
  }
  return true;
}

static void draw_bosses(int pair) {
  for (int g = 0; g < 2; g++) {
    uint8_t *boss = R.boss[pair][g];
    for (int d = 0; d < 9; d++) boss[d] = (uint8_t)d;
    if (!(R.run.options & RANDO_BOSS_SWAP)) continue;
    int n = 0;
    while (n < 6 && bosses[g][n].dungeon) n++;
    for (int draw = 0; draw < 2000; draw++) {
      int order[6];
      bool ok = true;
      for (int i = 0; i < n; i++) order[i] = i;
      for (int i = n - 1; i > 0; i--) { int k = (int)rnd((uint32_t)i + 1), t = order[i]; order[i] = order[k]; order[k] = t; }
      for (int i = 0; i < n; i++) ok &= boss_fits(g, &bosses[g][order[i]], bosses[g][i].dungeon);
      if (!ok) continue;
      for (int i = 0; i < n; i++) boss[bosses[g][i].dungeon] = bosses[g][order[i]].dungeon;
      break;
    }
  }
}

// --- what it takes ----------------------------------------------------------------------------------

typedef struct { bool item[2][MOST]; uint8_t kinds[2][KINDS]; } Want;         // kinds: how many at least

// The key items of lower rank in that world, and its first keys: Seasons has its first sword behind a
// locked door, and Ages the way out of the Maku path.
// In a run that begins without a sword, only a few places near the start of Seasons can be had without one: bushes shut in the towns of both
// worlds, and beyond them there are enemies to beat. So everything else waits for the sword of its world.
static void want_rank(Want *w, int g, int rank) {
  if ((R.run.options & (SWORDS | TOOLS)) == SWORDS) w->kinds[g][T_SWORD] = 1;           // with TOOLS see swordless
  for (int k = 0; k < checks_n(g); k++) {
    const Check *it = check(g, k);
    if (!it->key || it->id == T_SWORD || it->options == TRADES) continue;            // the trading sequence opens nothing but itself
    if (it->options != DUNGEONS && it->options != BOSSES) w->item[g][k] |= it->rank < rank;
    else if (it->id == T_SMALL_KEY && !dungeon_of(it) && mixed(it)) w->item[g][k] |= g ? !(R.run.options & (RANDO_SWORD | SWORDS)) : done[0][0] < rank;
  }
}
// To get around outside, also the dungeons that come before in the story, with their essences.
// From some point on the ways outside ask for one of the animals: Nuun, Natzu, and before that the holes on the way to Spool Swamp.
static const int8_t flute_from[2] = {7, 5};
static void want_outside(Want *w, int g, int rank) {
  want_rank(w, g, rank);
  if (R.run.options & RANDO_FLUTES && rank >= flute_from[g]) w->kinds[g][ANY_FLUTE] = 1;
  for (int d = 1; d <= 8; d++) if (done[g][d] < rank) w->kinds[g][DONE + d] = 1;
  for (int k = 0; k < checks_n(g); k++) {
    const Check *it = check(g, k);
    if (it->id == T_ESSENCE && mixed(it) && done[g][dungeon_of(it)] < rank) w->item[g][k] = true;
  }
}
static int entrance_rank(int g, int e) {        // that of the first place inside
  int rank = 99;
  for (int k = 0; k < checks_n(g); k++) if (dungeon_of(check(g, k)) == e && check(g, k)->rank < rank) rank = check(g, k)->rank;
  return rank;
}

// Where the table asks for too little in the first dungeon of Ages: two pots stand before a chest and a ledge, and the bracelet that lifts them is
// not there yet; and the basement lies behind that ledge or behind all the locked doors.
static int rank_of(int g, const Check *c) {
  bool pots = !g && c->group == 4 && (c->room == 0x23 || c->room == 0x1f);
  return pots && R.run.options & RANDO_RULES ? 3 : c->rank;
}
static int flags_of(int g, const Check *c) { return !g && c->group == 6 && c->room == 0x10 && R.run.options & RANDO_RULES ? c->flags | NEEDS_KEYS : c->flags; }

// The simple tools do the same in both worlds: with cross items the other one's will do, though not as the better version.
// Before RANDO_OWN the things both worlds have crossed over, too, and the runs begun then need them.
static bool borrows(void) { return (R.run.options & (RANDO_CROSS | RANDO_OWN)) == RANDO_CROSS; }
static bool carried_over(int id) { return id == 0x06 || id == 0x15 || id == 0x16 || id == 0x17; }
// Bombs are no key item of the original order, but where they stand in for a sword they have to be placed like one.
// With little else mixed there may be no room for them among the places that take key items: then they count for nothing.
enum { WITH_BOMBS = 32 };       // attempts
static bool bombs_count;
static bool is_key(const Check *c) { return c->key || (bombs_count && c->id == T_BOMBS); }
// Where it takes the sword of a world, or one of the ways of a list instead: on the way outside, in the dungeon and against its boss.
static void takes_blade(Needs *n, int world, int list) {
  if (n->blades < BLADES) { n->blade[n->blades].world = (uint8_t)world; n->blade[n->blades++].list = (uint8_t)list; }
}
// The thing somebody of the trading sequence asks for, by its number; -1: nothing. Both swords at the end belong to the last one.
static int trade_asked(const Check *c) { return c->options != TRADES ? -1 : c->id == T_TRADE ? c->param - 1 : c->id == T_SWORD ? 11 : -1; }
static int check_index(int g, const Check *c) { return (int)(c - (g ? seasons_checks : ages_checks)); }
static void swordless(int pair, int g, const Check *c, Needs *out) {
  _Static_assert(sizeof ages_swordless == AGES_N - TRADE_ROWS && sizeof ages_early == AGES_N - TRADE_ROWS && sizeof seasons_swordless == SEASONS_N - TRADE_ROWS && sizeof seasons_early == SEASONS_N - TRADE_ROWS, "run tools/swordless.py again");
  out->blades = 0;
  out->early = 0;
  if (!(R.run.options & TOOLS) || c->flags & BEFORE_SWORD) return;
  if (c->options == TRADES) { takes_blade(out, g, 0); return; }         // nothing is known about these: a sword
  int home = dungeon_of(c), i = check_index(g, c), list = g ? seasons_swordless[i] : ages_swordless[i];
  out->early = g ? seasons_early[i] : ages_early[i];
  if (home && home <= 8) {
    int at = entrance_of(pair, g, home);
    takes_blade(out, at >> 4, swordless_doors[at >> 4][at & 15]);
    if (!g && home == 6) takes_blade(out, 0, swordless_doors[0][6]);
    if (c->options == BOSSES) takes_blade(out, g, swordless_bosses[g][R.boss[pair][g][home]]);
  }
  // keys that are not mixed lie on ways of their own, which may take a sword
  for (int k = 0; k < checks_n(g); k++) {
    const Check *it = check(g, k);
    if (mixed(it) || dungeon_of(it) != home || c->dungeon == 0xff) continue;
    if ((it->id == T_SMALL_KEY && flags_of(g, c) & NEEDS_KEYS) || (it->id == T_BOSS_KEY && flags_of(g, c) & NEEDS_BOSS_KEY)) list = 0;
  }
  takes_blade(out, g, list);
}
static int carried(const Have *h, int world, int kind) { return h->n[world][kind] + (in_bag(kind) ? h->n[world ^ 1][kind] : 0); }
static bool a_way(const Have *h, int pair, int world, int list) {
  for (int w = swordless_lists[list]; w < swordless_lists[list + 1]; w++) {
    bool all = true;
    for (size_t b = 0; b < sizeof swordless_kinds / sizeof *swordless_kinds; b++) {
      if (!(swordless_ways[w] >> b & 1)) continue;
      uint8_t id = swordless_kinds[b].id, count = swordless_kinds[b].count;
      if (id == 0x06 && count > 1 && !world) { all = false; break; }            // Ages has no better one of its own
      all &= carried(h, pair + world, id) >= count || (borrows() && count == 1 && carried_over(id) && h->n[pair + (world ^ 1)][id]);
    }
    if (all) return true;
  }
  return false;
}

// What it takes to be sure to get to a place. Outside: the key items of lower rank, and all there is to the
// dungeons that come before it in the story. In a dungeon: getting to the entrance it is behind; the key
// items of lower rank of its own world; all its small keys unless it is before the first locked door,
// so none can be used up at the wrong one; and at its end what beats the boss who is there.
static void work_out_needs(int pair) {
  int rank[2][9];
  for (int g = 0; g < 2; g++) for (int e = 1; e <= 8; e++) rank[g][e] = entrance_rank(g, e);
  for (int g = 0; g < 2; g++) for (int i = 0; i < checks_n(g); i++) {
    static Want w;
    const Check *c = check(g, i);
    Needs *out = &needs[pair][g][i];
    out->n = 0;
    swordless(pair, g, c, out);
    memset(&w, 0, sizeof w);
    int home = dungeon_of(c);
    if (c->flags & BEFORE_SWORD) {}     // at once, but for its key
    else if (!home) want_outside(&w, g, c->rank);
    else {
      int at = entrance_of(pair, g, home);
      want_outside(&w, at >> 4, rank[at >> 4][at & 15]);
      if (!g && home == 6) want_outside(&w, 0, rank[0][6]);     // its past has an entrance of its own
      want_rank(&w, g, rank_of(g, c));
    }
    for (int k = 0; k < checks_n(g); k++) {
      const Check *it = check(g, k);
      if (!it->key || !mixed(it) || dungeon_of(it) != home) continue;
      if (it->id == T_SMALL_KEY && flags_of(g, c) & NEEDS_KEYS) w.item[g][k] = true;
      if (it->id == T_BOSS_KEY && flags_of(g, c) & NEEDS_BOSS_KEY) w.item[g][k] = true;
    }
    if (trade_asked(c) >= 0) w.kinds[g][TRADE_KINDS + trade_asked(c)] = 1;
    for (int k = 0; k < checks_n(0); k++) if (w.item[0][k]) w.kinds[0][kind_of(check(0, k))]++;
    for (int k = 0; k < checks_n(1); k++) if (w.item[1][k]) w.kinds[1][kind_of(check(1, k))]++;
    const Boss *boss = home && c->options == BOSSES ? boss_of(g, R.boss[pair][g][home]) : NULL;
    for (int a = 0; boss && a < 6 && boss->needs[a]; a++) {
      int count = 0;
      for (int b = 0; b <= a; b++) count += boss->needs[b] == boss->needs[a];
      if (w.kinds[g][boss->needs[a]] < count) w.kinds[g][boss->needs[a]] = (uint8_t)count;
    }
    for (int world = 0; world < 2; world++) for (int kind = 0; kind < KINDS; kind++) {
      if (!w.kinds[world][kind]) continue;
      if (out->n == NEEDS) { fprintf(stderr, "randomizer: too many needs\n"); continue; }
      out->need[out->n].world = (uint8_t)world;
      out->need[out->n].kind = (uint8_t)kind;
      out->need[out->n++].count = w.kinds[world][kind];
    }
  }
}

static const Needs *needs_at(int place) { int w = world_of(place); return &needs[w / 2][w & 1][place - world_first(w)]; }
static bool reachable(const Have *h, int place) {
  int pair = world_of(place) & ~1;
  const Needs *n = needs_at(place);
  if (n->early && a_way(h, pair, world_of(place) & 1, n->early)) return true;
  for (int i = 0; i < n->blades; i++) if (!h->n[pair + n->blade[i].world][T_SWORD] && !a_way(h, pair, n->blade[i].world, n->blade[i].list)) return false;
  for (int i = n->n - 1; i >= 0; i--) {
    int world = pair + n->need[i].world, kind = n->need[i].kind, count = n->need[i].count;
    if (carried(h, world, kind) >= count) continue;
    if (kind == ANY_FLUTE) {
      int have = 0;
      for (int k = 0; k < 3; k++) have += h->n[pair][FLUTE_KINDS + k] + h->n[pair + 1][FLUTE_KINDS + k];
      if (have) continue;
      return false;
    }
    if (!borrows() || count > 1 || !carried_over(kind) || !h->n[world ^ 1][kind]) return false;
  }
  return true;
}

enum { EMPTY = 65535 };
// Collects all that can be got to; sphere[i] is the round in which, 0 when never.
static int collect(Have *h, uint8_t sphere[PLACES]) {
  static uint16_t shut[PLACES];
  int found = 0, left = R.places;
  memset(sphere, 0, PLACES);
  for (int i = 0; i < R.places; i++) shut[i] = (uint16_t)i;
  for (int round = 1;; round++) {
    int open = 0, still = 0;
    static uint16_t news[PLACES];
    for (int k = 0; k < left; k++) {
      if (reachable(h, shut[k])) news[open++] = shut[k]; else shut[still++] = shut[k];
    }
    for (int k = 0; k < open; k++) {
      int i = news[k];
      const Check *here = check_of(i);
      sphere[i] = (uint8_t)(round > 255 ? 255 : round);
      if (here->id == T_ESSENCE) h->n[world_of(i)][DONE + dungeon_of(here)] = 1;
      if (R.item[i] == EMPTY) continue;
      const Check *c = thing_at(i);
      if (is_key(c)) h->n[world_of(R.item[i])][kind_of(c)]++;
    }
    left = still;
    found += open;
    if (!open) return found;
  }
}

static void shuffle(uint16_t *a, int n) {
  for (int i = n - 1; i > 0; i--) { int k = (int)rnd((uint32_t)i + 1); uint16_t t = a[i]; a[i] = a[k]; a[k] = t; }
}

static void read_hints(void);
static void read_doors(void);
static int needs_of(int place) { return needs_at(place)->n; }

// Each key item in turn goes to some place that can be got to with all those still to come, then
// the rest anywhere; at last the whole thing is played through from nothing. The last ones have to go
// where little is needed, so when that fails the next attempts keep those places free for them: of
// `draws` places drawn, the one that needs the most is taken.
static bool fill(int draws) {
  static uint16_t keys[PLACES], rest[PLACES], open[PLACES];
  static uint8_t sphere[PLACES];
  static Have left, h;
  int key_n = 0, rest_n = 0;
  memset(&left, 0, sizeof left);
  for (int i = 0; i < R.places; i++) {
    const Check *c = check_of(i);
    R.item[i] = EMPTY;
    if (!mixed(c)) R.item[i] = (uint16_t)i;
    else if (!is_key(thing_of(i))) rest[rest_n++] = (uint16_t)i;
    else {
      keys[key_n++] = (uint16_t)i;
      left.n[world_of(i)][kind_of(thing_of(i))]++;
    }
  }
  h = left;
  if (collect(&h, sphere) != R.places) return false;            // these entrances and bosses do not go with what stays in place
  shuffle(keys, key_n);
  for (int k = 0; k < key_n; k++) {
    left.n[world_of(keys[k])][kind_of(thing_of(keys[k]))]--;
    h = left;
    collect(&h, sphere);
    int n = 0;
    for (int i = 0; i < R.places; i++) if (sphere[i] && R.item[i] == EMPTY && !(check_of(i)->flags & NO_KEY_ITEM)) open[n++] = (uint16_t)i;
    if (!n) return false;
    int best = open[rnd((uint32_t)n)];
    for (int d = 1; d < draws; d++) { int other = open[rnd((uint32_t)n)]; if (needs_of(other) > needs_of(best)) best = other; }
    R.item[best] = keys[k];
  }
  shuffle(rest, rest_n);
  for (int i = 0; i < R.places; i++) if (R.item[i] == EMPTY) R.item[i] = rest[--rest_n];
  memset(&h, 0, sizeof h);
  return collect(&h, R.sphere) == R.places;
}

// What the shops ask: an entry of the game's own list (getRupeeValue), so the tags and the till know it.
static const struct { uint8_t value; int cost; } price_list[] = {
  {0, 0}, {0x04, 10}, {0x05, 20}, {0x0a, 25}, {0x07, 30}, {0x06, 40}, {0x0b, 50}, {0x08, 60}, {0x09, 70}, {0x13, 80}, {0x0c, 100}, {0x0f, 150}, {0x0d, 200}, {0x10, 300}};
enum { PRICES = sizeof price_list / sizeof *price_list, MARKET_PRICES = 11, TWO_DIGITS = 10 };   // ore chunks are harder to come by: up to 100; and there is room for two digits on some shelves

static void draw_prices(void) {
  for (int i = 0; i < R.places; i++) {
    const Check *c = check_of(i);
    if (c->treasure < SHOP_ITEM || !mixed(c) || !(R.run.options & RANDO_PRICES)) continue;
    bool narrow = c->treasure == (SHOP_ITEM | 3) || c->treasure == (SHOP_ITEM | 4);
    R.price[i] = (uint8_t)(1 + rnd((c->treasure >= MARKET_ITEM ? MARKET_PRICES : narrow ? TWO_DIGITS : PRICES) - 1));
  }
}

int rando_places(void) { return R.on ? R.places : 0; }
RandoPlace rando_place(int i) {
  const Check *c = check_of(i), *t = thing_at(i);
  return (RandoPlace){world_of(i), R.sphere[i], t->en, t->de, c->where, world_of(R.item[i]), c->group, c->room, c->treasure, dungeon_of(c), price_list[R.price[i]].cost,
                      mixed(c), (c->flags & REPEATS) != 0, t->key, c->treasure >= MARKET_ITEM};
}
bool rando_entrance(bool seasons, int d, uint8_t *group, uint8_t *room) {
  if (d < 1 || d > 8) return false;
  if (R.on && R.run.options & RANDO_ENTRANCES) {
    int at = entrance_of(R.run.mode == RANDO_MULTI ? R.run.player - 1 : 0, seasons, d);
    if (at >> 4 != seasons) return false;
    d = at & 15;
  }
  *group = doors[seasons][d].group;
  *room = doors[seasons][d].room;
  return true;
}
int rando_behind(int world, int d) { return R.behind[world / 2][world & 1][d]; }
const char *rando_boss(int world, int d) {
  const Boss *b = boss_of(world & 1, R.boss[world / 2][world & 1][d]);
  return b ? b->name : fixed_bosses[world & 1][d];
}
int rando_count(uint32_t options) {
  int n = 0;
  for (int i = 0; i < AGES_N; i++) n += (ages_checks[i].options & options) != 0 || (options & RANDO_FLUTES && flute_slot(&ages_checks[i]) >= 0) || (options & SWORDS && sword_slot(&ages_checks[i]));
  for (int i = 0; i < SEASONS_N; i++) n += (seasons_checks[i].options & options) != 0 || (options & RANDO_FLUTES && flute_slot(&seasons_checks[i]) >= 0);
  return n;
}

// --- what was found: found.txt, a line "place player" for each, added to and never changed ----------

static bool ours(int world) { return R.run.mode != RANDO_MULTI || world / 2 == R.run.player - 1; }

// False when it was known already.
static bool know(int place, int player) {
  if (place < 0 || place >= R.places || R.finder[place] || player < 1 || player > PLAYERS) return false;
  R.finder[place] = (uint8_t)player;
  R.found[R.founds++] = (uint16_t)place;
  int to = world_of(R.item[place]);
  bool both = thing_at(place)->id == T_FLUTE || in_bag(thing_at(place)->id);
  for (int g = 0; ours(to) && g < 2; g++) if (both || g == (to & 1)) R.incoming[g][R.in_n[g]++] = (uint16_t)place;
  return true;
}

static void write_down(int place, int player) {
  if (!know(place, player)) return;
  char path[1200];
  snprintf(path, sizeof path, "%sfound.txt", R.dir);
  FILE *f = fopen(path, "a");
  if (!f) { fprintf(stderr, "randomizer: could not write %s\n", path); return; }
  fprintf(f, "%d %d\n", place, player);
  fclose(f);
}

static void read_found(void) {
  char path[1200];
  snprintf(path, sizeof path, "%sfound.txt", R.dir);
  FILE *f = fopen(path, "r");
  int place, player;
  if (!f) return;
  while (fscanf(f, "%d %d", &place, &player) == 2) know(place, player);
  fclose(f);
}

// --- starting ---------------------------------------------------------------------------------------

bool rando_clean_seed(const char *text, char out[RANDO_SEED_MAX + 1]) {
  int n = 0;
  for (; *text && n < RANDO_SEED_MAX; text++) {
    char c = *text;
    if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
    if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-') out[n++] = c;
  }
  out[n] = 0;
  return n > 0;
}

static bool sensible(const RandoRun *r) {
  if (r->mode < RANDO_SOLO || r->mode > RANDO_RUSH || r->options & ~(uint32_t)RANDO_OPTIONS || rando_goal_of(r->options) > GOAL_RANDOM) return false;
  if (r->mode == RANDO_RIVALS && !(r->options & RANDO_RACE)) return false;
  if (r->mode == RANDO_RUSH && (r->options & (RANDO_ALL & ~(RANDO_SWORD | RANDO_PRICES)) || r->options & RANDO_TRADES || !(r->options & RANDO_RACE))) return false;
  return r->players >= (r->mode == RANDO_SOLO || r->mode == RANDO_RUSH ? 1 : 2) && r->players <= (r->mode == RANDO_SOLO ? 1 : PLAYERS) && r->player >= 1 && r->player <= r->players;
}

bool rando_start(const RandoRun *run, const char *dir) {
  rando_stop();
  if (!sensible(run)) return false;
  R.run = *run;
  if (run->options & RANDO_SWORD) R.run.options &= ~(uint32_t)SWORDS;
  if (!(R.run.options & SWORDS)) R.run.options &= ~(uint32_t)TOOLS;
  if (!rando_clean_seed(run->seed, R.run.seed)) { rando_stop(); return false; }
  int pairs = run->mode == RANDO_MULTI ? run->players : 1;
  R.worlds = 2 * pairs;
  R.places = pairs * (checks_n(0) + checks_n(1));
  snprintf(R.dir, sizeof R.dir, "%s", dir);
  uint64_t h = 0xcbf29ce484222325u;
  for (const char *p = R.run.seed; *p; p++) h = (h ^ (uint8_t)*p) * 0x100000001b3u;
  h = (h ^ (uint8_t)('0' + pairs)) * 0x100000001b3u;
  h = (h ^ R.run.options) * 0x100000001b3u;
  // the places are part of it: another version of the table must not pass for the same run
  for (int i = 0; i < R.places; i++) h = (h ^ check_of(i)->room ^ (uint64_t)check_of(i)->rank << 8 ^ (uint64_t)check_of(i)->id << 16 ^ (uint64_t)check_of(i)->flags << 24) * 0x100000001b3u;
  uint64_t id = (h ^ (uint64_t)run->mode << 8 ^ (uint64_t)run->players) * 0x100000001b3u;
  R.id = (uint32_t)(id ^ id >> 32);
  if (!R.id) R.id = 1;
  bool ok = false;
  for (uint64_t attempt = 0; attempt < 20000 && !ok; attempt++) {
    rng = h + attempt * 0x5851f42d4c957f2du;
    if (!attempt || run->options & (RANDO_ENTRANCES | RANDO_BOSS_SWAP)) for (int p = 0; p < pairs; p++) {
      draw_entrances(p);
      draw_bosses(p);
      work_out_needs(p);
    }
    bombs_count = R.run.options & TOOLS && attempt < WITH_BOMBS;
    ok = fill(2 << (attempt < 3 ? attempt : 3));
  }
  if (!ok) { rando_stop(); return false; }
  draw_prices();
  read_found();
  read_hints();
  read_doors();
  R.on = true;
  return true;
}

uint32_t rando_new_options(uint32_t options) { return (options & ~(uint32_t)(RANDO_SWORDS | RANDO_TOOLS | RANDO_OWN)) | RANDO_RULES | (options & RANDO_CROSS ? (uint32_t)RANDO_OWN : 0u) | (options & RANDO_SWORD ? 0u : (uint32_t)(RANDO_SWORDS | RANDO_TOOLS)); }
void rando_stop(void) { memset(&R, 0, sizeof R); message[0] = 0; flutes_stop(); }
bool rando_on(void) { return R.on; }
const RandoRun *rando_run(void) { return &R.run; }
const char *rando_hash(void) {
  static char out[10];
  static const char letters[] = "0123456789ABCDEFGHJKMNPQRSTVWXYZ";              // none that looks like another
  uint64_t z = (uint64_t)R.id * 0x9e3779b97f4a7c15u;
  z ^= z >> 29;
  for (int i = 0, k = 0; k < 9; k++) out[k] = k == 4 ? '-' : letters[z >> 5 * i++ & 31];
  return out;
}
uint32_t rando_id(void) { return R.id; }
bool rando_same(const RandoRun *a, const RandoRun *b) {
  if (a->mode != b->mode) return false;
  return a->mode == RANDO_OFF || (a->players == b->players && a->player == b->player && a->options == b->options && !strcmp(a->seed, b->seed));
}

// --- giving -----------------------------------------------------------------------------------------

static bool german(GB *gb) { return W8(wActiveLanguage) == 2; }
static const char *world_name(int w) { return w & 1 ? "Seasons" : "Ages"; }
static const char *for_world(int place, bool de) {      // after "in"
  return thing_at(place)->id == T_FLUTE || in_bag(thing_at(place)->id) ? de ? "beiden Welten" : "both worlds" : world_name(world_of(R.item[place]));
}
static bool owned(GB *gb, uint8_t t) { return mem_rd(gb, (uint16_t)(wObtainedTreasureFlags + t / 8)) >> (t % 8) & 1; }

typedef struct { uint8_t id, param, dungeon; const char *en, *de; } Gift;

// The thing as Link gets it now: of two alike the second is the better one.
static Gift gift_of(GB *gb, const Check *c) {
  Gift g = {c->id, c->param, c->dungeon, c->en, c->de};
  int level = 0;
  switch (c->id) {
  case 0x06: if (game_seasons) level = W8(wBoomerangLevel); break;
  case 0x0a: if (!game_seasons) level = W8(wSwitchHookLevel); break;
  case 0x13: if (game_seasons) level = W8(wSlingshotLevel); break;
  case 0x16: if (!game_seasons) level = W8(wBraceletLevel); break;
  case 0x17: if (game_seasons) level = W8(wFeatherLevel); break;
  case T_SWORD: if (owned(gb, T_SWORD) && W8(wSwordLevel) > 1) g.param = W8(wSwordLevel); return g;     // no step back
  case T_SATCHEL: level = 1; break;
  case T_FLIPPERS: if (!game_seasons) level = 1; break;
  default: return g;
  }
  if (!owned(gb, c->id) || level < 1) return g;
  static const struct { uint8_t id; const char *en, *de; } better[] = {
    {0x06, "Magic Boomerang", "Mag. Bumerang"}, {0x0a, "Long Switch", "Fern-Tauscher"}, {0x13, "Hyper Slingshot", "Superschleuder"},
    {0x16, "Power Glove", "Krafthandschuh"}, {0x17, "Roc's Cape", "Greifenmantel"}, {T_FLIPPERS, "Mermaid Suit", "Nixenanzug"},
    {T_SATCHEL, "Bigger Satchel", "Größerer Beutel"}};
  for (size_t i = 0; i < sizeof better / sizeof *better; i++) if (better[i].id == c->id) { g.en = better[i].en; g.de = better[i].de; }
  if (c->id == T_FLIPPERS) { g.id = T_MERMAID_SUIT; g.param = 0; } else if (c->id != T_SATCHEL) g.param = 2;
  return g;
}

// The better version of a thing both worlds have, where this one knows no better version.
static bool nothing_new(GB *gb, const Check *c, const Gift *g) {
  return in_bag(c->id) && c->id != T_BOMBS && c->id != T_SATCHEL && owned(gb, c->id) && g->id == c->id && g->param == c->param;
}

static const Check *essence_place(int number) {
  const Check *all = game_seasons ? seasons_checks : ages_checks;
  for (int i = 0; i < (game_seasons ? SEASONS_N : AGES_N); i++) if (all[i].id == T_ESSENCE && all[i].param == number) return &all[i];
  return NULL;
}

static void in_hand(GB *gb) {           // the first sword, when a hand is free
  if (!W8(wInventoryB)) W8(wInventoryB) = T_SWORD;
  else if (!W8(wInventoryA)) W8(wInventoryA) = T_SWORD;
}
static void give_now(GB *gb, const Gift *g) {
  if (game_seasons && g->id == T_ROD) {         // a season; the rod itself is a gift of the temple
    W8(wObtainedSeasons) |= (uint8_t)(1u << (g->param & 3));
    return;
  }
  if (g->id == T_ESSENCE || g->id == T_FLUTE || g->id == T_TRADE) return;           // see essences, flutes_frame and trades
  if (g->id == T_SWORD && !owned(gb, T_SWORD)) in_hand(gb);
  coop_world_give(gb, g->id, g->param, g->dungeon);
  if (g->id == T_BOSS_KEY && !game_seasons && g->dungeon == 6) coop_world_give(gb, g->id, g->param, 0x0c);     // it is for both times
}

// The story asks for the essences everywhere, and takes a dungeon to be done when its own is there. So
// one that was found elsewhere counts from when Link has been at that dungeon's end himself.
static void essences(GB *gb) {
  int g = game_seasons ? 1 : 0;
  for (int i = 0; i < R.in_n[g]; i++) {
    const Check *c = thing_at(R.incoming[g][i]);
    if (c->id != T_ESSENCE || W8(wEssencesObtained) >> c->param & 1) continue;
    const Check *home = essence_place(c->param);
    if (home && coop_world_marked(gb, home->group, home->room)) coop_world_give(gb, T_ESSENCE, c->param, 0xff);
  }
}

// With shared progress, what another player took is taken here, too, also when we were not connected.
static void taken_by_others(GB *gb) {
  int g = game_seasons ? 1 : 0, first = world_first(g);
  for (int i = first; i < first + world_size(g); i++) {
    const Check *c = check_of(i);
    if (!R.finder[i] || R.finder[i] == R.run.player || (c->group == W8(wActiveGroup) && c->room == W8(wActiveRoom))) continue;
    if (c->options == GASHA || c->flags & REPEATS || c->treasure == MAPLE) continue;
    if (c->options == TRADES && c->treasure != 0x2b) {          // who has traded knows it by his room: in Ages that something was taken there, in Seasons by a flag of its own
      if (c->id == T_SWORD && !game_seasons) continue;
      static const uint16_t page[2][8] = {{0x700, 0x800, 0x700, 0x800, 0x900, 0xa00, 0x900, 0xa00}, {0x700, 0x800, 0x800, 0x800, 0x900, 0xa00, 0x900, 0xa00}};
      gb->wram[0][page[g][c->group] + c->room] |= game_seasons ? 0x40 : 0x20;
      continue;
    }
    if (c->treasure >= MARKET_ITEM) {
      static const uint8_t bought[] = {1, 4, 8, 0, 2, 0x10, 0x20, 0x40, 0x80};         // by what the market's object is
      if ((c->treasure & 0x3f) < sizeof bought) W8(wBoughtSubrosianShopItems) |= bought[c->treasure & 0x3f];
    } else if (c->options != GIFTS) coop_world_mark(gb, c->group, c->room);
    else if (c->treasure >= SHOP_ITEM && c->treasure < MARKET_ITEM) switch (c->treasure & 0x3f) {
      case 0x00: W8(wBoughtShopItems1) |= 0x01; break;
      case 0x02: W8(wBoughtShopItems1) |= 0x02; break;
      case 0x05: W8(wBoughtShopItems1) |= 0x08; break;
      case 0x06: W8(wBoughtShopItems1) |= 0x04; break;
      case 0x14: W8(wBoughtShopItems1) |= 0x01; break;
      case 0x15: W8(wBoughtShopItems2) |= 0x40; break;
    }
  }
}

// The game's save file has six bytes nobody uses between its name and the rings; two count the things
// this world was given.
static uint8_t *received(GB *gb) { return &gb->wram[0][0x5ba]; }

static int my_world(void) { return (R.run.mode == RANDO_MULTI ? 2 * (R.run.player - 1) : 0) + (game_seasons ? 1 : 0); }

// --- the text box -----------------------------------------------------------------------------------

// While ours is up it takes the place of the item text of that number; the game's own comes back when the
// box closes.
enum { TEXT_INDEX = 0x02 };
static struct { GB *gb; uint16_t index; int frames; bool seen; } box;
static void box_end(void) {
  if (box.gb) texts_drop(box.gb, box.index);
  box.gb = NULL;
}

// The thing at a place as Link gets it now, and whose it is.
static const char *thing_name(GB *gb, int place, bool de) {
  const Check *c = thing_at(place);
  if (world_of(R.item[place]) != my_world()) return de ? c->de : c->en;
  Gift g = gift_of(gb, c);
  return de ? g.de : g.en;
}

static void show_found(GB *gb, int place, uint16_t index) {
  int to = world_of(R.item[place]);
  bool de = german(gb);
  char line[120], who[32];
  if (R.run.mode == RANDO_SHARED) snprintf(who, sizeof who, "%s", de ? "für alle" : "for all");
  else snprintf(who, sizeof who, de ? "für %s" : "for %s", coop_name(R.run.mode == RANDO_MULTI ? to / 2 + 1 : R.run.player, de));
  snprintf(line, sizeof line, TEXT_RED "%s" TEXT_PLAIN "\nin %s\n%s!", thing_name(gb, place, de), for_world(place, de), who);
  box_end();
  texts_put(gb, index, line);
  box.gb = gb;
  box.index = index;
  box.frames = 0;
  box.seen = false;
}

// --- the engine's side ------------------------------------------------------------------------------

static uint8_t *object_at(GB *gb, uint16_t obj) { return &gb->wram[1][(obj & 0x0fff) & ~0x3f]; }

// What is there is ours to give. Things that are not mixed are left to the game, except where it can't
// know that the first of two alike came from somewhere else, or that all are to have it.
static bool taken_over(int place) {
  const Check *c = check_of(place);
  if (c->flags & REPEATS && R.finder[place]) return false;
  if (c->options == GASHA) return mixed(c) && !R.finder[place];
  return mixed(c) || R.run.mode == RANDO_SHARED || in_bag(c->id) || (c->key && (c->options == CHESTS || c->options == GIFTS));
}

static int place_here(GB *gb, uint8_t treasure) {
  uint8_t group = W8(wActiveGroup), room = W8(wActiveRoom);
  int w = my_world(), first = world_first(w);
  switch (treasure) {                   // the same slot under other numbers
  case SHOP_ITEM | 0x0a: treasure = SHOP_ITEM | 0x08; break;           // Syrup has the same twice
  case SHOP_ITEM | 0x09: treasure = SHOP_ITEM | 0x07; break;
  case SHOP_ITEM | 0x13: treasure = SHOP_ITEM | 0x03; break;           // a linked game's Gasha seed instead of the shield
  case MARKET_ITEM | 0x0b: treasure = MARKET_ITEM | 0x0a; break;       // who has a shield is offered seeds
  }
  for (int i = first; i < first + world_size(w); i++) {
    const Check *c = check_of(i);
    if (c->group == group && c->room == room && c->treasure == treasure) return taken_over(i) ? i : -1;
  }
  return -1;
}

static int own_gfx(int place) {         // the nearest thing this game has a picture of
  const Check *c = thing_at(place);
  return c->id == T_ESSENCE && (world_of(R.item[place]) & 1) == (game_seasons ? 1 : 0) ? 0x60 + (c->param & 7) : c->gfx[game_seasons ? 1 : 0];
}

// The nuts give their places' things in this order, wherever they grow; after those the game's own.
static int next_nut(void) {
  int first = world_first(my_world());
  for (int i = first; i < first + world_size(my_world()); i++) if (check_of(i)->treasure == GASHA_NUT && taken_over(i)) return i;
  return -1;
}

static int maple_place(void) {
  int first = world_first(my_world());
  for (int i = first; i < first + world_size(my_world()); i++) if (check_of(i)->treasure == MAPLE) return i;
  return -1;
}

enum { CANVAS = 0x54 };
static bool found_before(GB *gb, uint8_t id);
static const Picture *picture_at(int place);
bool rando_treasure_loaded(GB *gb, uint16_t obj) {
  if (!R.on) return false;
  uint8_t *o = object_at(gb, obj);
  R.canvas[obj >> 8 & 15] = 0;
  if (!game_seasons && W8(wActiveGroup) == 3 && W8(wActiveRoom) == 0xae && o[V_ID] == T_ECHOES) {
    // Nayru's vision teaches the tune of the harp that lay here, and that was the find already
    o[V_ID] = T_HEARTS;
    o[V_PARAM] = 0;
    o[V_TEXT] = 0xff;
    return true;
  }
  if (R.run.options & SWORDS && o[V_ID] == T_SWORD && o[V_PARAM] == 1 && !o[V_MARK]) {
    // The chest of the first sword in Seasons has given its thing already, and this is only held up; Impa in Ages has no sword to give
    int here = game_seasons ? place_here(gb, T_SWORD) : -1;
    if (game_seasons ? here < 0 : found_before(gb, T_SWORD)) return false;
    if (!game_seasons) snprintf(message, sizeof message, "%s", W8(wActiveLanguage) == 2 ? "Impa hat kein Schwert für dich. Es liegt irgendwo unter den Funden" : "Impa has no sword for you. It lies somewhere among the finds");
    o[V_ID] = T_HEARTS;
    o[V_PARAM] = 0;
    o[V_TEXT] = 0xff;
    o[V_38] = 0;
    o[V_GRAB] = (uint8_t)((o[V_GRAB] & ~7) | 1);
    o[V_SUBID] = here >= 0 ? (uint8_t)(own_gfx(here) < SHOP_PICTURES ? own_gfx(here) : CANVAS) : 0;
    if (here >= 0 && (thing_at(here)->id == T_FLUTE || (world_of(R.item[here]) & 1) != 1) && picture_at(here)) o[V_SUBID] = CANVAS;
    R.canvas[obj >> 8 & 15] = (uint16_t)(o[V_SUBID] == CANVAS ? here + 1 : 0);
    return true;
  }
  int i = place_here(gb, o[V_ID]);
  if (i < 0 && o[V_ID] == T_TRADE && R.run.options & TRADES) {
    i = maple_place();
    if (i < 0 || o[V_PARAM] != check_of(i)->param) return false;
    o[0x33] = 0;                        // she gives it anywhere: that room's own thing is not taken with it
  }
  if (i < 0) return false;
  o[V_ID] = T_HEARTS;                   // no hearts at all: rando_treasure_given does the giving
  o[V_PARAM] = 0;
  o[V_TEXT] = TEXT_INDEX;
  bool here = thing_at(i)->id != T_FLUTE && (world_of(R.item[i]) & 1) == (game_seasons ? 1 : 0) && own_gfx(i) < SHOP_PICTURES;
  o[V_SUBID] = (uint8_t)(here || !picture_at(i) ? own_gfx(i) : CANVAS);        // see looks
  R.canvas[obj >> 8 & 15] = (uint16_t)(o[V_SUBID] == CANVAS ? i + 1 : 0);
  if ((o[V_GRAB] & 7) == 3) o[V_GRAB] = (uint8_t)((o[V_GRAB] & ~7) | 1);       // no sword to swing
  o[V_38] = 0;
  if (check_of(i)->options == TRADES && check_of(i)->id == T_SWORD && R.finder[i]) {       // that sword comes twice, once with words and once to be held up
    o[V_TEXT] = 0xff;
    return true;
  }
  o[V_PLACE] = (uint8_t)i;
  o[V_PLACE + 1] = (uint8_t)(i >> 8);
  o[V_MARK] = MARK;
  return true;
}

// The low byte of the text a shop shows with what it sold (shopItemTextTable, subrosianShop's table_78b1)
static uint8_t *shop_table(GB *gb, int bank, int address) { return (uint8_t *)gb->rom + (size_t)bank * 0x4000 + (address & 0x3fff); }
static uint8_t shop_text(GB *gb, uint8_t object, uint8_t subid) {
  static const uint8_t market[] = {0x41, 0, 0x4b, 0x4b, 0x17, 0x54, 0x54, 0x54, 0x54, 0x4f, 0x1f, 0x50, 0x4c, 0x45, 0x4e};
  if (object == OBJ_MARKET) return subid < sizeof market ? market[subid] : 0x4b;
  return shop_table(gb, SYMBANK(shopItemTextTable), SYM(shopItemTextTable))[subid];
}

void rando_treasure_given(GB *gb, uint16_t obj, uint8_t *id, uint8_t *param) {
  if (!R.on || gb != R.gb || (obj >> 8 & 0xf0) != 0xd0) return;                 // not in widescreen's copy
  uint8_t *o = object_at(gb, (uint16_t)((obj & 0xff00) | 0x40));
  uint16_t text = TEXT_INDEX;
  int place = -1;
  if (!o[0]) return;
  if (o[1] == OBJ_TREASURE && *id == T_HEARTS && !*param && o[V_MARK] == MARK) {
    place = o[V_PLACE] | o[V_PLACE + 1] << 8;
    o[V_MARK] = 0;
  } else if (o[1] == OBJ_ESSENCE && *id == T_ESSENCE) {
    place = place_here(gb, T_ESSENCE);
    text = (uint8_t)(0x0e + (*param & 7));
  } else if (o[1] == OBJ_SHOP || o[1] == OBJ_MARKET) {
    place = place_here(gb, (uint8_t)((o[1] == OBJ_SHOP ? SHOP_ITEM : MARKET_ITEM) | (o[2] & 0x3f)));
    text = shop_text(gb, o[1], o[2] & 0x3f);
  } else if (o[1] == OBJ_EGG && game_seasons && *id == T_TRADE && R.run.options & TRADES) {
    place = maple_place();
    text = 0x005c;
  } else if (o[1] == OBJ_SWORD_CHEST && game_seasons && *id == T_SWORD) {
    place = place_here(gb, T_SWORD);
    text = 0x001c;
  } else if (o[1] == OBJ_GASHA) {
    place = next_nut();
    R.nut = place + 1;                  // 0: this one is the game's own
    if (place < 0) return;
    o[2] = 1;                           // speaks and sounds like a ring
    text = 0x3504;
    W8(wGashaSpotFlags) |= 2;           // the piece of heart is one of the places
  }
  if (place < 0 || place >= R.places) return;
  if (o[1] != OBJ_TREASURE && o[1] != OBJ_GASHA && check_of(place)->options != STORES && *id != check_of(place)->id) return;       // the seeds that come with a satchel
  *id = T_HEARTS;
  *param = 0;
  show_found(gb, place, text);          // before giving: it says which of two alike this will be
  int to = world_of(R.item[place]);
  fprintf(stderr, "randomizer: found %s for %s, player %d (room %x:%02x)\n", thing_at(place)->en, world_name(to), to / 2 + 1, check_of(place)->group, check_of(place)->room);
  if ((to == my_world() || ((thing_at(place)->id == T_FLUTE || in_bag(thing_at(place)->id)) && ours(to))) && !R.finder[place]) R.quiet = place + 1;
  write_down(place, R.run.player);
}

// --- what the owl statues know ----------------------------------------------------------------------

// A statue tells what the hints that are bought tell, too: the next thing that brings Link on and that he can get to. It says so
// again until that is found, then the next one. The first reading says it, the second is the game's own text, which may be about the room.
enum { TREE_BANK = 0x0d };
enum { OWLS = 32, HINT_LINE = 16, OWL_STATUE = 0x13, BOUGHT = 0xff };         // BOUGHT: no statue said it, it was paid for
static struct { uint16_t place[2 * PLACES]; uint8_t by[2 * PLACES], statue[2 * PLACES]; int n, sent; uint8_t read[2][OWLS]; GB *gb; uint16_t shown; } owls;

static bool hinted(int place) { for (int i = 0; i < owls.n; i++) if (owls.place[i] == place) return true; return false; }
static bool bought(int place) { for (int i = 0; i < owls.n; i++) if (owls.place[i] == place && owls.statue[i] == BOUGHT) return true; return false; }
static void hint_known(int place, int player, int statue, bool store) {         // statue: world * OWLS + its number
  // what an owl said about a place can still be bought, because that tells more
  if (place < 0 || place >= R.places || player < 1 || player > PLAYERS || (statue == BOUGHT ? bought(place) : hinted(place))) return;
  owls.place[owls.n] = (uint16_t)place;
  owls.statue[owls.n] = (uint8_t)statue;
  owls.by[owls.n++] = (uint8_t)player;
  if (!store) return;
  char path[1200];
  snprintf(path, sizeof path, "%shints.txt", R.dir);
  FILE *f = fopen(path, "a");
  if (!f) { fprintf(stderr, "randomizer: could not write %s\n", path); return; }
  fprintf(f, "%d %d %d\n", place, player, statue);
  fclose(f);
}
static void read_hints(void) {
  char path[1200];
  int place, player, statue;
  memset(&owls, 0, sizeof owls);
  snprintf(path, sizeof path, "%shints.txt", R.dir);
  FILE *f = fopen(path, "r");
  if (!f) return;
  while (fscanf(f, "%d %d %d", &place, &player, &statue) == 3) hint_known(place, player, statue, false);
  fclose(f);
}

// Into the lines of a text box, as many letters as fit in each.
static void wrap(const char *s, char *out, size_t size) {
  int col = 0;
  size_t n = 0;
  while (*s) {
    size_t len = strcspn(s, " ");
    int letters = 0;
    for (size_t i = 0; i < len; i++) letters += (s[i] & 0xc0) != 0x80;
    if (n + len + 2 >= size) break;
    if (col && col + 1 + letters > HINT_LINE) { out[n++] = '\n'; col = 0; }
    else if (col) { out[n++] = ' '; col++; }
    memcpy(out + n, s, len);
    n += len;
    col += letters;
    s += len + (s[len] == ' ');
  }
  out[n] = 0;
}

// Mystery seeds come late, so in a run a statue also answers who stands before it and presses A.
static void owls_asked(GB *gb) {
  if (!(W8(wGameKeysJustPressed) & JOY_A) || W8(wTextIsActive) || W8(wOpenedMenuType)) return;
  const uint8_t *link = &gb->wram[1][w1Link_enabled & 0xfff];
  static const int8_t ahead[4][2] = {{-14, 0}, {0, 14}, {14, 0}, {0, -14}};
  for (int i = 0; i < 16; i++) {
    uint8_t *o = &gb->wram[1][i << 8 | 0xc0];
    if (!o[0] || o[1] != OWL_STATUE || o[4] != 1) continue;
    int y = link[0x0b] + ahead[link[8] & 3][0] - o[0x0b], x = link[0x0d] + ahead[link[8] & 3][1] - o[0x0d];
    if (y > 9 || y < -9 || x > 9 || x < -9) continue;
    o[4] = 2;                           // as a mystery seed wakes it
    o[6] = 0x32;
    return;
  }
}

// --- hints that are bought --------------------------------------------------------------------------

const char *const rando_dungeon_names[2][9][2] = {              // by world and number: English, German; as the games have them
  {{"", ""}, {"Spirit's Grave", "Geistergruft"}, {"Wing Dungeon", "Flügelhöhle"}, {"Moonlit Grotto", "Mondscheingrotte"}, {"Skull Dungeon", "Schädelhöhle"}, {"Crown Dungeon", "Kronenkaverne"},
   {"Mermaid's Cave", "Nixenhöhle"}, {"Jabu-Jabu's Belly", "Jabu-Jabus Bauch"}, {"Ancient Tomb", "Antikes Grabmal"}},
  {{"", ""}, {"Gnarled Root Dungeon", "Knorrwurzelhöhle"}, {"Snake's Remains", "Schlangengrube"}, {"Poison Moth's Lair", "Giftmottenhöhle"}, {"Dancing Dragon Dungeon", "Tanzdrachenhöhle"},
   {"Unicorn's Cave", "Einhornhöhle"}, {"Ancient Ruins", "Antike Ruinen"}, {"Explorer's Crypt", "Forschergruft"}, {"Sword & Shield Dungeon", "Schwert-Schild-Höhle"}}};
const char *const rando_door_names[2][9][2] = {                 // the region an entrance is in, by the games' maps
  {{"", ""}, {"Yoll Graveyard", "Yoll-Friedhof"}, {"Deku Forest, past", "Deku-Wald, Vergangenheit"}, {"Crescent Island", "Sichelinsel"}, {"Symmetry Village", "Symmetria-Dorf"}, {"Rolling Ridge", "Kugelkamm"},
   {"Rolling Ridge, past", "Kugelkamm, Vergangenheit"}, {"Zora Village", "Zora-Dorf"}, {"Sea of No Return, past", "Meer ohne Wiederkehr, Verg."}},
  {{"", ""}, {"North Horon", "Nord-Horon"}, {"Woods of Winter", "Wintergehölz"}, {"Spool Swamp", "Spindelsumpf"}, {"Mt. Cucco", "Federberg"}, {"Eyeglass Lake", "Brillensee"}, {"Tarm Ruins", "Tarm-Ruinen"},
   {"Graveyard, west coast", "Friedhof, Westküste"}, {"Subrosian Volcanoes", "Vulkane von Subrosia"}}};

static const char *place_name(int place, bool de) {
  const Check *c = check_of(place);
  if (!de) return c->where;
  const PlaceName *p = world_of(place) & 1 ? seasons_places_de : ages_places_de;
  size_t n = world_of(place) & 1 ? sizeof seasons_places_de / sizeof *p : sizeof ages_places_de / sizeof *p;
  for (size_t i = 0; i < n; i++) if (!strcmp(p[i].en, c->where)) return p[i].de;
  return c->where;
}
static bool brings_on(const Check *thing);
// The thing and exactly where it lies. boxed: for a text box, whose letters have no such mark.
static void exact_text(int place, bool de, bool boxed, char *out, size_t size) {
  static const char *const full[][2] = {{"Geist der Ewigk.", "Geist der Ewigkeit"}, {"Stimme d. Echos", "Stimme des Echos"}, {"Zerbr. Schwert", "Zerbrochenes Schwert"}, {"Schl. Maku-Pfad", "Schlüssel Maku-Pfad"}};
  const Check *thing = thing_at(place), *at = check_of(place);
  int w = world_of(place), to = world_of(R.item[place]), d = dungeon_of(at);
  char name[64], whose[64] = "", door[40] = "", where[96];
  const char *mark = boxed ? de ? " liegt hier:" : " lies here:" : " \xc2\xbb";
  if (d && d <= 8) {
    int e = entrance_of(w / 2, w & 1, d);
    if (e != ((w & 1) << 4 | d)) snprintf(door, sizeof door, de ? ", Eingang: %s D%d" : ", entrance: %s D%d", world_name(e >> 4), e & 15);
  }
  if (at->id == T_ESSENCE && !brings_on(thing)) {               // not what lies there counts, but that the dungeon is done
    snprintf(out, size, de ? "%s D%d (%s) schaffen: Das öffnet neue Wege%s" : "Finish %s D%d (%s): that opens new ways%s", world_name(w), d, rando_dungeon_names[w & 1][d][de], door);
    return;
  }
  snprintf(name, sizeof name, "%s", de ? thing->de : thing->en);
  for (size_t i = 0; de && i < sizeof full / sizeof *full; i++) if (!strcmp(name, full[i][0])) snprintf(name, sizeof name, "%s", full[i][1]);
  if (de && thing->id == T_BOSS_KEY) snprintf(name, sizeof name, "Großer Schlüssel%s", strrchr(thing->de, ' ') ? strrchr(thing->de, ' ') : "");
  bool both = thing->id == T_FLUTE || in_bag(thing->id);
  if (R.run.mode == RANDO_MULTI && !ours(to)) snprintf(whose, sizeof whose, de ? " für %s" : " for %s", coop_name(to / 2 + 1, de));
  else if (!both) snprintf(whose, sizeof whose, de ? " (für %s)" : " (for %s)", world_name(to));
  snprintf(where, sizeof where, "%s", place_name(place, de));
  if (!de && where[0] >= 'a' && where[0] <= 'z') where[0] = (char)(where[0] - 'a' + 'A');
  snprintf(out, size, "%s%s%s %s%s: %s%s", name, whose, mark, R.run.mode == RANDO_MULTI && !ours(w) ? coop_name(w / 2 + 1, de) : "", world_name(w), where, door);
}

bool rando_sells_hints(void) { return R.on && R.run.mode != RANDO_RUSH && !(R.run.options & RANDO_RACE); }

// Where nothing is mixed no find is written down: the save knows what Link has taken there. 1: he has it, 0: not yet, -1: that cannot be told, or
// it lies on the way, as the keys of a dungeon do. Then it counts as soon as he can get there.
static int taken(int place) {
  static const uint8_t page[2][8] = {{0, 1, 0, 1, 2, 3, 2, 3}, {0, 1, 1, 1, 2, 3, 2, 3}};      // flagLocationGroupTable
  const Check *c = check_of(place);
  int w = world_of(place), g = w & 1;
  if (mixed(c)) return R.finder[place] != 0;
  if (!ours(w) || c->options == DUNGEONS) return -1;
  static Progress now;
  const Progress *p = &asleep.p;
  if (R.gb && g == game_seasons) { now = progress_read(g, &R.gb->wram[0][PROGRESS_FILE]); p = &now; }
  else if (!asleep.there || asleep.seasons != g) return R.gb ? 0 : -1;
  if (c->id == T_ESSENCE) return p->essences >> (c->param & 7) & 1;
  if (c->id == T_ROD) return p->seasons >> (c->param & 3) & 1;
  if (c->options & (CHESTS | BOSSES) && !(c->flags & REPEATS)) return p->rooms[page[g][c->group & 7] << 8 | c->room] >> 5 & 1;
  return progress_has(p, c->id);
}

// How far Link can get with exactly what he has now. have: a 1 or 0 for each place whose thing he has, as taken says.
static int in_reach(Have *h, const int8_t *have, uint8_t *open) {
  static uint8_t got[PLACES];
  memset(got, 0, sizeof got);
  int n;
  for (bool more = true; more;) {
    more = false;
    n = 0;
    for (int i = 0; i < R.places; i++) {
      bool there = got[i] || have[i] == 1 || reachable(h, i);
      open[i] = there;
      n += there;
      if (got[i] || !(have[i] == 1 || (there && have[i] < 0))) continue;
      got[i] = 1;
      const Check *here = check_of(i), *c = thing_at(i);
      if (here->id == T_ESSENCE) { h->n[world_of(i)][DONE + dungeon_of(here)] = 1; more = true; }
      if (is_key(c)) { h->n[world_of(R.item[i])][kind_of(c)]++; more = true; }
    }
  }
  return n;
}
static int8_t have_now[PLACES];
static uint8_t open_now[PLACES];
static Have bag_now;
static int look_around(void) {          // the three above, as things are
  memset(&bag_now, 0, sizeof bag_now);
  for (int i = 0; i < R.places; i++) have_now[i] = (int8_t)taken(i);
  return in_reach(&bag_now, have_now, open_now);
}

// Whether some place that is still shut asks for one more of this.
static bool asked_for(int place) {
  const Check *c = thing_at(place);
  int w = world_of(R.item[place]), kind = kind_of(c);
  for (int i = 0; i < R.places; i++) {
    if (open_now[i] || (world_of(i) ^ w) & ~1) continue;
    const Needs *n = needs_at(i);
    for (int k = 0; k < n->n; k++) {
      int from = (w & ~1) + n->need[k].world, what = n->need[k].kind;
      if (what == ANY_FLUTE && c->id == T_FLUTE) {
        int any = 0;
        for (int f = 0; f < 3; f++) any += bag_now.n[w & ~1][FLUTE_KINDS + f] + bag_now.n[w | 1][FLUTE_KINDS + f];
        if (!any) return true;
      }
      if (what != kind || (from != w && !in_bag(c->id) && !(borrows() && carried_over(c->id)))) continue;
      if (carried(&bag_now, from, what) < n->need[k].count) return true;
    }
    for (int k = 0; k < n->blades; k++) if (kind == T_SWORD && (w & ~1) + n->blade[k].world == w && !bag_now.n[w][T_SWORD]) return true;
  }
  return false;
}
static bool brings_on(const Check *thing) { return is_key(thing) || thing->id == T_ESSENCE; }

// The place worth telling of. Link can get there with what he has at this moment, nobody has been there, and it was not told of yet. First
// come the things that by themselves open new places, the more the better, then the keys of a dungeon that do, then a dungeon's end that
// does, then what is asked for together with something else, and at last the essences that the finale takes. -1: there is none.
int rando_next_place(void) {
  static uint8_t then[PLACES];
  static Have h;
  if (!R.on || R.run.mode == RANDO_RUSH) return -1;
  int now = look_around(), best = -1;
  long most = 0;
  for (int i = 0; i < R.places; i++) {
    const Check *c = thing_at(i);
    bool end = check_of(i)->id == T_ESSENCE;
    if (!open_now[i] || have_now[i] || !(brings_on(c) || end) || hinted(i) || !ours(world_of(i))) continue;           // in a multiworld the others open their chests themselves
    memset(&h, 0, sizeof h);
    have_now[i] = 1;
    int gain = in_reach(&h, have_now, then) - now;
    have_now[i] = 0;
    bool key = c->options == DUNGEONS, mine = ours(world_of(R.item[i]));
    int rank = gain > 0 ? !brings_on(c) ? 4 : key ? 5 : 6 : is_key(c) && asked_for(i) ? key ? 2 : 3 : c->id == T_ESSENCE ? 1 : 0;
    long worth = rank ? rank * 100000L + (mine ? 50000 : 0) + gain : 0;
    if (worth > most) { most = worth; best = i; }
  }
  return best;
}
bool rando_reach(int place) { look_around(); return open_now[place]; }
int rando_next_hint(void) { return rando_sells_hints() ? rando_next_place() : -1; }

bool rando_owl(GB *gb, uint8_t subid) {
  if (!R.on || gb != R.gb) return false;
  int g = game_seasons ? 1 : 0;
  uint16_t text = (uint16_t)(0x3900 | subid);
  subid &= OWLS - 1;
  if (owls.gb) { texts_drop(owls.gb, owls.shown); owls.gb = NULL; }
  if (owls.read[g][subid]++ & 1) return false;                  // now what it says in the game
  int statue = my_world() * OWLS + subid, place = -1;
  look_around();
  for (int i = 0; i < owls.n; i++) if (owls.statue[i] == statue && have_now[owls.place[i]] != 1 && open_now[owls.place[i]]) place = owls.place[i];
  if (place < 0) place = rando_next_place();
  if (place < 0) return false;
  char line[220], lines[260];
  exact_text(place, german(gb), true, line, sizeof line);
  wrap(line, lines, sizeof lines);
  texts_put(gb, text, lines);
  owls.gb = gb;
  owls.shown = text;
  hint_known(place, R.run.player, statue, true);
  exact_text(place, false, false, line, sizeof line);
  fprintf(stderr, "randomizer: owl %d: %s\n", subid, line);
  return true;
}

void rando_buy_hint(int place) {
  char line[200];
  hint_known(place, R.run.player, BOUGHT, true);
  exact_text(place, false, false, line, sizeof line);
  fprintf(stderr, "randomizer: hint bought: %s\n", line);
}

int rando_hints(void) { return R.on ? owls.n : 0; }
RandoHint rando_hint(int i) {               // begin with 0
  RandoHint h = {0};
  int k = owls.n - 1 - i;
  if (k < 0 || i < 0) return h;
  h.bought = owls.statue[k] == BOUGHT;
  int place = owls.place[k];
  exact_text(place, false, false, h.text[0], sizeof h.text[0]);
  exact_text(place, true, false, h.text[1], sizeof h.text[1]);
  h.finder = owls.by[k];
  if (!i) look_around();                // for the whole list
  h.done = have_now[place] == 1;
  h.open = open_now[place];
  return h;
}

static void send_hints(void) {
  while (owls.sent < owls.n) {
    uint8_t e[NET_EVENT_BYTES] = {E_HINT};
    int n = 0;
    for (int i = 0; i < 4; i++) e[1 + i] = (uint8_t)(R.id >> i * 8);
    for (; n < HINTS_AN_EVENT && owls.sent + n < owls.n; n++) {
      int v = owls.place[owls.sent + n] | owls.by[owls.sent + n] << 14;
      e[6 + n * 3] = (uint8_t)v;
      e[7 + n * 3] = (uint8_t)(v >> 8);
      e[8 + n * 3] = owls.statue[owls.sent + n];
    }
    e[5] = (uint8_t)n;
    if (!net_send_event(e)) return;
    owls.sent += n;
  }
}

// --- the shops --------------------------------------------------------------------------------------

// The text with which a mixed thing is offered (shopkeeperScript_purchaseItem, syrupScript, subrosianShop)
static uint16_t offer_text(uint8_t object, uint8_t subid) {
  if (object == OBJ_MARKET) switch (subid) {
  case 0x04: return 0x2b01;
  case 0x05: case 0x06: case 0x07: case 0x08: return 0x2b03;
  case 0x0a: return 0x2b05;
  case 0x0b: return 0x2b0a;
  case 0x0c: return 0x2b06;
  default: return 0x2b04;
  }
  switch (subid) {
  case 0x01: return 0x0e02;
  case 0x03: return 0x0e03;
  case 0x04: return 0x0e04;
  case 0x07: case 0x09: return 0x0d01;
  case 0x00: return game_seasons ? 0x0e1c : 0x0e09;
  case 0x05: return game_seasons ? 0x0e1e : 0x0e25;
  case 0x08: case 0x0a: return 0x0d05;
  case 0x14: return 0x0e09;
  case 0x15: return 0x0e01;
  }
  return 0x0e1d;
}

static int own_price(GB *gb, uint8_t subid) {           // when the prices are not mixed
  uint8_t value = shop_table(gb, SYMBANK(shopItemPrices), SYM(shopItemPrices))[subid];
  for (size_t i = 0; i < sizeof price_list / sizeof *price_list; i++) if (price_list[i].value == value) return price_list[i].cost;
  return 500;
}

static struct { const uint8_t *rom; int room; uint16_t text[8]; int n; uint8_t held; } offers;
static void offer(GB *gb, uint16_t text, const char *line) {
  texts_put(gb, text, line);
  for (int i = 0; i < offers.n; i++) if (offers.text[i] == text) return;
  if (offers.n < 8) offers.text[offers.n++] = text;
}

// What is sold again and again: while the first is still to be had it is the mixed thing, at its price; after that the
// goods and the prices are the game's own. The tables are those of the app's own copy of the ROM. And nobody has it
// already: whether Link has room for hearts, bombs or a shield is not asked.
static const struct { uint8_t slot, subid, value, replaced; } shelf[] = {     // replaced: the bit that makes it the flute or a better shield
  {0x01, 0x01, 0x04, 0x08}, {0x03, 0x03, 0x07, 0x02}, {0x03, 0x13, 0x07, 0x20}, {0x04, 0x04, 0x05, 0},
  {0x07, 0x07, 0x10, 0x10}, {0x07, 0x09, 0x10, 0}, {0x08, 0x08, 0x10, 0x10}, {0x08, 0x0a, 0x10, 0x40}};
static void shelves(GB *gb) {
  uint8_t *prices = shop_table(gb, SYMBANK(shopItemPrices), SYM(shopItemPrices)), *swaps = shop_table(gb, SYMBANK(shopItemReplacementTable), SYM(shopItemReplacementTable));
  int place[0x0b] = {0}, first = world_first(my_world());
  for (int i = first; i < first + world_size(my_world()); i++) {
    const Check *c = check_of(i);
    if (c->flags & REPEATS && c->treasure >= SHOP_ITEM && c->treasure < SHOP_ITEM + 0x0b && taken_over(i)) place[c->treasure & 0x3f] = i + 1;
  }
  for (size_t k = 0; k < sizeof shelf / sizeof *shelf; k++) {
    int i = place[shelf[k].slot] - 1;
    prices[shelf[k].subid] = i >= 0 && R.price[i] ? price_list[R.price[i]].value : shelf[k].value;
    if (shelf[k].slot < 7) swaps[shelf[k].subid * 4 + 1] = i >= 0 ? 0 : shelf[k].replaced;
  }
  int syrup = GV(0x5f, 0x43);
  uint8_t *keeper = NULL;
  bool ours = false;
  for (int i = 0; i < 16; i++) {
    uint8_t *o = &gb->wram[1][i << 8 | 0x40];
    if (!o[0]) continue;
    if (o[1] == 0x46 || o[1] == syrup) keeper = o;
    else if (o[1] == OBJ_SHOP && o[4] == 2) ours = place_here(gb, (uint8_t)(SHOP_ITEM | (o[2] & 0x3f))) >= 0;
  }
  if (keeper && ours) keeper[keeper[1] == syrup && game_seasons ? 0x3a : 0x38] = 0;
}

// While Link is in a shop, what is said about each mixed thing there is what it really is.
static void shops(GB *gb) {
  int here = W8(wActiveGroup) << 8 | W8(wActiveRoom);
  if (offers.n && (offers.rom != gb->rom || offers.room != here)) {
    if (offers.rom == gb->rom) for (int i = 0; i < offers.n; i++) texts_drop(gb, offers.text[i]);
    offers.n = 0;
  }
  if (!threads_parked(gb) || !loadout_file_running(gb) || W8(wTextIsActive)) return;
  uint8_t held = 0;
  offers.rom = gb->rom;
  offers.room = here;
  for (int i = 0; i < 16; i++) {
    uint8_t *o = &gb->wram[1][i << 8 | 0x40];
    if (!o[0] || (o[1] != OBJ_SHOP && o[1] != OBJ_MARKET)) continue;
    int place = place_here(gb, (uint8_t)((o[1] == OBJ_SHOP ? SHOP_ITEM : MARKET_ITEM) | (o[2] & 0x3f)));
    if (place < 0) continue;
    bool de = german(gb), market = o[1] == OBJ_MARKET;
    int to = world_of(R.item[place]), cost = price_list[R.price[place]].cost;
    uint16_t text = offer_text(o[1], o[2] & 0x3f);
    const char *name = thing_name(gb, place, de);
    char line[200], whose[40], ask[40];
    const char *player = coop_name(to / 2 + 1, de);
    snprintf(whose, sizeof whose, "in %s", for_world(place, de));
    if (cost && market) {               // the object holds its price: a second thing asked for, how many, ore chunks
      o[0x37] = o[0x38] = 0;
      o[0x39] = price_list[R.price[place]].value;
    }
    static const uint8_t ores[] = {0, 0, 0, 0, 0, 30, 40, 50, 70, 0, 0, 25, 10};
    int thing = o[2] & 0x3f;
    if (market && !cost && thing < (int)sizeof ores) cost = ores[thing];
    if (market && !cost) snprintf(ask, sizeof ask, "%s", thing == 4 ? (de ? "Für 20 Erz und\n10 Glut-Kerne!" : "20 Ore Chunks +\n10 Ember Seeds!") :
                                  thing == 0x0a ? (de ? "Für 5 Glut-Kerne!" : "5 Ember Seeds!") : de ? "Für 40 Erz und\n20 Duft-Kerne!" : "40 Ore Chunks +\n20 Scent Seeds!");
    else if (market) snprintf(ask, sizeof ask, de ? "Für %d Erz!" : "%d Ore Chunks!", cost);
    else snprintf(ask, sizeof ask, de ? "Nur %d Rubine!" : "%d Rupees!", cost ? cost : own_price(gb, o[2] & 0x3f));
    char buyer[40] = "";                // two lines at a time, so there are six: and whose it is
    if (R.run.mode == RANDO_MULTI) {
      snprintf(buyer, sizeof buyer, de ? "\nfür %s:" : "\nfor %s:", player);
      if (!strchr(ask, '\n')) snprintf(ask + strlen(ask), sizeof ask - strlen(ask), "%s", de ? "\nKaufen?" : "\nBuy it?");
    }
    snprintf(line, sizeof line, TEXT_RED "%s" TEXT_PLAIN "\n%s%s%s\n%s\n  " TEXT_CHOICE "O.K. " TEXT_CHOICE "%s%s", name, whose, buyer[0] ? "" : TEXT_WAIT, buyer, ask, de ? "Nein" : "No",
             market ? "" : text >> 8 == 0x0d ? TEXT_SYRUP_ANSWER : TEXT_SHOP_ANSWER);
    offer(gb, text, line);
    // two say more about what was theirs
    uint16_t after = text >> 8 == 0x0d ? 0x0d06 : game_seasons && text == 0x0e1e ? 0x0e27 : 0;
    if (after) offer(gb, after, de ? "Vielen Dank!" : "Thank you!");
    if (!market && o[4] == 2) {         // in his hands
      held = (uint8_t)(o[2] + 1);
      if (offers.held != held && !message[0])
        snprintf(message, sizeof message, de ? "%s in %s%s%s, %d Rubine" : "%s in %s%s%s, %d Rupees", name, for_world(place, de), R.run.mode == RANDO_MULTI ? de ? " für " : " for " : "",
                 R.run.mode == RANDO_MULTI ? player : "", cost ? cost : own_price(gb, o[2] & 0x3f));
    }
  }
  offers.held = held;
}

// What is for sale looks like what it is, also when only the other game has such a thing: the shop's object is set up as
// a treasure object whose picture nothing in a shop has, two sprites of 8 by 16, and the thing's own is painted over it.
static const Picture *picture_at(int place) {
  const Check *c = thing_at(place);
  int g = world_of(R.item[place]) & 1;
  if (c->id == T_FLUTE) return flutes_picture(c->param);
  return picture_of(g, c->id == T_ESSENCE ? 0x60 + (c->param & 7) : c->gfx[g]);
}
static int look_place(GB *gb, const uint8_t *o) {
  if (o[1] == OBJ_GASHA) return o[4] == 6 ? R.nut - 1 : -1;
  if (o[1] == OBJ_SWORD_CHEST) return game_seasons && R.run.options & SWORDS ? place_here(gb, T_SWORD) : -1;
  if (o[1] != OBJ_SHOP && o[1] != OBJ_MARKET) return -1;
  return place_here(gb, (uint8_t)((o[1] == OBJ_SHOP ? SHOP_ITEM : MARKET_ITEM) | (o[2] & 0x3f)));
}
bool rando_looks(GB *gb, const uint8_t *o, uint8_t *id, uint8_t *subid) {
  if (!R.on || gb != R.gb) return false;
  int place = look_place(gb, o);
  if (place < 0) return false;
  *id = OBJ_TREASURE;
  *subid = (uint8_t)(picture_at(place) ? CANVAS : own_gfx(place));
  return true;
}

// After each frame: the game loads its tiles again when a menu closes.
static void looks(GB *gb) {
  for (int i = 0; i < 16; i++) {
    uint8_t *o = &gb->wram[1][i << 8 | 0x40];
    if (!o[0] || !(o[0x1c] | o[0x1d])) continue;                // no picture yet; it gets ours before it is first drawn
    int place = look_place(gb, o);
    if (place < 0 && o[1] == OBJ_TREASURE && o[2] == CANVAS && R.canvas[i]) place = R.canvas[i] - 1;
    if (place < 0) continue;
    o[0x20] = 0x7f;
    const Picture *p = picture_at(place);
    if (!p) continue;
    o[0x1b] = o[0x1c] = (uint8_t)((o[0x1c] & 0xf8) | p->palette);
    o[0x1d] = (uint8_t)((o[0x1d] & 0xe0) | (i & 7) * 4);        // its own four tiles of the 32 of that sheet
    memcpy(&gb->vram[o[0x1c] >> 3 & 1][o[0x1d] * 16], p->tiles, sizeof p->tiles);
  }
}

// --- the ROM image ----------------------------------------------------------------------------------

// What the shops ask and which boss a room makes are in the game's tables: the app's own copy of the ROM
// is changed, once for each run.
static void rom_changes(GB *gb) {
  uint8_t *mark = texts_spare(gb), *rom = (uint8_t *)gb->rom;
  uint32_t was;
  if (!mark) return;
  memcpy(&was, mark, sizeof was);
  if (was == R.id) return;
  memcpy(mark, &R.id, sizeof R.id);
  int w = my_world(), first = world_first(w);
  for (int i = first; i < first + world_size(w); i++) {
    const Check *c = check_of(i);
    if (!R.price[i] || c->treasure >= MARKET_ITEM || c->flags & REPEATS) continue;           // see shelves
    shop_table(gb, SYMBANK(shopItemPrices), SYM(shopItemPrices))[c->treasure & 0x3f] = price_list[R.price[i]].value;
  }
  if (!(R.run.options & RANDO_BOSS_SWAP)) return;
  size_t found[9] = {0};
  for (int i = 0; i < 6 && bosses[w & 1][i].dungeon; i++) {
    const Boss *b = &bosses[w & 1][i];
    for (size_t at = 0; at + 6 < (size_t)TEXT_BANK * 0x4000 && !found[b->dungeon]; at++) if (rom[at] == 0xf7 && !memcmp(rom + at, b->bytes, 6)) found[b->dungeon] = at;
    if (!found[b->dungeon]) { fprintf(stderr, "randomizer: no %s in this ROM\n", b->name); return; }
  }
  for (int i = 0; i < 6 && bosses[w & 1][i].dungeon; i++) {
    int d = bosses[w & 1][i].dungeon;
    memcpy(rom + found[d], boss_of(w & 1, R.boss[w / 2][w & 1][d])->bytes, 6);
  }
}

// Mothula, and it alone, opens the way on in its own dungeon as it dies: a flag in its room and one in the
// room below, $43. Another boss there has to do that; and Mothula elsewhere must not touch that $43.
static void moth_flags(GB *gb) {
  static int room;
  static bool was;
  int here = W8(wActiveGroup) << 8 | W8(wActiveRoom), pair = my_world() / 2;
  bool came = here != room;
  room = here;
  if (!game_seasons || !(R.run.options & RANDO_BOSS_SWAP) || R.boss[pair][1][3] == 3 || W8(wActiveGroup) < 4) return;
  uint8_t *flags = &gb->wram[0][W8(wActiveGroup) == 4 ? 0x900 : 0xa00], bit = 0x80;
  if (here == 0x453) {
    bool won = flags[0x53] & 0x20;      // the heart is taken, or lies there
    for (int i = 2; i < 16; i++) { const uint8_t *o = &gb->wram[1][i << 8 | 0x40]; won |= o[0] && o[1] == OBJ_TREASURE && (o[V_MARK] == MARK || o[V_ID] == 0x2a); }
    if (won) { flags[0x53] |= bit; flags[0x43] |= bit; }
    return;
  }
  const Check *end = NULL;
  for (int i = 0; i < SEASONS_N; i++) if (seasons_checks[i].id == 0x2a && seasons_checks[i].options == BOSSES && (seasons_checks[i].group << 8 | seasons_checks[i].room) == here) end = &seasons_checks[i];
  if (!end || R.boss[pair][1][dungeon_of(end)] != 3) return;
  if (came) was = flags[0x43] & bit;
  else if (!was) flags[0x43] &= (uint8_t)~bit;
}

// --- the entrances ----------------------------------------------------------------------------------

static struct { bool pending, going; int world; uint8_t to[4]; bool started, mermaid_suit; uint8_t essences[2]; } trip;     // to: the first four warp variables

static void warp_out(uint8_t w[4], int g, int e) {
  const Door *d = &doors[g][e];
  w[0] = 0x80 | d->group; w[1] = d->room; w[2] = 0x80 | d->how; w[3] = d->pos;
}
static void warp_in(uint8_t w[4], int g, int d) {
  w[0] = 0x80 | doors[g][d].in_group; w[1] = doors[g][d].in_room; w[2] = 0x93; w[3] = 0xff;          // walks in from below
}

void rando_other_world(bool started, const Progress *p) {
  trip.started = started;
  trip.mermaid_suit = p && p->mermaid_suit;
  trip.essences[!game_seasons] = p ? p->essences : 0;
  asleep.there = p != NULL;
  asleep.seasons = !game_seasons;
  if (p) asleep.p = *p;
}

// What is behind an entrance is a secret until somebody has gone through it. That is kept in entrances.txt, a line "world dungeon" for each,
// and with the worlds shared everybody hears of it.
static void door_known(int g, int e, bool store) {
  if (g < 0 || g > 1 || e < 1 || e > 8 || gates.seen[g] >> (e - 1) & 1) return;
  gates.seen[g] |= (uint8_t)(1u << (e - 1));
  if (!store) return;
  gates.tell = true;
  char path[1200];
  snprintf(path, sizeof path, "%sentrances.txt", R.dir);
  FILE *f = fopen(path, "a");
  if (!f) { fprintf(stderr, "randomizer: could not write %s\n", path); return; }
  fprintf(f, "%d %d\n", g, e);
  fclose(f);
  int to = R.behind[my_world() / 2][g][e];
  fprintf(stderr, "randomizer: entrance %s D%d is known: %s D%d\n", world_name(g), e, world_name(to >> 4), to & 15);
}
static void read_doors(void) {
  char path[1200];
  int g, e;
  memset(&gates, 0, sizeof gates);
  snprintf(path, sizeof path, "%sentrances.txt", R.dir);
  FILE *f = fopen(path, "r");
  if (!f) return;
  while (fscanf(f, "%d %d", &g, &e) == 2) door_known(g, e, false);
  fclose(f);
}
int rando_door(bool seasons, int e) {
  if (!R.on || R.run.mode == RANDO_RUSH || e < 1 || e > 8) return 0;
  if (!(R.run.options & RANDO_ENTRANCES)) return seasons << 4 | e;
  return gates.seen[seasons] >> (e - 1) & 1 ? R.behind[my_world() / 2][seasons][e] : 0;
}
// Whoever has been in a dungeon's first room went in by the entrance it is behind: so runs from before 1.4.2 know theirs, too.
static void doors_used(GB *gb) {
  enum { VISITED = 0x10 };
  if (!(R.run.options & RANDO_ENTRANCES)) return;
  int g = game_seasons ? 1 : 0;
  for (int d = 1; d <= 8; d++) {
    const Door *in = &doors[g][d];
    if (!(gb->wram[0][(in->in_group == 4 ? 0x900 : 0xa00) + in->in_room] & VISITED)) continue;
    int at = entrance_of(my_world() / 2, g, d);
    door_known(at >> 4, at & 15, true);
  }
}
static void send_doors(void) {
  if (!gates.tell || R.run.mode != RANDO_SHARED) return;
  uint8_t e[NET_EVENT_BYTES] = {E_DOORS, (uint8_t)R.id, (uint8_t)(R.id >> 8), (uint8_t)(R.id >> 16), (uint8_t)(R.id >> 24), gates.seen[0], gates.seen[1]};
  if (net_send_event(e)) gates.tell = false;
}
static void hear_doors(const uint8_t *e, int from) {
  int g = -1, d = 0, news = 0;
  for (int w = 0; w < 2; w++) for (int k = 1; k <= 8; k++) if (e[5 + w] >> (k - 1) & 1 && !(gates.seen[w] >> (k - 1) & 1)) { g = w; d = k; news++; }
  bool tell = gates.tell, de = !R.gb || german(R.gb);
  for (int w = 0; w < 2; w++) for (int k = 1; k <= 8; k++) if (e[5 + w] >> (k - 1) & 1) door_known(w, k, true);
  gates.tell = tell;                    // he told everybody
  if (!news || message[0] || !(R.run.options & RANDO_ENTRANCES)) return;
  int to = R.behind[0][g][d];
  if (news == 1) snprintf(message, sizeof message, de ? "%s kennt jetzt einen Eingang: %s D%d führt in %s D%d" : "%s knows an entrance now: %s D%d leads to %s D%d", coop_name(from, de), world_name(g), d, world_name(to >> 4), to & 15);
}

void rando_warp(GB *gb) {
  if (!R.on || gb != R.gb || !(R.run.options & RANDO_ENTRANCES)) return;
  uint8_t *w = &gb->wram[0][wWarpDestGroup & 0xfff];            // group, room, transition, position
  uint8_t group = w[0] & 7, room = w[1], from = W8(wActiveGroup), from_room = W8(wActiveRoom);
  int here = game_seasons ? 1 : 0, pair = my_world() / 2, e = 0;
  bool de = german(gb);
  // out of a dungeon: by its door, or from its essence
  for (int d = 1; d <= 8; d++) {
    if ((group != doors[here][d].group || room != doors[here][d].room) && !(here && d == 2 && group == 0 && room == 0x8e)) continue;
    const Check *end = essence_place(d - 1);
    bool inside = (from >= 4 && W8(wDungeonIndex) == d) || (from == doors[here][d].in_group && from_room == doors[here][d].in_room) || (end && end->group == from && end->room == from_room);
    if (!inside) return;
    int at = entrance_of(pair, here, d), g = at >> 4;
    e = at & 15;
    if (g == here && e == d) return;
    if (g == here) warp_out(w, g, e);
    else {
      trip.pending = trip.going = true;
      trip.world = g;
      warp_out(trip.to, g, e);
      // he waits in Vasu's shop, where the traveller brings one, too
      w[0] = here ? 0x83 : 0x82; w[1] = here ? 0x91 : 0xee; w[2] = 0; w[3] = 0x51;
    }
    fprintf(stderr, "randomizer: left %s D%d by the entrance of %s D%d\n", world_name(here), d, world_name(g), e);
    return;
  }
  // into one: by a warp from the game's table, not where a file, a respawn or rando_arrive puts him
  if (from < 4 && !(w[0] & 0x80)) {
    for (int d = 1; d <= 8; d++) if (group == doors[here][d].in_group && room == doors[here][d].in_room) e = d;
    bool stairs = here && group == 4 && (room == 0x33 || room == 0x37);         // the side ways into the second of Seasons
    if (stairs) e = 2;
    if (!e) return;
    int to = R.behind[pair][here][e], g = to >> 4, d = to & 15;
    if (g == here && d == e) { door_known(here, e, true); return; }
    const char *no = NULL;
    if (g != here && !trip.started) no = de ? (g ? "Erst muss Seasons bis Horon-Dorf gespielt sein" : "Erst muss Ages bis Lynna-Stadt gespielt sein") : "Play the other world past its beginning first";
    else if (!g && d == 7 && !(here ? trip.mermaid_suit : owned(gb, T_MERMAID_SUIT))) no = de ? "Dahinter steht alles unter Wasser: nur mit Nixenanzug" : "It is flooded: you need the Mermaid Suit";
    if (no) {
      snprintf(message, sizeof message, "%s", no);
      warp_out(w, here, e);
    } else if (door_known(here, e, true), g == here) warp_in(w, g, d);
    else {
      trip.pending = trip.going = true;
      trip.world = g;
      warp_in(trip.to, g, d);
      warp_out(w, here, e);             // he waits in front of it
    }
    fprintf(stderr, "randomizer: entrance %s D%d leads to %s D%d%s\n", world_name(here), e, world_name(g), d, no ? ", closed" : "");
  }
}

bool rando_trip(void) {
  bool now = trip.pending;
  trip.pending = false;
  return now;
}

void rando_arrive(GB *gb) {
  if (!trip.going || trip.world != (game_seasons ? 1 : 0)) return;
  uint8_t *w = &gb->wram[0][wWarpDestGroup & 0xfff];
  memcpy(w, trip.to, 4);
  w[4] = 1;
  trip.going = false;
}

static void say(GB *gb, const Gift *g, int place) {
  int by = R.finder[place], from = world_of(place);
  bool de = german(gb), here = !(R.run.mode == RANDO_MULTI && from / 2 != R.run.player - 1);
  const char *name = de ? g->de : g->en, *to = game_seasons ? "Seasons" : "Ages";
  int n;
  if (by == R.run.player && here) n = snprintf(message, sizeof message, de ? "Aus %s: %s (%s)" : "From %s: %s (%s)", world_name(from), name, to);
  else n = snprintf(message, sizeof message, de ? "%s fand: %s (%s)" : "%s found: %s (%s)", coop_name(by, de), name, to);
  if (g->id == T_ESSENCE && !(W8(wEssencesObtained) >> g->param & 1))
    snprintf(message + n, sizeof message - (size_t)n, de ? ". Zählt, sobald Dungeon %d geschafft ist" : ". Counts once dungeon %d is done", g->param + 1);
  int have = rando_flutes(gb);
  if (g->id == T_FLUTE && have & (have - 1)) snprintf(message, sizeof message, de ? "%s! Select im Item-Menü wechselt" : "%s! Select in the item menu switches", name);
}

static bool flag_set(GB *gb, int flag) { return mem_rd(gb, (uint16_t)(wGlobalFlags + flag / 8)) >> (flag % 8) & 1; }

// The opening scenes are left out: a file that has not been through them begins in front of Vasu's shop, in the
// state they leave behind. Called as the game takes over a file, before it reads where Link stands.
// One screen south of where Impa is found she calls for help as Link goes up, and the game walks him to her: its scene there gives
// the controls back. With that scene left out nothing would, and he walked up for ever. Files from before CALL_ROOM was
// among the flags are put right, and so is a Link who is walking.
enum { CALL_ROOM = 0x7a, FOUND_ROOM = 0x6a, INPUT_LAST_FOR_EVER = 0xff };
static void impa_called(GB *gb) {
  if (game_seasons || !flag_set(gb, INTRO_DONE)) return;
  uint8_t *rooms = &gb->wram[0][0x700];
  if (rooms[FOUND_ROOM] & 0x40) rooms[CALL_ROOM] |= 0x40;
  if (W8(wUseSimulatedInput) == INPUT_LAST_FOR_EVER && W8(wSimulatedInputValue) == JOY_UP && !W8(wActiveGroup) && mem_rd(gb, wThreadStateBuffer + 15) == 1) {
    W8(wUseSimulatedInput) = W8(wSimulatedInputValue) = 0;
    W8(wMenuDisabled) = W8(wDisabledObjects) = 0;
  }
}

void rando_new_game(GB *gb) {
  if (!R.on || R.run.keep_intro || flag_set(gb, INTRO_DONE)) return;
  static const uint8_t ages[] = {INTRO_DONE, 0x21, 0x0c, 0x40, 0x41},           // seen as well: the Maku Tree vanish, Ralph at the portal, the first steps in the past
                       seasons[] = {INTRO_DONE, 0x21};
  uint8_t *flags = &gb->wram[0][wGlobalFlags & 0xfff], *rooms = &gb->wram[0][0x700], *start = &gb->wram[0][wDeathRespawnBuffer_group & 0xfff];
  for (size_t i = 0; i < (game_seasons ? sizeof seasons : sizeof ages); i++) {
    uint8_t f = game_seasons ? seasons[i] : ages[i];
    flags[f / 8] |= (uint8_t)(1u << f % 8);
  }
  if (game_seasons) {
    rooms[0x98] |= 0x40;                // Din was taken
    rooms[0xb6] |= 0x40;                // Impa has told of it
  } else {
    rooms[0x6a] |= 0x40;                // Impa was found
    rooms[CALL_ROOM] |= 0x40;           // and heard before that
    rooms[0x59] |= 0x80;                // the stone is moved
    rooms[0x39] |= 0x40;                // Veran took Nayru: there is a portal now
    rooms[0x38] |= 0x01;
    if (!W8(wMakuTreeState)) W8(wMakuTreeState) = 1;
  }
  const uint8_t at[] = {0, game_seasons ? 0xe8 : 0x58, 0, 2, 0x58, 0x58};       // group, room, season, facing, y, x
  memcpy(start, at, sizeof at);
}

// On Crescent Island the Tokays rob Link, and some of it comes back only for seeds that he may never find, or for his shovel. So with a run on they leave
// him everything (tokay.c), and whatever he has found and lost all the same, to them in an older version, in a trade or to a Like-like, comes back to him.
// So does the feather in Seasons: the Strange Brothers bury it, and the shovel may lie where only the feather leads.
static bool found_before(GB *gb, uint8_t id) {
  if (!game_seasons && id == T_HARP) return owned(gb, T_ECHOES) || owned(gb, T_ECHOES + 1) || owned(gb, T_ECHOES + 2);
  if (!game_seasons && ((id == T_SWORD && W8(wSwordLevel)) || (id == 0x16 && W8(wBraceletLevel)) || (id == T_SATCHEL && W8(wSeedSatchelLevel)))) return true;
  const uint8_t *n = received(gb);
  int had = n[0] | n[1] << 8, g = game_seasons ? 1 : 0;
  for (int i = 0; i < had && i < R.in_n[g]; i++) if (thing_at(R.incoming[g][i])->id == id) return true;
  return false;
}
static void lost(GB *gb) {
  static const uint8_t robbed[] = {T_SWORD, 0x15, T_HARP, T_FLIPPERS, T_SATCHEL, 0x01, T_BOMBS, 0x16, 0x17};
  for (size_t i = 0; i < sizeof robbed; i++) {
    uint8_t id = robbed[i];
    if (game_seasons && id != 0x01 && id != 0x17) continue;
    if (owned(gb, id) || !found_before(gb, id) || (id < 0x20 && !loadout_put_item(gb, id))) continue;
    gb->wram[0][(wObtainedTreasureFlags & 0xfff) + id / 8] |= (uint8_t)(1u << id % 8);
    if (id == T_SATCHEL) for (int k = 0; k < 5; k++) if (mem_rd(gb, (uint16_t)(wNumEmberSeeds + k))) gb->wram[0][(wObtainedTreasureFlags & 0xfff) + (T_EMBERS + k) / 8] |= (uint8_t)(1u << (T_EMBERS + k) % 8);
    W8(wStatusBarNeedsRefresh) = 0xff;
    fprintf(stderr, "randomizer: treasure %02x was lost and is back\n", id);
  }
}
// Five of the Tokays would hand back what the others took. They have done so for who has it, and hold nothing that lies among the finds.
static void holders(GB *gb) {
  static const struct { uint8_t group, room, id; } tokays[] = {{5, 0xca, T_SWORD}, {1, 0xcb, 0x15}, {1, 0xda, T_HARP}, {5, 0xcc, T_FLIPPERS}, {1, 0xbb, T_SATCHEL}};
  for (size_t i = 0; i < sizeof tokays / sizeof *tokays; i++) {
    if (tokays[i].group != W8(wActiveGroup) || tokays[i].room != W8(wActiveRoom)) continue;
    uint8_t id = tokays[i].id;
    bool among = id == T_SWORD && R.run.options & SWORDS;
    for (int k = 0; k < AGES_N && !among; k++) among = (ages_checks[k].id == id || (id == T_HARP && ages_checks[k].id == T_ECHOES)) && mixed(&ages_checks[k]);
    if (among || owned(gb, id)) gb->wram[0][(tokays[i].group == 5 ? 0xa00 : 0x800) + tokays[i].room] |= 0x40;
  }
}

// The way to the Maku Path of the past is open for good. Its portal beside Lynna City is there however the save came to be (with the intro kept, Veran leaves it
// behind); below the Maku Tree the portal back shows up only with the tree saved, and soft earth lies before the path.
static void maku_path(GB *gb) {
  enum { CITY = 0x039, BELOW = 0x148, SAVED = 0x12, EARTH = 0xcd, DUG = 0x3a, PAVING = 0x0c, SPOT = 0xd7 };
  int room = W8(wActiveGroup) << 8 | W8(wActiveRoom);
  uint8_t *tiles = &gb->wram[0][wRoomLayout & 0xfff];
  if (room == CITY && (!R.run.keep_intro || flag_set(gb, SAVED))) tiles[0x22] = SPOT;
  if (room != BELOW) return;
  if (tiles[0x31] == EARTH) tiles[0x31] = DUG;
  if (tiles[0x41] == EARTH) tiles[0x41] = DUG;
  if (tiles[0x45] == PAVING) tiles[0x45] = SPOT;
}

// --- the finale: how many essences ------------------------------------------------------------------

enum { MAKU_ROOM = 0x38, SEED_AGES = 0x35, SEED_SEASONS = 0x19, TREE_SAVED = 0x12 };
int rando_goal(bool *together) {
  int goal = rando_goal_of(R.run.options);
  *together = goal > GOAL_TOTAL;
  if (goal == GOAL_ALL) return 8;
  if (goal <= GOAL_TOTAL) return goal - GOAL_EACH;
  if (goal < GOAL_RANDOM) return goal - GOAL_TOTAL;
  uint64_t z = R.id * 0xbf58476d1ce4e5b9u;
  return 4 + (int)((z >> 40) % 11);
}
// Those in the save, and with a goal of its own also those found that wait for their dungeon.
static uint8_t essence_bits(bool seasons) {
  uint8_t bits = trip.essences[seasons];
  if (rando_goal_of(R.run.options) != GOAL_ALL) for (int i = 0; i < R.in_n[seasons]; i++) { const Check *c = thing_at(R.incoming[seasons][i]); if (c->id == T_ESSENCE) bits |= (uint8_t)(1u << (c->param & 7)); }
  return bits;
}
int rando_essences(bool seasons) { int n = 0; for (uint8_t b = essence_bits(seasons); b; b &= (uint8_t)(b - 1)) n++; return n; }
bool rando_goal_met(GB *gb) {
  bool together;
  int need = rando_goal(&together);
  trip.essences[game_seasons] = W8(wEssencesObtained);
  return rando_essences(game_seasons) + (together ? rando_essences(!game_seasons) : 0) >= need;
}

// Her scenes ask whether Link has any at all; those that wait for their dungeon are not in his bag yet.
static void have_essences(GB *gb) { gb->wram[0][(wObtainedTreasureFlags & 0xfff) + T_ESSENCE / 8] |= 1u << T_ESSENCE % 8; }

// In Ages the tree counts what it has said so far, and its seed comes at the fifteenth time. Here it comes with the essences, whatever was heard before, as soon as
// the tree is well again and has given what lay with her. The black tower asks for two more scenes at the dungeons: with the seed they are over.
static void maku_tree(GB *gb) {
  uint8_t *rooms = &gb->wram[0][0x700], *past = &gb->wram[0][0x800];
  if (flag_set(gb, SEED_AGES)) {
    rooms[0x90] |= 0x40;
    rooms[0xba] |= 0x40;
    past[0x76] |= 1;
    return;
  }
  if (W8(wActiveGroup) || W8(wActiveRoom) != MAKU_ROOM || !flag_set(gb, TREE_SAVED)) return;
  bool gave = false;
  for (int i = world_first(my_world()); i < world_first(my_world()) + world_size(my_world()); i++) if (check_of(i)->id == T_SATCHEL && check_of(i)->room == MAKU_ROOM && !check_of(i)->group) gave = R.finder[i] != 0;
  if (rando_goal_met(gb)) { if (gave) { W8(wMakuTreeState) = 0x0e; have_essences(gb); } }
  else if (W8(wMakuTreeState) == 0x0e) W8(wMakuTreeState) = 0x0d;
}

uint8_t rando_maku_stage(GB *gb, uint8_t stage) {
  if (!R.on || stage > 0x0b) return stage;
  if (flag_set(gb, SEED_SEASONS)) return W8(wc6e5) == 9 ? 0x0d : 0x0c;           // with fewer than all the game would not know
  if (!owned(gb, T_GNARLED_KEY)) return 0;              // she has the key of the first dungeon, whichever was done before
  if (rando_goal_met(gb)) { have_essences(gb); return 8; }
  return stage == 8 ? 7 : stage;
}

// What she says while it is not enough: how many there have to be.
static struct { GB *gb; uint16_t text; int have; } maku;
static void maku_says(GB *gb) {
  bool here = false, together;
  for (int i = 2; i < 16; i++) { const uint8_t *o = &gb->wram[1][i << 8 | 0x40]; here |= o[0] && o[1] == OBJ_MAKU_TREE; }
  static const uint8_t ages[] = {0, 0, 0x4f, 0x00, 0x03, 0x05, 0x07, 0x09, 0x0b, 0x0d, 0x10, 0x12, 0x14, 0x16}, seasons[] = {0x03, 0x05, 0x08, 0x0a, 0x0c, 0x11, 0x13, 0x15, 0, 0x06, 0x0e, 0x11};
  uint8_t at = game_seasons ? W8(ws_cc39) : W8(wMakuTreeState);
  here = here && (game_seasons ? at < sizeof seasons && at != 8 : at > 1 && at < sizeof ages) && !flag_set(gb, game_seasons ? SEED_SEASONS : SEED_AGES);
  uint16_t text = 0;
  int need = rando_goal(&together), have = 0;
  if (here && !game_seasons && at == 2 && !(gb->wram[0][0x700 + MAKU_ROOM] & 0x80)) here = false;         // first her own story
  if (here) {
    have = rando_goal_met(gb) ? need : rando_essences(game_seasons) + (together ? rando_essences(!game_seasons) : 0);
    text = (uint16_t)(game_seasons ? 0x1700 | (seasons[at] + (W8(wIsLinkedGame) ? 0x1b : 0)) : 0x0500 | ages[at]);
  }
  if (maku.gb && (maku.gb != gb || !here || maku.text != text)) { texts_drop(maku.gb, maku.text); maku.gb = NULL; }
  if (!here || (maku.gb && maku.have == have) || W8(wTextIsActive)) return;
  bool de = german(gb);
  char line[200], lines[240];
  const char *of = together ? de ? " aus beiden Welten" : " of both worlds" : de ? " dieser Welt" : " of this world";
  if (have < need) snprintf(line, sizeof line, de ? "Link! Für den Maku-Samen und das Finale brauche ich %d %s%s. Du hast %d!" : "Link! For the Maku Seed and the finale I need %d %s%s. You have %d!", need, need == 1 ? de ? "Essenz" : "Essence" : de ? "Essenzen" : "Essences", of, have);
  else snprintf(line, sizeof line, de ? "Link! Du hast alle Essenzen, die ich brauche. Komm gleich noch einmal zu mir!" : "Link! You have all the Essences I need. Come to me once more!");
  wrap(line, lines, sizeof lines);
  texts_put(gb, text, lines);
  maku.gb = gb;
  maku.text = text;
  maku.have = have;
}

// --- the portals of Ages lead back, too -------------------------------------------------------------

// Where one comes out of a portal the game puts none, as Link is to have the harp for the way back. In a run he may not: so there is always one.
static void portals(GB *gb) {
  static const struct { uint8_t group, room, pos; } out[] = {{1, 0x0b, 0x47}, {1, 0x13, 0x42}, {1, 0x13, 0x47}, {1, 0x1b, 0x24}, {1, 0x1d, 0x24}, {1, 0x20, 0x24}, {0, 0x20, 0x21}, {1, 0x39, 0x22}, {1, 0x3a, 0x21}, {1, 0x3c, 0x61},
    {1, 0x51, 0x44}, {1, 0x68, 0x13}, {1, 0xa9, 0x57}, {1, 0xcd, 0x26}, {0, 0x48, 0x45}, {0, 0xcd, 0x45}, {0, 0xd9, 0x18}};
  if (game_seasons || W8(wActiveGroup) > 1) return;
  for (size_t i = 0; i < sizeof out / sizeof *out; i++) {
    if (out[i].group != W8(wActiveGroup) || out[i].room != W8(wActiveRoom)) continue;
    if (out[i].group == 1 && out[i].room == 0x39 && R.run.keep_intro && !flag_set(gb, TREE_SAVED) && !flag_set(gb, 0x41)) continue;      // the first steps in the past
    uint8_t pos = out[i].pos, y = (uint8_t)((pos & 0xf0) | 8), x = (uint8_t)(pos << 4 | 8), *tile = &gb->wram[0][(wRoomLayout & 0xfff) + pos];
    bool there = false;
    uint8_t *room = NULL;
    for (int k = 15; k > 1; k--) {
      uint8_t *o = &gb->wram[1][k << 8 | 0x40];
      if (!o[0]) room = o;
      else there |= o[1] == OBJ_PORTAL && o[0x0b] == y && o[0x0d] == x;
    }
    if (there || !room || (*tile != 0xd7 && gb->wram[0][(wRoomCollisions & 0xfff) + pos])) continue;             // under a bush or the like it waits
    if (*tile != 0xd7) coop_world_set_tile(gb, pos, 0xd7);
    memset(room, 0, 0x40);
    room[0] = 1;
    room[1] = OBJ_PORTAL;
    room[0x0b] = y;
    room[0x0d] = x;
  }
}

// --- the trading sequence ---------------------------------------------------------------------------

const char *const rando_trade_names[2][12][2] = {
  {{"Poe Clock", "Poe-Uhr"}, {"Stationery", "Briefpapier"}, {"Stink Bag", "Stinkbeutel"}, {"Tasty Meat", "Leckerfleisch"}, {"Doggie Mask", "Hundemaske"}, {"Dumbbell", "Hantel"},
   {"Cheesy Mustache", "Schnurrbart"}, {"Funny Joke", "Witzebuch"}, {"Touching Book", "Zauberbuch"}, {"Magic Oar", "Zauberruder"}, {"Sea Ukulele", "Ukulele"}, {"Broken Sword", "Zerbr. Schwert"}},
  {{"Cuccodex", "Cuccodex"}, {"Lon Lon Egg", "Lon-Lon-Ei"}, {"Ghastly Doll", "Gruselpuppe"}, {"Iron Pot", "Eisentopf"}, {"Lava Soup", "Lavasuppe"}, {"Goron Vase", "Goronenvase"},
   {"Fish", "Fisch"}, {"Megaphone", "Megafon"}, {"Mushroom", "Pilz"}, {"Wooden Bird", "Holzvogel"}, {"Engine Grease", "Maschinenöl"}, {"Phonograph", "Grammofon"}}};
int rando_trades(bool seasons) {
  int bits = 0;
  if (!R.on || !(R.run.options & TRADES)) return 0;
  for (int i = 0; i < R.in_n[seasons]; i++) { const Check *c = thing_at(R.incoming[seasons][i]); if (c->id == T_TRADE) bits |= 1 << c->param; }
  return bits;
}

// The game knows one thing at a time, and everybody asks for his by looking at that one. So it is always the one that somebody here wants, when Link has
// it, and else the last he got. Nothing is given away, and who has had his thing asks no more.
static void trades(GB *gb) {
  enum { FOR_PATCH = 0x0c, BROKEN_SWORD = 0x0b, MAPLE_FLIES = 0x0e };
  if (!(R.run.options & TRADES)) return;
  int g = game_seasons ? 1 : 0, bits = 0, last = -1, want = -1, first = world_first(my_world()), here = W8(wActiveGroup) << 8 | W8(wActiveRoom);
  const uint8_t *n = received(gb);
  int had = n[0] | n[1] << 8;
  uint8_t *flags = &gb->wram[0][(wObtainedTreasureFlags & 0xfff) + T_TRADE / 8], bit = 1 << T_TRADE % 8;
  if (*flags & bit && W8(wTradeItem) == FOR_PATCH && !g) return;            // he is mending it this very moment
  bool maple = mem_rd(gb, w1Companion_enabled) && mem_rd(gb, w1Companion_id) == MAPLE_FLIES, over = false;
  for (int i = first; i < first + world_size(my_world()); i++) {
    const Check *c = check_of(i);
    int asked = trade_asked(c);
    if (asked < 0 || !(c->treasure == MAPLE ? maple : (c->group << 8 | c->room) == here || (!g && c->id == T_SWORD && here == 0x3be) || (g && c->id == T_SWORD && here == 0x4f8))) continue;
    if (R.finder[i] && c->id != T_TRADE && !g) over = true;                // Patch has nothing more to mend
    else if (!R.finder[i] || c->treasure != MAPLE) want = asked;
  }
  for (int i = 0; i < had && i < R.in_n[g]; i++) {
    const Check *c = thing_at(R.incoming[g][i]);
    if (c->id != T_TRADE || (over && c->param == BROKEN_SWORD)) continue;
    bits |= 1 << c->param;
    last = c->param;
  }
  if (want >= 0 && bits >> want & 1) last = want;
  if (maple && want < 0 && last == (g ? 1 : 8)) last = -1;                 // she has had it: nothing to swap
  if (last < 0) { *flags &= (uint8_t)~bit; return; }
  *flags |= bit;
  W8(wTradeItem) = (uint8_t)last;
}

// The seed trees bear all the time: in every season, however short ago somebody was there, and the one of Crescent Island though nobody has
// planted it. Whoever comes into the room finds the seeds.
static void seed_trees(GB *gb) {
  enum { ISLAND = 0xac, PLANTED = 0x80, SEASON_AT = 97, TREES = 6 };            // in the code of the seeds: a table with three bytes for each tree, the second is its season
  uint8_t *full = &gb->wram[0][wSeedTreeRefilledBitset & 0xfff];
  if (R.run.mode == RANDO_RUSH) return;
  if (!game_seasons) {
    gb->wram[0][0x700 + ISLAND] |= PLANTED;
    full[0] |= 0xe0;                    // below that are other things that take their time
    full[1] = 0xff;
    return;
  }
  full[0] |= 0xfc;
  static const uint8_t seeds[TREES][2] = {{0, 0x80}, {4, 0x40}, {1, 0x20}, {2, 0x10}, {3, 0x08}, {3, 0x04}};
  uint8_t *table = (uint8_t *)gb->rom + (size_t)TREE_BANK * 0x4000 + (SYM(enemyCode5a) & 0x3fff) + SEASON_AT;
  for (int i = 0; i < TREES; i++) if (table[i * 3] != seeds[i][0] || table[i * 3 + 2] != seeds[i][1]) return;
  for (int i = 0; i < TREES; i++) table[i * 3 + 1] = W8(wRoomStateModifier);
}

// Impa's scene ends in the Forest of Time, and one bush shuts it off from Lynna City: without a sword to give, it is left out.
void rando_room_loaded(GB *gb) {
  enum { ROOM = 0x69, AT = 0x42, BUSH = 0xc5, GRASS = 0x3a };
  if (!R.on) return;
  seed_trees(gb);
  if (!game_seasons) holders(gb), maku_path(gb), maku_tree(gb);
  if (game_seasons || !(R.run.options & SWORDS) || W8(wActiveGroup) || W8(wActiveRoom) != ROOM || owned(gb, T_SWORD)) return;
  uint8_t *tile = &gb->wram[0][(wRoomLayout & 0xfff) + AT];
  if (*tile == BUSH) *tile = GRASS;
}

// Without a sword the way on may hang on ember seeds or bombs, and both run out: Vasu fills up whoever comes in with few. So no way is ever shut for good.
static void supplies(GB *gb) {
  static int room;
  int here = game_seasons << 16 | W8(wActiveGroup) << 8 | W8(wActiveRoom), shop = game_seasons ? 1 << 16 | 0x391 : 0x2ee;
  bool came = here != room;
  room = here;
  if (!came || here != shop || !(R.run.options & TOOLS) || owned(gb, T_SWORD)) return;
  bool seeds = owned(gb, T_SATCHEL) && W8(wNumEmberSeeds) < 0x10, bombs = owned(gb, T_BOMBS) && W8(wNumBombs) < 0x10;       // both count in tens and ones
  if (seeds) coop_world_give(gb, T_EMBERS, 0x20, 0xff);
  if (bombs) coop_world_give(gb, T_BOMBS, 0x10, 0xff);
  if (!seeds && !bombs) return;
  bool de = german(gb);
  const char *what = seeds && bombs ? de ? "Glut-Kerne und Bomben" : "ember seeds and bombs" : seeds ? de ? "Glut-Kerne" : "ember seeds" : de ? "Bomben" : "bombs";
  snprintf(message, sizeof message, de ? "Vasu gibt dir %s, solange du kein Schwert hast" : "Vasu gives you %s while you have no sword", what);
}

void rando_frame(GB *gb) {
  if (!R.on) return;
  R.gb = gb;
  R.frames++;
  if (box.gb) {
    box.seen |= W8(wTextIsActive) != 0;
    if (box.gb != gb || (++box.frames > 5 && box.seen && !W8(wTextIsActive)) || (!box.seen && box.frames > 600)) box_end();
  }
  rom_changes(gb);
  shelves(gb);
  shops(gb);
  looks(gb);
  moth_flags(gb);
  if (threads_parked(gb) && loadout_file_running(gb)) { trip.essences[game_seasons] = W8(wEssencesObtained); trades(gb); if (R.frames % 8 == 0) maku_says(gb); }
  if (R.run.options & RANDO_FLUTES && threads_parked(gb) && loadout_file_running(gb)) flutes_frame(gb, rando_flutes(gb));
  if (!threads_parked(gb) || !loadout_file_running(gb) || !loadout_can_give(gb)) return;
  impa_called(gb);
  portals(gb);
  supplies(gb);
  owls_asked(gb);
  // in Ages it is Impa's, in the opening scenes that rando_new_game leaves out; runs from before SWORDS count on having it
  if ((R.run.options & RANDO_SWORD || (!game_seasons && !(R.run.options & SWORDS))) && flag_set(gb, INTRO_DONE) && !owned(gb, T_SWORD)) {
    in_hand(gb);
    coop_world_give(gb, T_SWORD, 1, 0xff);
  }
  if (R.frames % 32 == 0) {
    doors_used(gb);
    essences(gb);
    lost(gb);
    if (R.run.mode == RANDO_SHARED) taken_by_others(gb);
  }
  if (message[0]) return;
  int g = game_seasons ? 1 : 0;
  uint8_t *n = received(gb);
  int had = n[0] | n[1] << 8;
  if (had > R.in_n[g]) had = 0;         // the list was lost: count from the start
  if (had >= R.in_n[g]) return;
  int place = R.incoming[g][had++];
  n[0] = (uint8_t)had;
  n[1] = (uint8_t)(had >> 8);
  Gift gift = gift_of(gb, thing_at(place));
  if (nothing_new(gb, thing_at(place), &gift)) { if (R.quiet == place + 1) R.quiet = 0; return; }
  give_now(gb, &gift);
  if (gift.id == T_ESSENCE) essences(gb);
  if (R.quiet == place + 1) { R.quiet = 0; return; }            // the text box said it
  if (R.in_n[g] - had > 6 && !thing_at(place)->key) return;     // a whole evening's finds at once: only what opens a way is told, or it takes just as long again
  say(gb, &gift, place);
  fprintf(stderr, "randomizer: %s\n", message);
}

const char *rando_message(void) {
  static char out[sizeof message];
  if (!message[0]) return NULL;
  memcpy(out, message, sizeof out);
  message[0] = 0;
  return out;
}

// --- the other players ------------------------------------------------------------------------------

// An event: E_ITEM, the run's id (4 bytes), how many, then two bytes each: the place, and the finder in the
// top two bits. E_SETUP: mode | damage - 1 at bit 2 | fast enemies at 4 |
// the ninth and tenth option at 5 | the world to begin in at 7, players | the twelfth and thirteenth option at 2 | bosses shared at 4 | the eleventh option at 5 |
// the opening scenes kept at 7, options, seed; the fourteenth and all later options at 7 of its first ten letters, and at 7 of the next the third bit of the mode, of the four after it the rules, of the last RANDO_OWN. E_HINT: the run's id, how many, then three bytes each: the place, who read it, and the statue.
enum { FIRST_MORE = 13, MORE_OPTIONS = 10 };
static void send_found(void) {
  while (R.sent < R.founds) {
    uint8_t e[NET_EVENT_BYTES] = {E_ITEM};
    int n = 0;
    for (int i = 0; i < 4; i++) e[1 + i] = (uint8_t)(R.id >> i * 8);
    for (; n < ITEMS_AN_EVENT && R.sent + n < R.founds; n++) {
      int place = R.found[R.sent + n], v = place | R.finder[place] << 14;
      e[6 + n * 2] = (uint8_t)v;
      e[7 + n * 2] = (uint8_t)(v >> 8);
    }
    e[5] = (uint8_t)n;
    if (!net_send_event(e)) return;
    R.sent += n;
  }
}

void rando_net(uint32_t with) {
  uint8_t e[NET_EVENT_BYTES];
  if (R.on) {
    if (with & ~R.with) R.sent = owls.sent = 0, gates.tell = gates.seen[0] || gates.seen[1];     // someone new: all of it again, each drops what he has
    R.with = with;
    if (with && R.run.mode != RANDO_RIVALS) { send_found(); send_hints(); send_doors(); }
  }
  // with the worlds shared, or without a run, coop_world takes the others
  bool all = R.on && (R.run.mode != RANDO_SHARED || !with);
  while (net_peek_event(e)) {
    int from = 0;
    net_take_event(e, &from);
    if (e[0] < 0x10) { if (!all) coop_world_event(e, from); continue; }
    if (e[0] == E_HOOK) coop_hook_event(e, from);
    if (e[0] == E_CARRY) coop_carry_event(e, from);
    if (e[0] == E_PVP) coop_pvp_event(e, from);
    if (e[0] == E_PING || e[0] == E_GIFT) coop_share_event(e, from);
    if (e[0] == E_BOSS) coop_boss_event(e, from);
    if (e[0] == E_RACE) race_event(e, from);
    if (e[0] == E_HEARTS) rules_hearts_event(e, from);
    if (e[0] == E_RUSH) rush_event(e, from);
    if (e[0] == E_CHECKPOINT) checkpoint_event(e, from);
    if (e[0] == E_STORY) story_event(e, from);
    if (e[0] == E_FINALE && (!R.on || R.run.mode == RANDO_SHARED)) for (int g = 0; g < 2; g++) if (e[1] >> g & 1) finale_won_now(g);
    if (e[0] == E_SETUP) {
      RandoRun r = {.mode = (RandoMode)((e[1] & 3) | e[14] >> 7 << 2), .players = e[2] & 3, .keep_intro = e[2] >> 7, .shared_bosses = e[2] >> 4 & 1, .no_boss_bar = e[2] >> 6 & 1, .player = 1, .options = e[3] | (uint32_t)(e[1] >> 5 & 3) << 8 | (uint32_t)(e[2] >> 5 & 1) << 10 | (uint32_t)(e[2] >> 2 & 1) << 11 | (uint32_t)(e[2] >> 3 & 1) << 12, .start = e[1] >> 7,
                    .damage = (uint8_t)((e[1] >> 2 & 3) + 1), .fast = e[1] >> 4 & 1};
      for (int i = 0; i < 4; i++) r.rules |= (uint8_t)(e[5 + MORE_OPTIONS + i] >> 7 << i);
      char text[RANDO_SEED_MAX + 1] = {0};
      memcpy(text, e + 4, RANDO_SEED_MAX);
      for (int i = 0; i < MORE_OPTIONS; i++) r.options |= (uint32_t)(e[4 + i] >> 7) << (FIRST_MORE + i);
      r.options |= (uint32_t)(e[NET_EVENT_BYTES - 1] >> 7) << (FIRST_MORE + MORE_OPTIONS);
      for (int i = 0; i < RANDO_SEED_MAX; i++) text[i] &= 0x7f;
      if (r.mode != RANDO_OFF && (r.mode == RANDO_SOLO || !sensible(&r) || !rando_clean_seed(text, r.seed))) continue;
      invited.pending = true;
      invited.run = r;
    }
    if ((e[0] != E_ITEM && e[0] != E_HINT && e[0] != E_DOORS) || !R.on || R.run.mode == RANDO_RIVALS) continue;
    uint32_t id = e[1] | (uint32_t)e[2] << 8 | (uint32_t)e[3] << 16 | (uint32_t)e[4] << 24;
    if (id != R.id) continue;
    if (e[0] == E_DOORS) { if (R.run.mode == RANDO_SHARED) hear_doors(e, from); continue; }
    if (e[0] == E_ITEM) for (int i = 0; i < e[5] && i < ITEMS_AN_EVENT; i++) {
      int v = e[6 + i * 2] | e[7 + i * 2] << 8;
      write_down(v & 0x3fff, v >> 14);
    }
    else for (int i = 0; i < e[5] && i < HINTS_AN_EVENT; i++) {
      int v = e[6 + i * 3] | e[7 + i * 3] << 8;
      bool paid = e[8 + i * 3] == BOUGHT, news = !(paid ? bought : hinted)(v & 0x3fff) && v >> 14 == from, de = !R.gb || german(R.gb);
      hint_known(v & 0x3fff, v >> 14, e[8 + i * 3], true);
      if (news && !message[0]) snprintf(message, sizeof message, paid ? de ? "%s hat einen Hinweis gekauft: siehe Pause > Items > Hinweise" : "%s has bought a hint: see Pause > Items > Hints"
                                                              : de ? "%s hat eine Eule gelesen: siehe Pause > Items > Hinweise" : "%s has read an owl: see Pause > Items > Hints", coop_name(from, de));
    }
  }
}

bool rando_tell_finale(void) {
  uint8_t e[NET_EVENT_BYTES] = {E_FINALE, (uint8_t)(finale_won(false) | finale_won(true) << 1)};
  return e[1] ? net_send_event(e) : true;
}

bool rando_invite(const RandoRun *run) {
  uint8_t e[NET_EVENT_BYTES] = {E_SETUP, (uint8_t)((run->mode & 3) | ((run->damage ? run->damage : 1) - 1) << 2 | run->fast << 4 | (run->options >> 8 & 3) << 5 | run->start << 7),
                               (uint8_t)(run->players | (run->options >> 11 & 3) << 2 | run->shared_bosses << 4 | run->no_boss_bar << 6 | (run->options >> 10 & 1) << 5 | run->keep_intro << 7), (uint8_t)run->options};
  _Static_assert(4 + RANDO_SEED_MAX == NET_EVENT_BYTES, "a setup is one event");
  memcpy(e + 4, run->seed, RANDO_SEED_MAX);
  for (int i = 0; i < MORE_OPTIONS; i++) e[4 + i] |= (uint8_t)((run->options >> (FIRST_MORE + i) & 1) << 7);
  e[4 + MORE_OPTIONS] |= (uint8_t)(run->mode >> 2 << 7);
  e[NET_EVENT_BYTES - 1] |= (uint8_t)((run->options >> (FIRST_MORE + MORE_OPTIONS) & 1) << 7);
  for (int i = 0; i < 4; i++) e[5 + MORE_OPTIONS + i] |= (uint8_t)((run->rules >> i & 1) << 7);
  return net_send_event(e);
}

bool rando_invited(RandoRun *run) {
  if (!invited.pending) return false;
  invited.pending = false;
  *run = invited.run;
  return true;
}

void rando_checks(bool seasons, int *found, int *all) {
  int w = (R.run.mode == RANDO_MULTI ? 2 * (R.run.player - 1) : 0) + seasons;
  *found = *all = 0;
  if (!R.on) return;
  for (int i = world_first(w); i < world_first(w) + world_size(w); i++) if (mixed(check_of(i))) { ++*all; *found += R.finder[i] != 0; }
}

int rando_shared_finds(void) {
  int n = 0;
  if (R.on && (R.run.mode == RANDO_SHARED || R.run.mode == RANDO_MULTI)) for (int i = 0; i < R.places; i++) n += mixed(check_of(i)) && R.finder[i] && R.finder[i] != R.run.player && ours(world_of(R.item[i]));
  return n;
}

int rando_flutes(GB *gb) {
  int g = game_seasons ? 1 : 0, bits = 0;
  if (!R.on || !(R.run.options & RANDO_FLUTES)) return 0;
  const uint8_t *n = received(gb);
  int had = n[0] | n[1] << 8;
  for (int i = 0; i < had && i < R.in_n[g]; i++) {
    const Check *c = thing_at(R.incoming[g][i]);
    if (c->id == T_FLUTE) bits |= 1 << (c->param - 0x0b);
  }
  return bits;
}

int rando_got(bool seasons, uint8_t id, int param) {
  int n = 0;
  for (int i = 0; R.on && i < R.in_n[seasons]; i++) {
    const Check *c = thing_at(R.incoming[seasons][i]);
    n += c->id == id && (param < 0 || c->param == param);
  }
  return n;
}

// The one-time things of the original games that leave a mark in their room.
void rando_rooms(bool seasons, const uint8_t *flags, int *found, int *all) {
  static const uint8_t page[2][8] = {{0, 1, 0, 1, 2, 3, 2, 3}, {0, 1, 1, 1, 2, 3, 2, 3}};      // flagLocationGroupTable
  bool seen[0x400] = {0};
  *found = *all = 0;
  for (int i = 0; i < (seasons ? SEASONS_N : AGES_N); i++) {
    const Check *c = seasons ? &seasons_checks[i] : &ages_checks[i];            // all there are, whatever is mixed
    if (!(c->options & (CHESTS | DUNGEONS | BOSSES)) || c->flags & REPEATS) continue;
    int at = page[seasons][c->group & 7] << 8 | c->room;
    if (seen[at]) continue;
    seen[at] = true;
    ++*all;
    *found += flags[at] >> 5 & 1;
  }
}

int rando_small_keys(bool seasons, int dungeon) {
  int n = 0;
  for (int i = 0; i < checks_n(seasons); i++) n += check(seasons, i)->id == T_SMALL_KEY && check(seasons, i)->dungeon == dungeon;
  return n;
}

// The machines of both worlds are gone, and with them the texts we had put into them.
void rando_forget(void) {
  box.gb = maku.gb = owls.gb = R.gb = NULL;
  offers.rom = NULL;
  offers.n = 0;
  memset(&trip, 0, sizeof trip);
  memset(&asleep, 0, sizeof asleep);
}
