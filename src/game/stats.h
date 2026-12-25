#pragma once
// What there is to tell of a run once it is over: how long it took, what went wrong, and what was switched on all the way. Kept in the run's folder
// (stats.txt), or beside the saves for the normal games.
#include <stdbool.h>
#include <stdint.h>

struct GB;
typedef struct {
  uint64_t ms;                  // played, with menus; not while the program is closed
  int chests, chaos, deaths, trips, shared;     // chests opened by us; chaos: events; trips: changes of worlds; shared: things that others found and we have (normal co-op)
  uint8_t rules, damage;        // the rules that were on from the beginning until now; the least damage a hit has counted for
  uint8_t players;              // the most that were here together
  uint8_t worlds, ended;        // worlds: bits for those whose own clock is counted; ended: bits, STATS_ ends that were seen
  bool begun;
} Stats;
enum { STATS_AGES = 1, STATS_SEASONS = 2, STATS_TRUE = 4 };     // the credits of a game on its own; Ganon

void stats_load(const char *dir);       // dir with a slash at the end, "" for none
void stats_store(void);
const Stats *stats(void);
void stats_tick(uint64_t now, bool playing);
void stats_pause(void);
int stats_chest(void);                  // counts one, and says how many since the last chaos
void stats_chaos(void);
void stats_trip(void);
void stats_shared(void);
void stats_players(int here);
// After each frame of the active game. An end that is reached now, once: one of STATS_, or 0.
int stats_frame(struct GB *gb);
// Ganon lies there, or the credits run.
bool stats_ganon_fell(struct GB *gb);
bool stats_credits(struct GB *gb);
