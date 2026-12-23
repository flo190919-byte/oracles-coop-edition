#pragma once
// The way between Ages and Seasons inside the games: Nayru stands in Vasu's ring shop in Lynna City, Din in
// the one in Horon Village, and asks in the game's language whether Link wants to go to the other world. In the past Nayru also stands in
// Lynna Village; and the harp asks the same in Seasons, the rod in Ages (cross_items.h).
#include <stdbool.h>
#include <stdint.h>

struct GB;
// After each frame of the active game: puts her there when Link comes into the shop, and is
// true once when the answer was yes.
bool portal_frame(struct GB *gb);
// The number of the text box in which a thing in Link's hand asks that; portal_frame has the answer.
uint16_t portal_ask(struct GB *gb);
void portal_reset(void);
// Her picture (looks.h).
bool portal_looks(struct GB *gb, const uint8_t *o, uint8_t *id, uint8_t *subid);
// The start of the trip: its sound.
void portal_leave(struct GB *gb);
// Puts Link into this world's shop, in front of her. False when this file has not got through
// its opening scenes yet: he stays where he is. Call it when loadout_can_give(gb).
bool portal_arrive(struct GB *gb);
