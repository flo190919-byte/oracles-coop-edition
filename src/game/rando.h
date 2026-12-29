#pragma once
// The randomizer: the finds of Ages and Seasons share one pool. Alone, or with everybody's progress
// shared, that is two worlds; when each player has worlds of his own, two for each. The seed and the
// options alone decide where everything is, so all computers work out the same table and only tell each
// other what was found.
//
// What was found, by anybody, is written down in the run's folder. The save file counts how much of
// what is for its world it was given, so a thing comes as soon as Link can take it, going back to an
// older save gives it again, and nothing comes twice. Everybody passes on all he knows of when someone
// connects, so nobody has to be there when another finds something for him.
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "game/progress.h"

struct GB;
#define RANDO_SEED_MAX 16               // characters

// SOLO: one player; SHARED: several with the same two worlds, each find is everybody's; MULTI: two worlds each; RIVALS: the same two worlds
// for everybody, but each plays them for himself and nothing is passed on: a race against each other.
// RUSH: nothing is mixed. One boss after the other, for one to three players (rush.h).
typedef enum { RANDO_OFF, RANDO_SOLO, RANDO_SHARED, RANDO_MULTI, RANDO_RIVALS, RANDO_RUSH } RandoMode;
// What is mixed; the rest stays where the original games have it.
enum {
  RANDO_CHESTS = 1,             // chests and things lying about
  RANDO_DUNGEONS = 2,           // small keys, boss keys, maps, compasses
  RANDO_GIFTS = 4,              // from people, shops and games
  RANDO_BOSSES = 8,             // their heart containers, and the essences
  RANDO_SWORD = 16,             // begin with the first sword
  RANDO_PRICES = 32,            // what the mixed things in the shops cost
  RANDO_ENTRANCES = 64,         // which dungeon is behind which of the sixteen entrances
  RANDO_BOSS_SWAP = 128,        // which boss waits at the end, within each game
  RANDO_GASHA = 256,            // what only gasha nuts hold: the first five of each world
  RANDO_STORES = 512,           // the first of each of the shops' ordinary goods, and what else the market has
  RANDO_ALL = 1023,             // everything that mixes something
  RANDO_CROSS = 1024,           // the things of one world can be used in the other (cross_items.h): that opens more ways
  RANDO_FLUTES = 2048,          // the flutes of Ricky, Dimitri and Moosh are three finds, for both worlds (flutes.h)
  RANDO_RULES = 4096,           // no switch: every run begun since 1.2 has it. It asks for more where the first dungeon of Ages could close a way
  RANDO_SWORDS = 8192,          // no switch either: in runs begun since 1.4.3 without RANDO_SWORD the first swords of both worlds are two finds, and all that takes one waits for it
  RANDO_TOOLS = 16384,          // nor this: in runs begun since 1.4.4 that have RANDO_SWORDS, other things make up for a sword where they really do (rando_swordless.h)
  RANDO_BAG = 32768,            // what both games know is found once for both worlds: satchel, bombs, flippers, feather, bracelet, shovel, boomerang
  RANDO_TRADES = 1 << 16,       // the trading sequences of both games, the last sword at the end of each, and the pieces of heart that lie about
  RANDO_GOAL = 31 << 17,        // how many essences the finale takes: see rando_goal
  RANDO_RACE = 1 << 22,         // a race: no spoiler, no save states, no way round (race.h). It is part of the seed, so nobody can look its places up in a normal run
  RANDO_OWN = 1 << 23,          // no switch: in runs begun since 1.2.9 with RANDO_CROSS only what the other game does not know crosses over, and no way counts on the rest
  RANDO_OPTIONS = (1 << 24) - 1
};
// The five bits of RANDO_GOAL: all eight of each world; 1 to 7 of each; 1 to 16 of both together; or the seed draws 4 to 14 of both together.
enum { GOAL_ALL = 0, GOAL_EACH = 0, GOAL_TOTAL = 7, GOAL_RANDOM = 24, GOAL_SHIFT = 17 };                // GOAL_EACH + n, GOAL_TOTAL + n
static inline uint32_t rando_goal_bits(int goal) { return (uint32_t)goal << GOAL_SHIFT; }
static inline int rando_goal_of(uint32_t options) { return (int)(options >> GOAL_SHIFT & 31); }
typedef struct {
  RandoMode mode;
  int players, player;          // up to 3; player is this one
  uint32_t options;
  // not part of what is mixed, and free to change:
  uint8_t start;                // the world to begin in, 0 Ages, 1 Seasons
  uint8_t damage;               // difficulty.h
  bool fast;
  bool keep_intro;              // the opening scenes are played
  bool shared_bosses;           // coop_boss.h
  bool no_boss_bar;             // the bar is not to be shown
  uint8_t rules;                // rules.h
  char seed[RANDO_SEED_MAX + 1];
} RandoRun;

