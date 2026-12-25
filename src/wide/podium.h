#pragma once
// The three podiums of the boss rush (game/rush.h) with what lies on them, in a finished picture of the game. Link stands before them, not behind.
#include "core/gb.h"
#include "game/rush.h"
#include "net/net.h"

void podium_draw(const GBSample *s, bool seasons, const uint8_t *rom, size_t rom_size, const PlayerState *local, const PodiumLook look[3], uint8_t *pic, int pic_w);
