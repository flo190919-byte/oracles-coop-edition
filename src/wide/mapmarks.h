#pragma once
// Shows on the game's own map screens where the other players are: a blinking ball with the player's number in the
// colour of his tunic, on the map of the land, on a dungeon's map and beside the list of its floors.
#include "core/gb.h"
#include "net/net.h"

typedef struct { const PlayerState *state; int player, palette, ping_ms; } MapMark;      // palette: coop_palette; ping_ms: not the player but a ping of his, this old

// pic: the RGB24 picture show_game built, pic_w wide with the game's 160 columns in the middle. rom: the active
// game's. ours: this player's state. Returns -1 while no map is
// open, and otherwise a bit (1 << player) for each who has a place on this one.
int map_marks_draw(const GBSample *s, bool seasons, const uint8_t *rom, size_t rom_size, const PlayerState *ours,
                    const MapMark *marks, int n, uint64_t ms, uint8_t *pic, int pic_w);
