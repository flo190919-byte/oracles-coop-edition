#pragma once
// The randomizer runs that were begun: each has a folder of its own in the cache's randomizer/, and stays there until the
// player deletes it. The folder's name holds what decides where everything lies; run.txt in it the rest of its settings.
#include "game/rando.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { RUNS_MAX = 60, RUN_NAME = 80 };
typedef struct {
  char folder[RUN_NAME];        // below the cache: randomizer/.../
  RandoRun run;
  int found, all;               // places, over all the players' worlds; a rush: fights won, and how many there are
  int essences, goal;           // of both worlds; goal: how many the finale takes, 0: a secret of the seed
  uint64_t ms;                  // played
  int64_t when;                 // played last, in seconds since 1970; 0: unknown
  bool finished, lost, daily;   // lost: a rush that is over
} RunEntry;

// A run's folder below the cache, with the slash at the end; and back. False when a folder is none of ours.
void run_folder(const RandoRun *q, char *run, size_t size);
bool run_from_folder(const char *name, RandoRun *q);
// A run's settings in a file: run.txt, and the cache's randomizer.txt for the one that was played last (active: it still is).
bool run_file_read(const char *path, RandoRun *run, bool *active);
bool run_file_write(const char *path, const RandoRun *run, bool active);

// All of them, the one played last first; how many. ids: the folders of the two games' ROMs (Ages, Seasons).
int runs_list(const char *cache, const char *const ids[2], RunEntry *out, int max);
// Deletes a run with its saves for good. False when it is none, or something of it could not be deleted.
bool run_delete(const char *cache, const char *folder);
