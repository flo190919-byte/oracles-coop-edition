#pragma once
// The pictures of the things in Ages and Seasons (their treasure objects, and what the shops sell),
// each read once from its own game's ROM, so
// one game can show a thing that only the other one has.
#include <stdbool.h>
#include <stdint.h>

struct GB;
enum { SHOP_PICTURES = 0x70, TRADE_PICTURES = SHOP_PICTURES + 0x16, PICTURES = TRADE_PICTURES + 12, PICTURE_BYTES = 64 };      // from SHOP_PICTURES on by the subid of a shop's object, from TRADE_PICTURES on the things of the trading sequence
typedef struct { bool there, paper; uint8_t palette, tiles[PICTURE_BYTES]; } Picture;  // two sprites of 8 by 16 beside each other; paper: its colour 3 is the ground it is drawn on
// One sheet of an object's tiles as objectGfxHeaderTable lists them, unpacked.
enum { PICTURE_SHEET = 0x200 };
void picture_sheet(const struct GB *gb, int sheet, uint8_t out[PICTURE_SHEET]);
// Reads those of the active game.
void pictures_read(struct GB *gb);
// By game and the subid of the treasure object; NULL when that game's ROM was not read or has none there.
const Picture *picture_of(bool seasons, int subid);
// What a thing for Link's hand (its treasure number) looks like in the item menu and the status bar of its own game, colours
// included: the palettes 0 to 5 are the same in both. NULL when it has none there. The seeds beside a slingshot are left out.
const Picture *picture_in_hand(bool seasons, int item, int level);
// The same with the seeds he shoots beside it, for the status bar: only the shooter and the slingshot have them. palette: one for each half.
bool picture_with_seeds(bool seasons, int item, int level, int kind, uint8_t tiles[PICTURE_BYTES], uint8_t palette[2]);
// Standard colours of the sprites, by palette and colour from 1 on; the same in both games.
extern const uint8_t sprite_colours[8][3][3];
// Sixteen by sixteen with those colours, as red, green, blue and whether there is anything.
enum { PICTURE_RGBA = 16 * 16 * 4 };
bool picture_paint(const Picture *p, uint8_t rgba[PICTURE_RGBA]);
const uint8_t *picture_ring(int ring);          // each ring as the ring menu shows it; NULL before pictures_read
