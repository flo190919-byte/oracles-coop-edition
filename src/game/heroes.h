#pragma once
// Who the player goes about as. For the game he stays Link: his place, his size and what he can do never change, only the
// picture is another's, drawn from the ROMs in the place of Link's (wide/partner.c). The others see it, too (PlayerState.hero).
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

struct GB;
typedef enum { HERO_LINK, HERO_NAYRU, HERO_DIN, HERO_FARORE, HERO_ZELDA, HERO_IMPA, HERO_SHADOW, HERO_VERAN, HERO_ONOX, HERO_TWINROVA,
               HERO_GOLD, HERO_BLACK, HERO_VIOLET, HERO_WHITE, HERO_PINK, HERO_TEAL, HEROES } Hero;             // the last six: Link in another tunic, opened by feats (feats.h)
enum { HERO_BOX = 48, HERO_ROOM = 96, HERO_COLOURS = 8, HERO_STEEL = HERO_COLOURS + 3, HERO_WOOD, HERO_BOMB, HERO_TUNICS };       // HERO_ROOM: what the biggest needs around Link's place; from HERO_COLOURS on: palettes of our own (hero_colour), the games' before

// Reads those of this game's ROM. From a ROM alone, while no game runs: heroes_from_rom.
void heroes_read(struct GB *gb);
bool heroes_from_rom(const uint8_t *rom, size_t size);
bool hero_there(int hero);              // his pictures are here

// His picture standing (step 0) or on the way (1), looking up, right, down or left: palette << 2 | colour, 0 is clear, his place at 24, 24.
const uint8_t (*hero_frame(int hero, int direction, int step))[HERO_BOX];
// The same as RGBA, or only its shape. tunic: the palette of Link's own.
void hero_image(int hero, int direction, int step, bool shape, int tunic, uint8_t rgba[HERO_BOX * HERO_BOX * 4]);
int hero_colour(int palette, int colour);                       // 15 bits, as the games have theirs

// px: his place is in the middle; the picture of Link's that the game shows now (special object id, frame), which becomes the hero's: with his feet where Link's
// are, only the upper part when he swims or stands in something, and smaller when he falls into a hole.
void hero_wear(int hero, uint8_t id, uint8_t frame, int direction, bool flashes, uint8_t px[HERO_ROOM][HERO_ROOM]);

// The choice, and which are open, kept in this file for all games on this computer.
void heroes_load(const char *path);
int hero_chosen(void);                  // one that is open and there, else Link
void hero_choose(int hero);
bool hero_open(int hero);
static inline bool hero_is_tunic(int hero) { return hero >= HERO_GOLD && hero < HEROES; }
void hero_unlock(int hero);             // without a word
// After each frame of the active game: who was beaten just now. It is kept at once; hero_news then names whom that opened, one after the other.
void heroes_watch(struct GB *gb);
int hero_news(void);                    // -1: none
void heroes_won(bool seasons);          // Veran or Onox was beaten, by us or by who plays with us
// After each frame, for the renderer: the active game's Link is drawn by us and not by it. False: it draws him.
void heroes_frame(struct GB *gb);
bool hero_is_drawn(void);
