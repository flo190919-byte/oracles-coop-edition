#pragma once
// How far one world is, read from its 0x550 bytes of save data: a file in the SRAM image, or what a
// running game works with (wram bank 0 from $c5b0). Works for the world that is not active, too.
#include <stdbool.h>
#include <stdint.h>

enum { PROGRESS_FILE = 0x5b0, PROGRESS_NAME = 0x602 };          // in wram bank 0
typedef struct {
  char name[12];                // Link's, UTF-8; "" when there is none
  bool started;                 // through its opening scenes: Link can come here from the other world
  bool mermaid_suit;
  uint8_t essences;             // bit per dungeon, D1 first
  uint8_t keys[16];             // small keys in hand, by the game's number of the dungeon
  uint16_t boss_keys, maps, compasses;                          // bits by that number
  uint8_t treasures[16];        // a bit for each treasure Link has or had
  uint8_t shield, sword, bracelet, feather, hook, slingshot, boomerang, seasons;       // levels, 0 where the game has none; a bit for each season
  uint8_t rooms[0x400];         // the room flags
} Progress;
static inline bool progress_has(const Progress *p, uint8_t treasure) { return p->treasures[treasure >> 3 & 15] >> (treasure & 7) & 1; }
Progress progress_read(bool seasons, const uint8_t *file);
// The game's letters to UTF-8, up to n of them or a 0.
void progress_name(const uint8_t *letters, int n, char *out, int size);
// And back, padded with 0. What the games can't write is left out.
void progress_letters(const char *name, uint8_t *letters, int n);
