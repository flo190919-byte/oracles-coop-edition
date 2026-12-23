#pragma once
// The other world's things on the first page of the game's own item menu: they are painted into its picture, in the places of the bag's
// slots, as the game would show them. The game does not know them (game/cross_items.h).
#include "game/pictures.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { WORLD_ITEMS = 9 };
typedef struct { const char *name, *about; const Picture *picture; uint8_t item, level; bool levels, in_b, in_a; } WorldItem;        // levels: there is a better one
typedef struct { int sel, n; WorldItem item[WORLD_ITEMS]; } WorldPage;          // only what was found
enum { WORLD_COLUMNS = 4 };

// The colours of the game's sprites, by palette: 1, 2 and 3.
extern const uint8_t sprite_colours[8][3][3];
// rgb: the menu's picture, 160 by 144, in rows of `wide` pixels. tick: counts up, for the line of text that runs along. none: what to say when there is nothing.
void world_page_paint(uint8_t *rgb, int wide, const WorldPage *w, const char *none, const uint8_t *rom, size_t rom_size, const uint8_t *palettes, int tick);
// In widescreen instead: the menu goes on beside the picture, with all of them in sight. inside: the cursor is there.
void world_panel_paint(uint8_t *rgb, int wide, const WorldPage *w, bool inside, const uint8_t *rom, size_t rom_size, const uint8_t *palettes, int tick);
