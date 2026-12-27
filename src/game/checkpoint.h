#pragma once
// Where Link gets up after "Continue". The game itself only notes it at a dungeon's way in, on the way out of a house or a cave, and
// at the Maku Tree, but not at the stairs down into a cave nor after a trip through time, so of two who walk side by side each had his
// own, and one of them often a very old one. With others connected those stairs count, too, and all who are together have the newest one.
#include "net/net.h"
#include <stdbool.h>
#include <stdint.h>

struct GB;
enum { E_CHECKPOINT = 0x1b };

void checkpoint_clear(void);            // a game begins
void checkpoint_warp(struct GB *gb);    // the engine is about to put Link into another room (applyWarpDest)
void checkpoint_event(const uint8_t e[NET_EVENT_BYTES], int from);
// After each frame of the active game. shared: all play in the same worlds.
void checkpoint_frame(struct GB *gb, const PlayerState *local, bool shared, uint64_t now);
