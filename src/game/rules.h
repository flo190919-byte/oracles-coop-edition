#pragma once
// Switches of the setup page that change how the game plays, but not where anything lies: they are no part of the seed, the host sets them
// for everybody, and they count in the normal games, too (gDifficulty.rules).
//   HERO    no loose hearts, and none from rings or shops: only fairies and potions heal. All damage counts twice.
//   HEARTS  one bar of life for all who are connected.
//   CHAOS   every tenth to fifteenth chest one opens does something else on top.
//   MUSIC   the music of both games, shuffled (music.h).
#include "game/coop.h"

struct GB;
enum { RULE_HERO = 1, RULE_HEARTS = 2, RULE_CHAOS = 4, RULE_MUSIC = 8, RULES_ALL = 15, E_HEARTS = 0x19 };
bool rule_on(int rule);

// For the engine: a chest was opened by Link; a treasure is about to be given. The latter may change it.
void rules_chest(struct GB *gb);
void rules_treasure(struct GB *gb, uint8_t *id, uint8_t *param);
// What the player presses, as the game is to see it.
uint8_t rules_joy(uint8_t joy);

// Another run or state: what is under way is forgotten, and Link's health is taken as it is.
void rules_reset(void);
void rules_health_set(struct GB *gb);     // Link's health was set by the run, and is no change to be told
void rules_hearts_event(const uint8_t e[NET_EVENT_BYTES], int from);
// After each frame of the active game. together: a bit for each player whose bar is ours, too; can_travel: the other world is there to go to.
void rules_frame(struct GB *gb, uint32_t together, bool can_travel);
bool rules_wants_trip(void);            // true once: chaos sends Link to the other world
const char *rules_message(bool german); // a line for the player, or NULL

typedef enum { CHAOS_RAIN, CHAOS_FAIRY, CHAOS_SPEED, CHAOS_MIRROR, CHAOS_ENEMY, CHAOS_TRIP, CHAOS_EVENTS } ChaosEvent;
void rules_chaos(ChaosEvent what);      // makes it happen next; for tests
