#include "platform/runs.h"
#include "game/difficulty.h"
#include "game/progress.h"
#include "game/rules.h"
#include "game/rush.h"
#include "game/setup_code.h"
#include "platform/setup.h"
#include "ui/savefile.h"
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *const kind[] = {"", "solo", "koop", "multi", "rennen", "rush"};
enum { KINDS = sizeof kind / sizeof *kind };

void run_folder(const RandoRun *q, char *run, size_t size) {
  int n = snprintf(run, size, "randomizer/%s-%s", q->seed, kind[q->mode]);
  if (q->mode != RANDO_SOLO) n += snprintf(run + n, size - (size_t)n, "%d", q->players);
  n += snprintf(run + n, size - (size_t)n, "-%03x", q->options);
  if (q->mode != RANDO_SOLO) n += snprintf(run + n, size - (size_t)n, "-spieler%d", q->player);
  snprintf(run + n, size - (size_t)n, "/");
}

bool run_from_folder(const char *name, RandoRun *q) {
  char s[RUN_NAME], again[RUN_NAME], want[RUN_NAME + 16], *cut;
  *q = (RandoRun){.players = 1, .player = 1};
  if (strlen(name) >= sizeof s || strpbrk(name, "/\\.:")) return false;
  snprintf(s, sizeof s, "%s", name);
  // from the end: a seed can hold a dash
  if (!(cut = strrchr(s, '-'))) return false;
  if (!strncmp(cut + 1, "spieler", 7)) {
    q->player = atoi(cut + 8);
    *cut = 0;
    if (!(cut = strrchr(s, '-'))) return false;
  }
  q->options = (uint32_t)strtoul(cut + 1, NULL, 16);
  *cut = 0;
  if (!(cut = strrchr(s, '-'))) return false;
  *cut++ = 0;
  for (int k = RANDO_SOLO; k < KINDS; k++) if (!strncmp(cut, kind[k], strlen(kind[k]))) { q->mode = (RandoMode)k; if (k != RANDO_SOLO) q->players = atoi(cut + strlen(kind[k])); }
  if (q->mode == RANDO_OFF || q->options & ~(uint32_t)RANDO_OPTIONS || strlen(s) > RANDO_SEED_MAX || !rando_clean_seed(s, q->seed)) return false;
  if (q->players < 1 || q->players > NET_PLAYERS || q->player < 1 || q->player > q->players) return false;
  run_folder(q, again, sizeof again);
  snprintf(want, sizeof want, "randomizer/%s/", name);
  return !strcmp(again, want);
}

bool run_file_read(const char *path, RandoRun *run, bool *active) {
  int on = 0, mode = 0;
  unsigned options = 0;
  *run = (RandoRun){0};
  FILE *f = fopen(path, "r");
  if (!f) return false;
  bool ok = fscanf(f, "%d %d %d %d %u %16s", &on, &mode, &run->players, &run->player, &options, run->seed) == 6 && (mode & 15) >= RANDO_SOLO && (mode & 15) <= RANDO_RUSH && mode >> 6 == 0 &&
            run->players >= 1 && run->players <= NET_PLAYERS && run->player >= 1 && run->player <= run->players;
  int damage, fast, shared, bar, rules;                 // since 1.2.0: how hard it is goes with the run
  bool hard = ok && fscanf(f, "%d %d %d %d %d", &damage, &fast, &shared, &bar, &rules) == 5 && damage >= 1 && damage <= DAMAGE_MAX;
  if (hard) { run->damage = (uint8_t)damage; run->fast = fast; run->shared_bosses = shared; run->no_boss_bar = !bar; run->rules = (uint8_t)(rules & RULES_ALL); }
  fclose(f);
  run->mode = (RandoMode)(mode & 15);
  run->start = (uint8_t)(mode >> 4 & 1);
  run->keep_intro = mode >> 5 & 1;
  run->options = options & RANDO_OPTIONS;
  if (!ok) *run = (RandoRun){0};
  if (active) *active = ok && on;
  return ok;
}

