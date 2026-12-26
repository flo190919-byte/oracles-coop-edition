#pragma once
// The true ending: Twinrova and Ganon come after the last boss of a game when the other one's was beaten before, whichever
// came first. The original asks for a password for that; here the two saves belong together and it happens by itself.
#include <stdbool.h>
#include <stdint.h>

struct GB;
// Which of the two were beaten, kept in this file beside the saves they are about.
void finale_load(const char *path);
bool finale_won(bool seasons);
void finale_won_now(bool seasons);      // the other players' news
// After each frame of the active game. Notes when Veran or Onox is beaten: true then, once. And makes this a linked
// game when the other's was, as Link comes to its last dungeon: before that the flag would change shops, chests and scenes
// all over the world, and what the randomizer put there.
bool finale_frame(struct GB *gb);
// A line for the player, or NULL.
const char *finale_message(bool german);
