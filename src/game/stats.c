#include "game/stats.h"
#include "game/difficulty.h"
#include "game/game.h"
#include "game/loadout.h"
#include "game/rules.h"
#include <stdio.h>
#include <string.h>

enum { STORE_EVERY = 5000 };
static Stats S;
static struct { char path[1300]; uint64_t last, stored; int since; bool dying; } keep;

const Stats *stats(void) { return &S; }

void stats_store(void) {
  FILE *f = keep.path[0] && S.begun ? fopen(keep.path, "w") : NULL;
  if (!f) return;
  fprintf(f, "ms %llu\nchests %d\nsince %d\nchaos %d\ndeaths %d\ntrips %d\nshared %d\nrules %d\ndamage %d\nplayers %d\nworlds %d\nended %d\n", (unsigned long long)S.ms, S.chests, keep.since, S.chaos, S.deaths, S.trips, S.shared, S.rules, S.damage,
          S.players, S.worlds, S.ended);
  fclose(f);
  keep.stored = S.ms;
}

void stats_load(const char *dir) {
  stats_store();
  memset(&S, 0, sizeof S);
  memset(&keep, 0, sizeof keep);
  S.rules = RULES_ALL;
  S.damage = 0xff;
  if (!dir[0]) return;
  snprintf(keep.path, sizeof keep.path, "%sstats.txt", dir);
  FILE *f = fopen(keep.path, "r");
  char what[12];
  unsigned long long v;
  if (!f) return;
  S.begun = true;
  while (fscanf(f, "%11s %llu", what, &v) == 2) {
    int n = v > 1000000 ? 1000000 : (int)v;
    if (!strcmp(what, "ms")) S.ms = keep.stored = v;
    else if (!strcmp(what, "chests")) S.chests = n;
    else if (!strcmp(what, "since")) keep.since = n;
    else if (!strcmp(what, "chaos")) S.chaos = n;
    else if (!strcmp(what, "deaths")) S.deaths = n;
    else if (!strcmp(what, "trips")) S.trips = n;
    else if (!strcmp(what, "shared")) S.shared = n;
    else if (!strcmp(what, "rules")) S.rules = (uint8_t)n;
    else if (!strcmp(what, "damage")) S.damage = (uint8_t)n;
    else if (!strcmp(what, "players")) S.players = (uint8_t)n;
    else if (!strcmp(what, "worlds")) S.worlds = (uint8_t)n;
    else if (!strcmp(what, "ended")) S.ended = (uint8_t)n;
  }
  fclose(f);
}

void stats_tick(uint64_t now, bool playing) {
  if (!S.begun && !playing) return;
  S.begun = true;
  if (keep.last && now > keep.last && now - keep.last < 10000) S.ms += now - keep.last;         // not what a sleeping computer adds
  keep.last = now ? now : 1;
  if (S.ms - keep.stored >= STORE_EVERY) stats_store();
}
void stats_pause(void) { keep.last = 0; stats_store(); }
int stats_chest(void) { S.chests++; return ++keep.since; }
void stats_chaos(void) { S.chaos++; keep.since = 0; }
void stats_trip(void) { S.trips++; }
void stats_shared(void) { S.shared++; }
void stats_players(int here) { if (here > S.players) S.players = (uint8_t)here; }

bool stats_ganon_fell(GB *gb) {
  enum { GANON = 0x04, FALLEN = 0x0e, ENEMY = 0x80 };
  for (int i = 0; i < 16; i++) {
    const uint8_t *o = &gb->wram[1][i << 8 | ENEMY];
    if (o[0] && o[1] == GANON && o[4] == FALLEN) return true;
  }
  return false;
}
bool stats_credits(GB *gb) {
  enum { CREDITS = 0x0a };
  return threads_parked(gb) && mem_rd(gb, wThreadStateBuffer + 14) == 2 && mem_rd(gb, wThreadStateBuffer + 15) == CREDITS;
}

int stats_frame(GB *gb) {
  if (!threads_parked(gb) || !loadout_file_running(gb)) return 0;
  int world = game_seasons ? STATS_SEASONS : STATS_AGES;
  if (!(S.worlds & world)) {            // what was played before this was kept
    uint32_t frames = 0;
    for (int i = 3; i >= 0; i--) frames = frames << 8 | mem_rd(gb, (uint16_t)(wPlaytimeCounter + i));
    if (frames < 60u * 3600 * 1000) S.ms += (uint64_t)frames * 1000 / 60;
    uint8_t lo = mem_rd(gb, wDeathCounter), hi = mem_rd(gb, (uint16_t)(wDeathCounter + 1));
    S.deaths += (lo & 15) + (lo >> 4) * 10 + (hi & 15) * 100;
    S.worlds |= (uint8_t)world;
    S.begun = true;
  }
  S.rules &= gDifficulty.rules;
  if (gDifficulty.damage < S.damage) S.damage = gDifficulty.damage;
  bool dying = W8(wLinkDeathTrigger) != 0;
  if (dying && !keep.dying) S.deaths++;
  keep.dying = dying;
  int end = stats_ganon_fell(gb) ? STATS_TRUE : stats_credits(gb) ? W8(wIsLinkedGame) ? STATS_TRUE : world : 0;
  if (!end || S.ended & end) return 0;
  S.ended |= (uint8_t)end;
  stats_store();
  return end;
}
