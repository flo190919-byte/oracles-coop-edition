#pragma once
// With the Power Bracelet or the Power Glove a player lifts another one who stands in front of him, carries him over his head and throws him,
// as far as the game throws a bomb. Each game only moves its own Link: the owner of the bracelet asks, the other says whether it can be, and
// from then on follows the one who carries him. Where a throw ends he finds out in his own room, so he comes down only where he can stand.
#include "game/coop.h"

struct GB;
enum { E_CARRY = 0x1d };

void coop_carry_event(const uint8_t e[NET_EVENT_BYTES], int from);
// After each frame, with this frame's state. on: all play in the same worlds, and with each other. True while Link is being moved.
bool coop_carry_frame(struct GB *gb, const PlayerState *local, bool on, uint64_t now);
void coop_carry_stop(void);
// Nobody is there any more, or a save made while carrying was loaded: Link has his hands free again.
void coop_carry_let_be(struct GB *gb);
// What the game gets of the buttons: who is carried only jumps off, who carries walks and throws.
uint8_t coop_carry_joy(uint8_t joy);
// To be drawn over the head of the one who carries him, not where his own last message says. Changes y and x (1/256 pixels) then.
void coop_carry_place(const PlayerState *local, int player, uint64_t now, int *y, int *x);
