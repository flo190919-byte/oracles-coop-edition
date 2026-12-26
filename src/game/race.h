#pragma once
// A race: a clock that runs from Link's first step to the last blow of the true finale, who came in when, and what is closed for as
// long as it lasts. It belongs to a randomizer run with RANDO_RACE; the clock and the results lie in the run's folder.
#include "net/net.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

struct GB;
enum { E_RACE = 0x18 };
typedef enum { RACE_RUNS, RACE_DONE, RACE_GAVE_UP } RaceEnd;
typedef struct { int player, place; RaceEnd end; uint64_t ms; } RaceResult;            // place: 1 to 3; 0 for who still runs or gave up

// The run rando_start has begun; dir: its folder, with a slash at the end. Without RANDO_RACE nothing is on afterwards.
void race_load(const char *dir);
void race_stop(void);
bool race_on(void);
// Save states, cheats, fast-forward, the way home and the direct change of worlds are closed: until Link is through or gives up.
bool race_locked(void);
// Call it over and over, also while menus are open. now: milliseconds of a steady clock; playing: a file of the run is open. The clock begins
// with the first time it is, and stands still while the program is closed.
void race_tick(uint64_t now, bool playing);
void race_pause(void);                  // the game was left: the time until the next tick does not count
// After each frame of the active game. True once, when the last boss falls.
bool race_frame(struct GB *gb);
void race_give_up(void);
void race_lost(void);                   // of the boss rush: for all
uint64_t race_ms(void);
RaceEnd race_state(void);
void race_text(uint64_t ms, char out[16]);              // "01:23:45.6"
// Everybody who plays, the first at the top. Those whose worlds are shared come in together.
int race_results(RaceResult out[NET_PLAYERS]);
// The connection. with: as rando_net has it.
void race_net(uint32_t with);
void race_event(const uint8_t e[NET_EVENT_BYTES], int from);
// A line for the player, or NULL.
const char *race_message(bool german);
