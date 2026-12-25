#pragma once
// A whole setup as a short text to pass on: ORC12- and letters and digits in fives. It holds the seed, the mode, every switch, and a check
// against typing errors.
#include "game/rando.h"

enum { SETUP_CODE_MAX = 64 };
void setup_code_write(const RandoRun *run, char out[SETUP_CODE_MAX]);           // with damage, fast, the bosses and the rules; the player's number is not in it
// text: anything the code is in, also with other words around it. False: there is none, or it is not whole.
bool setup_code_read(const char *text, RandoRun *run);
// The run of a day for everybody: seed, options and rules come from the date alone.
void setup_daily(int year, int month, int day, RandoRun *run);