// Works out where everything is. dir: the folder for this run's files, with a slash at the end. False
// when no solvable table comes out (does not happen) or the run makes no sense.
bool rando_start(const RandoRun *run, const char *dir);
void rando_stop(void);
void rando_forget(void);                // both machines were freed
bool rando_on(void);
const RandoRun *rando_run(void);        // mode RANDO_OFF when off
bool rando_same(const RandoRun *a, const RandoRun *b);
// The same for all players of a run and different for every other; 0 when off.
uint32_t rando_id(void);
// These options as a new run has them: with what is no switch.
uint32_t rando_new_options(uint32_t options);
// A seed as typed, in the form it is used: capitals, digits and dashes. False when nothing is left.
bool rando_clean_seed(const char *text, char out[RANDO_SEED_MAX + 1]);

// After each frame of the active game.
void rando_frame(struct GB *gb);
// The connection: call it every tick, randomizer or not. with: a bit (1 << number) for each player
// who is connected and in this run. Takes every event from byte 0x10 on, and all when no worlds are shared.
void rando_net(uint32_t with);
// The host tells who joined what is played (mode RANDO_OFF: the normal games); rando_invited is true
// once for each time that arrives, with everything but the player's number.
bool rando_invite(const RandoRun *run);
// With the worlds shared, or in the normal games: which last bosses are beaten (finale.h). False when it can't be sent yet.
bool rando_tell_finale(void);
bool rando_invited(RandoRun *run);
// A line for the player about something that arrived, or NULL.
const char *rando_message(void);

// For the engine. The treasure object at `obj` was just set up from the game's tables: when its place is in the
// pool it becomes what the seed put there (true).
bool rando_treasure_loaded(struct GB *gb, uint16_t obj);
// giveTreasure is about to give treasure *id with parameter *param, held by the object `obj`. A place's
// find is written down here, and they become a treasure that does nothing.
void rando_treasure_given(struct GB *gb, uint16_t obj, uint8_t *id, uint8_t *param);

// The game is about to go on with the file it has loaded: a new one is put past the opening scenes.
void rando_new_game(struct GB *gb);
// The room's layout has just been read from the ROM, and nothing is made of it yet.
void rando_room_loaded(struct GB *gb);
// The picture for a mixed thing in a shop or out of a gasha nut (looks.h).
bool rando_looks(struct GB *gb, const uint8_t *o, uint8_t *id, uint8_t *subid);
// Link is about to be put into the room of the warp variables: with the entrances mixed that may become
// another dungeon's first room, or the outside of another entrance.
void rando_warp(struct GB *gb);
// Where Link goes on in the other world, when a warp leads there. The world he leaves puts him somewhere
// he can be found again. True once for each trip; then rando_arrive, when that world can take him.
bool rando_trip(void);
void rando_arrive(struct GB *gb);
// What the world that is not active is ready for: Link can come there; he can dive in it.
void rando_other_world(bool started, const Progress *save);                // save: NULL when there is none

