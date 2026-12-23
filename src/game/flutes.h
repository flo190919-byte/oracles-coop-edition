#pragma once
// With RANDO_FLUTES the flutes of Ricky, Dimitri and Moosh are three finds. Link calls the animal whose flute is the chosen one; in the item
// menu Select goes on to the next of those he has. The games know one animal for a file (wAnimalCompanion), and the ground of
// Nuun and Natzu is made for it, so it is changed only where that can't close a way behind Link.
#include <stdbool.h>
#include <stdint.h>
#include "game/pictures.h"

struct GB;
enum { FLUTE_RICKY = 1, FLUTE_DIMITRI = 2, FLUTE_MOOSH = 4 };
// After each frame, between the game's updates. owned: what he was given in this world. Keeps the file so that no other flute is had, and
// the games' own ways to one are closed.
void flutes_frame(struct GB *gb, int owned);
// animal: its number in the game, $0b-$0d. NULL without a ROM to take it from.
const Picture *flutes_picture(int animal);
void flutes_stop(void);

// For the engine: the item menu's first page is up and its keys are about to be looked at. True when it has to be drawn anew.
bool flutes_menu(struct GB *gb);
const char *flutes_message(void);       // a line for the player, or NULL
