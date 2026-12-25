#pragma once
// The music of both games, shuffled. Each game's ROM image gets the other one's sound banks at its end (music_extend), so a piece of the other game is
// played by the same sound engine as one of its own. Which piece stands for which is drawn from the run, and stays the same for all of it.
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

struct GB;
// rom: malloc'ed, with the bank for our texts already. other: the other game's ROM. Nothing changes when they do not fit together.
bool music_extend(uint8_t **rom, size_t *size, const uint8_t *other, size_t other_size);
void music_seed(uint32_t seed);         // 0: also a seed
// playSound is about to begin sound `id`. False: as ever. Else the bank its list of channels is in, that list's address, and the bank of its notes.
bool music_instead(struct GB *gb, uint8_t id, uint8_t *list_bank, uint16_t *list, uint8_t *bank);
