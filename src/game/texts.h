#pragma once
// Text boxes of our own. The app's copy of the ROM is one bank longer than the cartridge (texts_extend);
// what is put there is shown instead of the game's text of the same number, or under a number no text has.
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

struct GB;
enum { TEXT_CELL = 240, TEXT_BANK = 0x80 };
// Makes the ROM image (malloc'ed) one empty bank longer. False, and nothing changed, without the memory.
bool texts_extend(uint8_t **rom, size_t *size);
// index: TX_xxyy as the disassembly has it. s: UTF-8 in the game's letters, \n for a new line, TEXT_*
// codes. Nothing happens when the image has no extra bank, or it is full.
void texts_put(struct GB *gb, uint16_t index, const char *s);
// The next letter of a UTF-8 string by the game's code for it; moves on past it.
uint8_t texts_letter(const char **s);
void texts_drop(struct GB *gb, uint16_t index);
// getTextAddress asks this first. True when the text it looks for is one of these: it has returned then.
bool texts_own(struct GB *gb);

// 16 bytes of the extra bank for whoever changes the ROM image, zero in a fresh one; NULL without the bank.
uint8_t *texts_spare(struct GB *gb);

#define TEXT_RED "\1"           // colour 1 on
#define TEXT_PLAIN "\2"         // and off
#define TEXT_CHOICE "\3"        // before each answer
#define TEXT_WAIT "\4"          // for a button
#define TEXT_SHOP_ANSWER "\5"   // the shopkeeper's, after the choice
#define TEXT_SYRUP_ANSWER "\6"  // and Syrup's
