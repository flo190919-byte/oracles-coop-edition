#pragma once
// The title screen's picture out of a player's own ROM, for the hub's background: the game runs, unseen, up to its title screen.
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { TITLE_W = 160, TITLE_H = 144, TITLE_BYTES = TITLE_W * TITLE_H * 3 };
// rom, cycles: the cache's rom.bin and cyctab.bin. No other game may be running.
bool title_picture(const uint8_t *rom, const uint8_t *cycles, size_t size, uint8_t rgb[TITLE_BYTES]);