bool run_file_write(const char *path, const RandoRun *q, bool active) {
  FILE *f = fopen(path, "w");
  if (!f) { fprintf(stderr, "could not write %s\n", path); return false; }
  fprintf(f, "%d %d %d %d %u %s\n", active, (int)q->mode | q->start << 4 | q->keep_intro << 5, q->players, q->player, (unsigned)q->options, q->seed);
  if (q->damage) fprintf(f, "%d %d %d %d %d\n", q->damage, q->fast, q->shared_bosses, !q->no_boss_bar, q->rules);
  return fclose(f) == 0;
}

// --- the list ---------------------------------------------------------------------------------------

typedef struct { const char *cache; const char *const *ids; RunEntry *out; int n, max; } Scan;

static void newest(const char *path, int64_t *when) {
  SDL_PathInfo info;
  if (SDL_GetPathInfo(path, &info) && info.type == SDL_PATHTYPE_FILE && SDL_NS_TO_SECONDS(info.modify_time) > *when) *when = SDL_NS_TO_SECONDS(info.modify_time);
}

// The essences of a world as it was left: in the save state it goes on from, else in the save file.
static int essences_of(const char *dir, bool seasons, int64_t *when) {
  char path[1400];
  int64_t state = 0, save = 0;
  uint8_t bits = 0;
  snprintf(path, sizeof path, "%s/sram.sav", dir);
  newest(path, &save);
  if (save) {
    size_t size = 0;
    uint8_t *sram = oracles_read_file(path, &size);
    for (int i = 0; i < UI_FILES && sram; i++) {
      const uint8_t *file = ui_file_data(sram, size, !seasons, i);
      if (file) { bits = progress_read(seasons, file).essences; break; }
    }
    free(sram);
  }
  snprintf(path, sizeof path, "%s/state_auto", dir);
  newest(path, &state);
  if (state) {
    GB *was = calloc(1, sizeof *was);
    if (was && oracles_load_boot_state(was, path)) bits |= progress_read(seasons, &was->wram[0][PROGRESS_FILE]).essences;          // they only ever get more
    free(was);
  }
  if (state > *when) *when = state;
  if (save > *when) *when = save;
  int n = 0;
  for (; bits; bits &= (uint8_t)(bits - 1)) n++;
  return n;
}

static void read_stats(const char *dir, RunEntry *e, int *damage, int *rules) {
  char path[1300], what[12];
  unsigned long long v;
  snprintf(path, sizeof path, "%sstats.txt", dir);
  newest(path, &e->when);
  FILE *f = fopen(path, "r");
  if (!f) return;
  while (fscanf(f, "%11s %llu", what, &v) == 2) {
    if (!strcmp(what, "ms")) e->ms = v;
    else if (!strcmp(what, "ended")) e->finished = v != 0;
    else if (!strcmp(what, "damage")) *damage = v >= 1 && v <= DAMAGE_MAX ? (int)v : 0;
    else if (!strcmp(what, "rules")) *rules = (int)(v & RULES_ALL);
  }
  fclose(f);
}

static int count_found(const char *dir) {
  char path[1300];
  static uint8_t seen[1 << 14];
  int place, player, n = 0;
  snprintf(path, sizeof path, "%sfound.txt", dir);
  FILE *f = fopen(path, "r");
  if (!f) return 0;
  memset(seen, 0, sizeof seen);
  while (fscanf(f, "%d %d", &place, &player) == 2) if (place >= 0 && place < (int)sizeof seen && !seen[place]) { seen[place] = 1; n++; }
  fclose(f);
  return n;
}

