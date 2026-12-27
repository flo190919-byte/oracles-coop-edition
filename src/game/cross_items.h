#pragma once
// The things of one world in the hands of the Link of the other. The game itself never learns of them: its own hand is
// empty, and what is in it instead is kept here, so no save file ever holds a thing its game does not know. When the button
// is pressed the engine's item objects are used as always; what the other game's code would do with them is done here.
#include <stdbool.h>
#include <stdint.h>

struct GB;
enum { HAND_B, HAND_A, HANDS };
enum { X_CANE = 0x04, X_BOOMERANG = 0x06, X_ROD = 0x07, X_MAGNET = 0x08, X_HOOK = 0x0a, X_SHOOTER = 0x0f, X_HARP = 0x11, X_SLINGSHOT = 0x13, X_SHOVEL = 0x15, X_BRACELET = 0x16, X_FEATHER = 0x17 };
typedef struct { uint8_t item, level; } CrossHand;              // item 0: the game's own is in it
extern CrossHand gCross[2][HANDS];      // by the world Link is in

extern bool gCrossPanel;                // the cursor is among the other world's things beside the item menu, and the game's own is not drawn
void cross_clear(void);                 // a new game is loaded, or it is switched off
// Puts a thing into a hand; what the game has there goes back into its bag. item 0: takes ours out. False when that can't be done now.
bool cross_equip(struct GB *gb, int hand, uint8_t item, uint8_t level);
// What the slingshot and the seed shooter shoot, 0-4, -1: no seeds. The second takes the next kind he has some of; false when it
// has begun again with the first.
// The magnet gloves in Labrynna: 0 not in use, 1 they pull, 2 they push.
int cross_magnet(struct GB *gb);
int cross_seeds(struct GB *gb);
bool cross_next_seeds(struct GB *gb);
// After each frame of the active game, with whether it is allowed at all: the picture in the status bar, and what goes on by itself.
void cross_frame(struct GB *gb, bool on);
// The same picture for the six boxes beside the room: 64 bytes of tiles, the palettes of its halves, how many seeds (-1: nothing is
// counted). False when there is nothing of ours in that hand.
bool cross_picture(struct GB *gb, int hand, uint8_t tiles[64], uint8_t palette[2], int *count);
// Link has come to this world: the bar's pictures, colours and numbers are all loaded anew, ours and the game's own.
void cross_bar_anew(struct GB *gb);
// The pictures of the things in use, from the ROM of the active game, for the other one.
void cross_pictures(struct GB *gb);

// For the engine. checkItemUsed, of the button whose inventory byte has this low address: what is in that hand of ours, 0: nothing.
uint8_t cross_used(struct GB *gb, uint8_t address);
uint8_t cross_hook_level(void);         // of the Switch Hook in Link's hands in Holodrum
bool cross_usage(uint8_t item, uint8_t *how);           // how such a thing takes its place among those in use (itemUsageParameterTable)
bool cross_menu(struct GB *gb);         // the item menu's first page is up: true once when cross_equip has changed what it shows
bool cross_parent(struct GB *gb);       // parentItemUpdate, updateItem and updateItemPost, with the object in D: true when it was one of ours
bool cross_item(struct GB *gb);
bool cross_item_post(struct GB *gb);
