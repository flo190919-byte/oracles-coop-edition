#pragma once
// The Switch Hook on another player, in Holodrum as an item from the other world, too. The first one changes places with him; the longer
// one pulls him to in front of
// its owner. Each game only moves its own Link: the owner asks, the one who was hit moves if the place is good in his own room,
// and says where he stood. Only then the owner moves too, so nobody is ever put where he can't stand.
#include "game/coop.h"

struct GB;
enum { E_HOOK = 0x12 };
void coop_hook_event(const uint8_t e[NET_EVENT_BYTES], int from);
// After each frame, with this frame's state. True while Link is being moved.
bool coop_hook_frame(struct GB *gb, const PlayerState *local, uint64_t now);
void coop_hook_stop(void);