static SDL_EnumerationResult SDLCALL look(void *ctx, const char *parent, const char *name) {
  Scan *s = ctx;
  RandoRun q, told;
  char dir[1200], path[1300];
  SDL_PathInfo info;
  if (s->n >= s->max) return SDL_ENUM_SUCCESS;
  snprintf(dir, sizeof dir, "%s%s", parent, name);
  if (!SDL_GetPathInfo(dir, &info) || info.type != SDL_PATHTYPE_DIRECTORY || !run_from_folder(name, &q)) return SDL_ENUM_CONTINUE;
  RunEntry *e = &s->out[s->n];
  *e = (RunEntry){0};
  run_folder(&q, e->folder, sizeof e->folder);
  snprintf(dir, sizeof dir, "%s%s", s->cache, e->folder);
  int damage = 0, rules = 0;
  read_stats(dir, e, &damage, &rules);
  e->daily = !strncmp(q.seed, "DAILY-", 6) && q.mode == RANDO_SOLO;
  // run.txt is there since 1.3.3. Before that a daily seed tells its settings by itself, and the statistics most of them.
  snprintf(path, sizeof path, "%srun.txt", dir);
  int year, month, day;
  RandoRun of_day;
  if (run_file_read(path, &told, NULL) && told.damage) { q.start = told.start; q.keep_intro = told.keep_intro; q.damage = told.damage; q.fast = told.fast; q.shared_bosses = told.shared_bosses; q.no_boss_bar = told.no_boss_bar; q.rules = told.rules; }
  else if (e->daily && sscanf(q.seed, "DAILY-%4d%2d%2d", &year, &month, &day) == 3 && (setup_daily(year, month, day, &of_day), of_day.options == q.options)) q = of_day;
  else if (damage) { q.damage = (uint8_t)damage; q.rules = (uint8_t)rules; q.shared_bosses = true; }
  e->run = q;
  for (int g = 0; g < 2; g++) {
    snprintf(path, sizeof path, "%s%s", dir, s->ids[g]);
    e->essences += essences_of(path, g == 1, &e->when);
  }
  if (!e->when) { SDL_GetPathInfo(dir, &info); e->when = SDL_NS_TO_SECONDS(info.modify_time); }
  int goal = rando_goal_of(q.options);
  e->goal = goal == GOAL_RANDOM ? 0 : goal > GOAL_TOTAL ? goal - GOAL_TOTAL : goal ? 2 * goal : 16;            // 0: the seed drew it
  if (q.mode == RANDO_RUSH) {
    snprintf(path, sizeof path, "%srush.txt", dir);
    FILE *f = fopen(path, "r");
    if (f) { if (fscanf(f, "%d", &e->found) != 1) e->found = 0; fclose(f); }
    e->all = RUSH_FIGHTS;
    if (e->found < 0 || e->found > e->all) e->found = e->all;
    e->lost = rush_lost_in(dir);
    e->finished = !e->lost && (e->finished || e->found >= e->all);
  } else {
    e->found = count_found(dir);
    e->all = rando_count(q.options) * (q.mode == RANDO_MULTI ? q.players : 1);
  }
  if (e->found > e->all) e->found = e->all;
  s->n++;
  return SDL_ENUM_CONTINUE;
}

static int later(const void *a, const void *b) {
  const RunEntry *x = a, *y = b;
  return x->when != y->when ? x->when < y->when ? 1 : -1 : strcmp(x->folder, y->folder);
}

int runs_list(const char *cache, const char *const ids[2], RunEntry *out, int max) {
  char top[1100];
  Scan s = {cache, ids, out, 0, max};
  snprintf(top, sizeof top, "%srandomizer/", cache);
  SDL_PathInfo info;
  if (!SDL_GetPathInfo(top, &info)) return 0;
  SDL_EnumerateDirectory(top, look, &s);
  qsort(out, (size_t)s.n, sizeof *out, later);
  return s.n;
}

static SDL_EnumerationResult SDLCALL drop(void *ctx, const char *dir, const char *name) {
  char path[1500];
  SDL_PathInfo info;
  if ((size_t)snprintf(path, sizeof path, "%s%s", dir, name) >= sizeof path) return SDL_ENUM_CONTINUE;
  if (SDL_GetPathInfo(path, &info) && info.type == SDL_PATHTYPE_DIRECTORY) SDL_EnumerateDirectory(path, drop, ctx);
  if (!SDL_RemovePath(path)) *(bool *)ctx = false;
  return SDL_ENUM_CONTINUE;
}

bool run_delete(const char *cache, const char *folder) {
  char name[RUN_NAME], path[1300];
  RandoRun q;
  size_t begin = strlen("randomizer/"), n = strlen(folder);
  if (strncmp(folder, "randomizer/", begin) || n <= begin + 1 || n >= sizeof name + begin || folder[n - 1] != '/') return false;
  snprintf(name, sizeof name, "%.*s", (int)(n - begin - 1), folder + begin);
  if (!run_from_folder(name, &q)) return false;         // only what is a run's folder, nothing above or beside it
  snprintf(path, sizeof path, "%s%s", cache, folder);
  bool ok = true;
  SDL_EnumerateDirectory(path, drop, &ok);
  path[strlen(path) - 1] = 0;
  return SDL_RemovePath(path) && ok;
}