// An owl statue speaks: in a run it tells where something lies. rando_owl: showText is about to show the text of the
// statue with this subid; true when a hint was put in its place. What was told, by anybody, is kept in the run's folder.
bool rando_owl(struct GB *gb, uint8_t subid);
typedef struct { char text[2][220]; int finder; bool done, open, bought; } RandoHint;       // English, German; finder: who read or bought it; done: the thing is found; open: Link can get there now
int rando_hints(void);
RandoHint rando_hint(int i);            // the newest first
// For rupees the logic itself gives a hint: a thing that brings Link on and that he can get to with what he has now, and exactly
// where it lies. Not in race mode, so not with a daily seed either. rando_next_hint: the place, -1 when there is none.
enum { HINT_PRICE = 50 };
bool rando_sells_hints(void);
int rando_next_hint(void);
int rando_next_place(void);             // the same, for the owls: they speak in every run
void rando_buy_hint(int place);
bool rando_reach(int place);            // Link can get there with what he has now

// For tests, the menu and the spoiler file.
typedef struct {
  int world, sphere;
  const char *item, *item_de, *where;   // where: in English
  int to_world, group, room, treasure, dungeon, price;          // dungeon 0: outside; price 0: none
  bool mixed, repeats, key, market;     // market: in ore chunks
} RandoPlace;
int rando_places(void);
RandoPlace rando_place(int i);
// How many things somebody else has found for this player's worlds.
int rando_shared_finds(void);
// The seed's drawn number and the switch as numbers: how many essences open the finale, of both worlds together or of each.
int rando_goal(bool *together);
// How many of a world's essences this player has, and what the other world's save said last (rando_other_world).
int rando_essences(bool seasons);
// The finale may begin in the active world.
bool rando_goal_met(struct GB *gb);
// Seasons: which of her scenes the Maku Tree plays, instead of the one the game picked.
uint8_t rando_maku_stage(struct GB *gb, uint8_t stage);
// The things of the trading sequence Link has in a world, a bit for each.
int rando_trades(bool seasons);
extern const char *const rando_trade_names[2][12][2];           // by world and number: English, German
// The seed, the options and the mode in one short word, the same for all players: "7K4Q-2D9M".
const char *rando_hash(void);
int rando_count(uint32_t options);           // places mixed per pair of worlds
// Behind the entrance of dungeon d (1-8) of a world: that dungeon, as world * 16 + number.
int rando_behind(int world, int d);
// What the players know of that: what is behind an entrance as above, 0 while nobody has gone through it. Always known when nothing is mixed.
int rando_door(bool seasons, int d);
extern const char *const rando_dungeon_names[2][9][2], *const rando_door_names[2][9][2];                // by world and number: English, German; the region the entrance is in
// The room outside that a dungeon of the active player's world is entered from now. False when that is in the other world.
bool rando_entrance(bool seasons, int d, uint8_t *group, uint8_t *room);
const char *rando_boss(int world, int d);       // who waits at the end of it
// Writes the run down: settings, players by name, entrances, bosses, prices, places, and a way through.
bool rando_spoiler(const char *path);
int rando_small_keys(bool seasons, int dungeon);        // how many the game has for it, by the game's own number
// Of the mixed places in this player's Ages or Seasons, how many are found; all 0 without a run.
void rando_checks(bool seasons, int *found, int *all);
// How many of a thing (param -1: any) were found for that world, by anybody and whether Link has been there for them yet or not.
bool rando_bag(uint8_t id);              // this treasure is for both worlds in this run
int rando_got(bool seasons, uint8_t id, int param);
// The flutes Link has been given in this world: bit 0 Ricky's, 1 Dimitri's, 2 Moosh's.
int rando_flutes(struct GB *gb);
// The same count for the original games: rooms whose one-time thing was taken. flags: Progress.rooms.
void rando_rooms(bool seasons, const uint8_t *flags, int *found, int *all);
