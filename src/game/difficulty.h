#pragma once
// How hard the game is, chosen on the setup page and the same for everybody who plays along. Not part of a
// randomizer run: it can change in the middle of one.
#include <stdbool.h>
#include <stdint.h>

struct GB;
enum { DAMAGE_MAX = 4 };
typedef struct { uint8_t damage; bool fast, shared_bosses, boss_bar; uint8_t rules; } Difficulty;       // what hits Link counts 1 to 4 times; enemies move and act faster; the last ones: coop_boss.h, rules.h
extern Difficulty gDifficulty;
void difficulty_set(int damage, bool fast, bool shared_bosses, bool boss_bar, int rules);

// linkApplyDamage: what is added to his health (negative).
uint8_t difficulty_damage(uint8_t add);
// updateEnemies, after its round: true four times in nine while Link plays, so enemies are 44 % faster. Never while a
// scene runs, a text is up or the screen moves.
bool difficulty_extra_frame(struct GB *gb);
// Whether the enemy object `o` (from its first byte) takes part in the extra round.
bool difficulty_hurries(const uint8_t *o);
