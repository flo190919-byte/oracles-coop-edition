#pragma once
// log.txt in the data folder: all that goes to stderr, with the time, for whoever has to find out what went wrong. A
// terminal still gets it as well. Lobby codes, internet addresses and the player's folder are left out, so the file can be passed on.
#include <stdbool.h>
#include <stddef.h>

// folder: with a slash at its end. what: the first line of this start.
bool log_begin(const char *folder, const char *what);
void log_end(void);             // also at exit
const char *log_path(void);     // "" without a log

// A line as the file gets it, for tests.
void log_clean(const char *line, const char *folder, const char *home, char *out, size_t size);
