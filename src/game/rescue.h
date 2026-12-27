#pragma once
// The way out when Link is shut in: to the start town of the world he is in, in front of Vasu's shop (Lynna City in the present, Horon Village).
#include <stdbool.h>
struct GB;

// False before the opening scenes are over: the story has him go on from where he is.
bool rescue_allowed(struct GB *gb);
// Between two frames: takes whatever holds Link off him and sends him there. False while a text, a menu or a scene is going on.
void rescue_point(struct GB *gb);       // after a death the game goes on in front of Vasu's shop
bool rescue_now(struct GB *gb);
// When that does not end: writes the game into its save file (gb->eram) with the town as the place to go on. The caller starts the
// game anew with that file, whose number this returns; -1 when no file is being played.
int rescue_by_file(struct GB *gb);
