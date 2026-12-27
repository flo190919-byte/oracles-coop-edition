#pragma once
// Friendly fire, which only the host switches, at any time. While it is on, what a player uses reaches the other players in his room: sword, bombs, ember
// seeds and the Cane of Somaria hurt, boomerang, scent and mystery seeds stun, gale seeds blow away. Who strikes sees whether he hits and tells it; the one
// who is hit takes it in his own game, with its own damage, rings and moments of safety. A hard blow, and much more a defeat, makes him lose rupees of his own,
// which lie on the ground for everybody. Never in a boss rush, nor between rivals.
#include "game/coop.h"

struct GB;
enum { E_PVP = 0x1e };

void coop_pvp_set(bool on);             // what the host has chosen; for a guest what he was told
bool coop_pvp_chosen(void);
bool coop_pvp_on(void);                 // and it counts here
// Every tick. host: ours is the game that decides; came: someone new is here. True once when a guest hears that it has changed.
bool coop_pvp_net(bool host, bool guest, bool came);
void coop_pvp_event(const uint8_t e[NET_EVENT_BYTES], int from);
// After each frame, with this frame's state. play: these players can hit each other at all.
void coop_pvp_frame(struct GB *gb, const PlayerState *local, bool play, uint64_t now);
void coop_pvp_stop(void);
uint8_t coop_pvp_joy(uint8_t joy);      // who is stunned presses nothing
const char *coop_pvp_message(bool german);      // a line for the player, or NULL
