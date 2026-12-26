#include "game/race.h"
#include "game/coop.h"
#include "game/finale.h"
#include "game/game.h"
#include "game/loadout.h"
#include "game/rando.h"
#include <stdio.h>
#include <string.h>

enum { STORE_EVERY = 5000 };
static struct {
  bool on, begun;
  char path[1300];
  uint64_t ms, last, stored;            // last: when it was ticked, 0: not since the game was entered
  struct { RaceEnd end; uint64_t ms; } by[NET_PLAYERS + 1];             // our own too, once it is over
  uint32_t with;
  bool told;
  int news;                             // the player whose end nobody was told of yet
} race;

static int me(void) { return rando_run()->player; }

static void store(void) {
  FILE *f = race.path[0] ? fopen(race.path, "w") : NULL;
  if (!f) { if (race.path[0]) fprintf(stderr, "could not write %s\n", race.path); return; }
  fprintf(f, "%d %llu\n", race.begun, (unsigned long long)race.ms);
  for (int p = 1; p <= NET_PLAYERS; p++) if (race.by[p].end != RACE_RUNS) fprintf(f, "%d %d %llu\n", p, (int)race.by[p].end, (unsigned long long)race.by[p].ms);
  fclose(f);
  race.stored = race.ms;
}

void race_stop(void) {
  if (race.on && race.ms != race.stored) store();
  memset(&race, 0, sizeof race);
}

void race_load(const char *dir) {
  race_stop();
  if (!rando_on() || !(rando_run()->options & RANDO_RACE)) return;
  race.on = true;
  snprintf(race.path, sizeof race.path, "%srace.txt", dir);
  FILE *f = fopen(race.path, "r");
  int begun = 0, p, end;
  unsigned long long ms = 0;
  if (!f) return;
  if (fscanf(f, "%d %llu", &begun, &ms) == 2) { race.begun = begun != 0; race.ms = race.stored = ms; }
  while (fscanf(f, "%d %d %llu", &p, &end, &ms) == 3) if (p >= 1 && p <= NET_PLAYERS && (end == RACE_DONE || end == RACE_GAVE_UP)) { race.by[p].end = (RaceEnd)end; race.by[p].ms = ms; }
  fclose(f);
}

bool race_on(void) { return race.on && rando_on(); }
RaceEnd race_state(void) { return race_on() ? race.by[me()].end : RACE_RUNS; }
bool race_locked(void) { return race_on() && race_state() == RACE_RUNS; }
uint64_t race_ms(void) { return !race_on() ? 0 : race_state() != RACE_RUNS ? race.by[me()].ms : race.ms; }

void race_tick(uint64_t now, bool playing) {
  if (!race_locked()) return;
  if (!race.begun && !playing) return;
  if (!race.begun) fprintf(stderr, "race: the clock runs\n");
  race.begun = true;
  if (race.last && now > race.last) race.ms += now - race.last;
  race.last = now ? now : 1;
  if (race.ms - race.stored >= STORE_EVERY) store();
}
void race_pause(void) { race.last = 0; if (race_on()) store(); }

static void over(int player, RaceEnd end, uint64_t ms) {
  if (player < 1 || player > NET_PLAYERS || race.by[player].end != RACE_RUNS) return;
  race.by[player].end = end;
  race.by[player].ms = ms;
  race.news |= 1 << player;
  char t[16];
  race_text(ms, t);
  fprintf(stderr, "race: player %d %s at %s\n", player, end == RACE_DONE ? "is through" : "gave up", t);
  store();
}
// With the worlds shared the last blow is everybody's.
static void through(int by, uint64_t ms) {
  if (rando_run()->mode != RANDO_SHARED && rando_run()->mode != RANDO_RUSH) { over(by, RACE_DONE, ms); return; }
  for (int p = 1; p <= rando_run()->players; p++) over(p, RACE_DONE, ms);
}

void race_give_up(void) {
  if (!race_locked()) return;
  over(me(), RACE_GAVE_UP, race.ms);
  race.told = false;
}

// A boss rush is over: nobody who plays it comes through.
void race_lost(void) {
  if (!race_locked()) return;
  for (int p = 1; p <= rando_run()->players; p++) over(p, RACE_GAVE_UP, race.ms);
  race.news = 0;
  race.told = false;
}

// Ganon lies there: his health is gone and the last state of his begins. The credits, should that have been missed.
bool race_frame(GB *gb) {
  enum { GANON = 0x04, FALLEN = 0x0e, CREDITS = 0x0a, ENEMY = 0x80 };
  if (!race_locked() || !loadout_file_running(gb) || !finale_won(false) || !finale_won(true)) return false;
  bool won = threads_parked(gb) && mem_rd(gb, wThreadStateBuffer + 14) == 2 && mem_rd(gb, wThreadStateBuffer + 15) == CREDITS && W8(wIsLinkedGame);
  for (int i = 0; i < 16 && !won; i++) {
    const uint8_t *o = &gb->wram[1][i << 8 | ENEMY];
    won = o[0] && o[1] == GANON && o[4] == FALLEN;
  }
  if (!won) return false;
  through(me(), race.ms);
  race.told = false;
  return true;
}

