#include "game/texts.h"
#include "game/game.h"
#include <stdlib.h>
#include <string.h>

// The extra bank: 64 heads of 4 bytes (used, high, low, 0), then the texts, each with TEXT_CELL bytes.
enum { BANK = 0x4000, HEADS = 64, CELLS = 60, START = HEADS * 4 };

bool texts_extend(uint8_t **rom, size_t *size) {
  if (!*rom || *size != (size_t)TEXT_BANK * BANK) return false;
  uint8_t *more = realloc(*rom, *size + BANK);
  if (!more) return false;
  memset(more + *size, 0, BANK);
  *rom = more;
  *size += BANK;
  return true;
}

static uint8_t *bank_of(const GB *gb) {         // the image is the app's own copy
  return gb->rom_size >= (size_t)(TEXT_BANK + 1) * BANK ? (uint8_t *)gb->rom + (size_t)TEXT_BANK * BANK : NULL;
}

static int cell_of(const uint8_t *bank, uint8_t high, uint8_t low) {
  for (int i = 0; i < CELLS; i++) if (bank[i * 4] && bank[i * 4 + 1] == high && bank[i * 4 + 2] == low) return i;
  return -1;
}

// The European games write all five languages: the second byte of the letter in UTF-8, and theirs.
uint8_t texts_letter(const char **s) {
  static const uint8_t from[] = {0xa4, 0xb6, 0xbc, 0x84, 0x96, 0x9c, 0x9f, 0xa0, 0xa2, 0xa7, 0xa8, 0xa9, 0xaa, 0xae, 0xb1, 0xb9, 0xbb, 0xb4, 0xa1, 0xad, 0xb3, 0xba, 0xac, 0xb2, 0x82, 0x89},
                       to[] = {0xa2, 0xac, 0xb0, 0x82, 0x8c, 0x90, 0x91, 0xa0, 0xa1, 0xa4, 0xa5, 0xa6, 0xa7, 0xa9, 0xab, 0xae, 0xaf, 0xd0, 0xd2, 0xd3, 0xd4, 0xd5, 0xd6, 0xd7, 0x81, 0x86};
  uint8_t c = (uint8_t)*(*s)++;
  if ((c != 0xc2 && c != 0xc3) || !**s) return c;
  uint8_t d = (uint8_t)*(*s)++;
  if (c == 0xc2) return d == 0xbf ? 0x99 : d == 0xa1 ? 0x98 : '?';     // the marks a Spanish question and exclamation begin with
  for (size_t i = 0; i < sizeof from; i++) if (from[i] == d) return to[i];
  return '?';
}

static void letters(uint8_t *out, const char *s) {
  size_t n = 0;
  memset(out, 0, TEXT_CELL);
  while (*s && n + 3 < TEXT_CELL) {
    uint8_t c = (uint8_t)*s;
    if (c >= 0x80) c = texts_letter(&s);
    else {
      s++;
      if (c == '\n') c = 1;
      else if (c == 1 || c == 2) { out[n++] = 9; c = c == 1; }
      else if (c == 3) { out[n++] = 0x0c; c = 0x10; }
      else if (c == 4) { out[n++] = 0x0c; c = 0x18; }
      else if (c == 5) { out[n++] = 8; c = 0x0f; }
      else if (c == 6) { out[n++] = 8; c = 0x0e; }
    }
    out[n++] = c;
  }
}

void texts_put(GB *gb, uint16_t index, const char *s) {
  uint8_t *bank = bank_of(gb), high = (uint8_t)((index >> 8) + 4), low = (uint8_t)index;       // as showText keeps it
  if (!bank) return;
  int i = cell_of(bank, high, low);
  for (int k = 0; i < 0 && k < CELLS; k++) if (!bank[k * 4]) i = k;
  if (i < 0) return;
  letters(bank + START + i * TEXT_CELL, s);
  bank[i * 4] = 1;
  bank[i * 4 + 1] = high;
  bank[i * 4 + 2] = low;
}

void texts_drop(GB *gb, uint16_t index) {
  uint8_t *bank = bank_of(gb);
  int i = bank ? cell_of(bank, (uint8_t)((index >> 8) + 4), (uint8_t)index) : -1;
  if (i >= 0) bank[i * 4] = 0;          // its letters stay: a box may still be reading them
}

bool texts_own(GB *gb) {
  const uint8_t *bank = bank_of(gb);
  int i = bank ? cell_of(bank, W8(wTextIndexH), W8(wTextIndexL)) : -1;
  if (i < 0) return false;
  W8(w7ActiveBank) = TEXT_BANK;
  SET_HL(0x4000 + START + i * TEXT_CELL);
  ret_effect(gb);
  return true;
}

uint8_t *texts_spare(GB *gb) {
  uint8_t *bank = bank_of(gb);
  return bank ? bank + CELLS * 4 : NULL;
}
