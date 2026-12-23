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

struct GB;
#define RANDO_SEED_MAX 16               // characters

// SOLO: one player; SHARED: several with the same two worlds, each find is everybody's; MULTI: two worlds each.
typedef enum { RANDO_OFF, RANDO_SOLO, RANDO_SHARED, RANDO_MULTI } RandoMode;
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
  RANDO_OPTIONS = 65535
};
typedef struct {
  RandoMode mode;
  int players, player;          // up to 3; player is this one
  uint16_t options;
  // not part of what is mixed, and free to change:
  uint8_t start;                // the world to begin in, 0 Ages, 1 Seasons
  uint8_t damage;               // difficulty.h
  bool fast;
  bool keep_intro;              // the opening scenes are played
  bool shared_bosses;           // coop_boss.h
  bool no_boss_bar;             // the bar is not to be shown
  char seed[RANDO_SEED_MAX + 1];
} RandoRun;

// Works out where everything is. dir: the folder for this run's files, with a slash at the end. False
// when no solvable table comes out (does not happen) or the run makes no sense.
bool rando_start(const RandoRun *run, const char *dir);
void rando_stop(void);
bool rando_on(void);
const RandoRun *rando_run(void);        // mode RANDO_OFF when off
bool rando_same(const RandoRun *a, const RandoRun *b);
// The same for all players of a run and different for every other; 0 when off.
uint32_t rando_id(void);
// These options as a new run has them: with what is no switch.
uint16_t rando_new_options(uint16_t options);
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
void rando_other_world(bool started, bool mermaid_suit);

// An owl statue speaks: in a run it tells where something lies. rando_owl: showText is about to show the text of the
// statue with this subid; true when a hint was put in its place. What was told, by anybody, is kept in the run's folder.
bool rando_owl(struct GB *gb, uint8_t subid);
typedef struct { char text[2][160]; int finder; bool done; } RandoHint;     // English, German; finder: who read it; done: the thing is found
int rando_hints(void);
RandoHint rando_hint(int i);            // the newest first

// For tests, the menu and the spoiler file.
typedef struct {
  int world, sphere;
  const char *item, *item_de, *where;   // where: in English
  int to_world, group, room, treasure, dungeon, price;          // dungeon 0: outside; price 0: none
  bool mixed, repeats, key, market;     // market: in ore chunks
} RandoPlace;
int rando_places(void);
RandoPlace rando_place(int i);
int rando_count(int options);           // places mixed per pair of worlds
// Behind the entrance of dungeon d (1-8) of a world: that dungeon, as world * 16 + number.
int rando_behind(int world, int d);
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
