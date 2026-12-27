#include "game/music.h"
#include "game/game.h"
#include "game/rules.h"
#include "game/texts.h"
#include <stdlib.h>
#include <string.h>

enum { BANK = 0x4000, BASE = 0x39, BANKS = 0x40 - BASE, FIRST = TEXT_BANK + 1, ROM_BANKS = 0x80 };

// Where the table of all sounds is: three bytes each, how many banks on, and the address of the list of channels.
static uint16_t pointers[2];            // of Ages and Seasons, 0: not known yet

// What plays on and on somewhere: not the short pieces, nor those a dance or a scene keeps time to,
// nor 0x2f of the caves seen from the side, which is silent for four seconds in every six.
static const uint8_t pieces[2][48] = {
  {0x03, 0x04, 0x05, 0x07, 0x08, 0x0a, 0x0b, 0x0c, 0x0d, 0x0e, 0x0f, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17, 0x18, 0x19, 0x1a, 0x1b, 0x1c, 0x1d, 0x1e, 0x22, 0x23, 0x24, 0x25, 0x26, 0x28, 0x2d, 0x2e, 0x30, 0x32, 0x33, 0x34},
  {0x03, 0x04, 0x05, 0x08, 0x0a, 0x0b, 0x0c, 0x0d, 0x0e, 0x0f, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17, 0x18, 0x19, 0x1a, 0x1b, 0x1c, 0x1d, 0x1e, 0x23, 0x26, 0x28, 0x2d, 0x2e, 0x32, 0x33, 0x34}};
static int count(int g) { int n = 0; while (pieces[g][n]) n++; return n; }

static bool is_game(const uint8_t *rom, int g) { return !memcmp(rom + 0x134, g ? "ZELDA DIN" : "ZELDA NAYRU", g ? 9 : 11); }

// The table is found by its form: 0xdf entries with a small number of banks and an address in the bank's half, and the first is silence.
static uint16_t find(const uint8_t *bank) {
  enum { SOUNDS = 0xc0 };
  for (int at = 0; at + SOUNDS * 3 < BANK; at++) {
    int i = 0;
    while (i < SOUNDS) {
      const uint8_t *p = bank + at + i * 3;
      int address = p[1] | p[2] << 8;
      if (p[0] >= BANKS || address < 0x4000 || address >= 0x8000) break;
      // each points to channels and an end
      const uint8_t *list = bank + (address & 0x3fff);
      int k = 0;
      while (k < 9 && (address & 0x3fff) + k * 3 < BANK && list[k * 3] != 0xff && (list[k * 3] & 0x0f) < 8) k++;
      if ((address & 0x3fff) + k * 3 >= BANK || list[k * 3] != 0xff) break;
      i++;
    }
    if (i == SOUNDS) return (uint16_t)(0x4000 + at);
  }
  return 0;
}

bool music_extend(uint8_t **rom, size_t *size, const uint8_t *other, size_t other_size) {
  if (!*rom || !other || *size != (size_t)FIRST * BANK || other_size != (size_t)ROM_BANKS * BANK) return false;
  int g = is_game(*rom, 1);
  if ((!g && !is_game(*rom, 0)) || !is_game(other, !g)) return false;
  // both engines are the same code; the notes' tables have to be, too
  uint16_t mine = find(*rom + (size_t)BASE * BANK), theirs = find(other + (size_t)BASE * BANK);
  if (!mine || !theirs) return false;
  uint8_t *more = realloc(*rom, *size + (size_t)BANKS * BANK);
  if (!more) return false;
  memcpy(more + *size, other + (size_t)BASE * BANK, (size_t)BANKS * BANK);
  *rom = more;
  *size += (size_t)BANKS * BANK;
  pointers[g] = mine;
  pointers[!g] = theirs;
  return true;
}

static uint32_t drawn_for;
static bool drawn;
static struct { uint8_t game, id; } instead[2][0x40];
static uint32_t next(uint32_t *s) { *s ^= *s << 13; *s ^= *s >> 17; *s ^= *s << 5; return *s; }

void music_seed(uint32_t seed) {
  if (drawn && seed == drawn_for) return;
  drawn = true;
  drawn_for = seed;
  memset(instead, 0, sizeof instead);
  uint32_t s = seed * 2654435761u ^ 0x6d757369;
  if (!s) s = 1;
  for (int g = 0; g < 2; g++) {
    struct { uint8_t game, id; } bag[96];
    int n = 0;
    for (int from = 0; from < 2; from++) for (int i = 0; i < count(from); i++) { bag[n].game = (uint8_t)from; bag[n++].id = pieces[from][i]; }
    for (int i = n - 1; i > 0; i--) { int k = (int)(next(&s) % (uint32_t)(i + 1)); uint8_t a = bag[i].game, b = bag[i].id; bag[i] = bag[k]; bag[k].game = a; bag[k].id = b; }
    for (int i = 0; i < count(g); i++) { instead[g][pieces[g][i]].game = bag[i].game; instead[g][pieces[g][i]].id = bag[i].id; }
  }
}

bool music_instead(GB *gb, uint8_t id, uint8_t *list_bank, uint16_t *list, uint8_t *bank) {
  int g = game_seasons ? 1 : 0;
  if (!rule_on(RULE_MUSIC) || !drawn || id >= 0x40 || !instead[g][id].id || gb->rom_size != (size_t)(FIRST + BANKS) * BANK || !pointers[0] || !pointers[1]) return false;
  bool foreign = instead[g][id].game != g;
  int first = foreign ? FIRST : BASE;
  const uint8_t *p = gb->rom + (size_t)first * BANK + (pointers[instead[g][id].game] & 0x3fff) + instead[g][id].id * 3;
  *list_bank = (uint8_t)first;
  *list = (uint16_t)(p[1] | p[2] << 8);
  *bank = (uint8_t)(first + p[0]);
  return true;
}