void race_text(uint64_t ms, char out[16]) {
  unsigned s = (unsigned)(ms / 1000), h = s / 3600;
  snprintf(out, 16, "%02u:%02u:%02u.%u", h > 999 ? 999 : h, s / 60 % 60, s % 60, (unsigned)(ms / 100 % 10));
}

int race_results(RaceResult out[NET_PLAYERS]) {
  int n = race_on() ? rando_run()->players : 0;
  for (int i = 0; i < n; i++) out[i] = (RaceResult){.player = i + 1, .end = race.by[i + 1].end, .ms = race.by[i + 1].ms};
  // through before running before given up; and the faster first
  static const int rank[] = {1, 0, 2};
  for (int i = 1; i < n; i++) for (int k = i; k; k--) {
    RaceResult *a = &out[k - 1], *b = &out[k];
    if (rank[a->end] < rank[b->end] || (a->end == b->end && (a->end != RACE_DONE || a->ms <= b->ms))) break;
    RaceResult t = *a; *a = *b; *b = t;
  }
  for (int i = 0; i < n; i++) if (out[i].end == RACE_DONE) out[i].place = i && out[i].ms == out[i - 1].ms ? out[i - 1].place : i + 1;
  return n;
}

// E_RACE: the run's id (4 bytes), whose end it is, which, and the time (5 bytes). Everybody passes on all he knows when someone comes.
void race_net(uint32_t with) {
  static int next;
  if (!race_on()) return;
  if (with & ~race.with) { race.told = false; next = 0; }
  race.with = with;
  if (!with || race.told) return;
  for (int p = next + 1; p <= NET_PLAYERS; p++) {
    if (race.by[p].end != RACE_RUNS) {
      uint8_t e[NET_EVENT_BYTES] = {E_RACE};
      for (int i = 0; i < 4; i++) e[1 + i] = (uint8_t)(rando_id() >> i * 8);
      e[5] = (uint8_t)p;
      e[6] = (uint8_t)race.by[p].end;
      for (int i = 0; i < 5; i++) e[7 + i] = (uint8_t)(race.by[p].ms >> i * 8);
      if (!net_send_event(e)) return;
    }
    next = p;
  }
  next = 0;
  race.told = true;
}
void race_event(const uint8_t e[NET_EVENT_BYTES], int from) {
  uint32_t id = e[1] | (uint32_t)e[2] << 8 | (uint32_t)e[3] << 16 | (uint32_t)e[4] << 24;
  uint64_t ms = 0;
  if (!race_on() || id != rando_id() || (e[6] != RACE_DONE && e[6] != RACE_GAVE_UP) || e[5] < 1 || e[5] > rando_run()->players) return;
  for (int i = 0; i < 5; i++) ms |= (uint64_t)e[7 + i] << i * 8;
  if (e[6] == RACE_DONE) through(e[5], ms);
  // his own giving up is his own to tell, or passed on by who heard it; never about us
  else if (e[5] != me() || from == me()) over(e[5], RACE_GAVE_UP, ms);
}

const char *race_message(bool de) {
  static char line[120];
  if (!race.news) return NULL;
  int p = 1;
  while (!(race.news >> p & 1)) p++;
  race.news &= ~(1 << p);
  char t[16];
  race_text(race.by[p].ms, t);
  if (race.by[p].end == RACE_GAVE_UP && rando_run()->mode == RANDO_RUSH) return NULL;            // it has a page for that
  if (race.by[p].end == RACE_GAVE_UP) { snprintf(line, sizeof line, de ? "%s gibt das Rennen auf" : "%s gives up the race", coop_name(p, de)); return line; }
  if ((rando_run()->mode == RANDO_SHARED || rando_run()->mode == RANDO_RUSH) && rando_run()->players > 1) { race.news = 0; snprintf(line, sizeof line, de ? "Gemeinsam im Ziel: %s" : "Through together: %s", t); return line; }
  RaceResult r[NET_PLAYERS];
  int n = race_results(r), place = 0;
  for (int i = 0; i < n; i++) if (r[i].player == p) place = r[i].place;
  if (n > 1) snprintf(line, sizeof line, de ? "%d. Platz: %s, %s" : "%d. place: %s, %s", place, coop_name(p, de), t);
  else snprintf(line, sizeof line, de ? "Im Ziel: %s" : "Finished: %s", t);
  return line;
}
