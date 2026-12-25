#include "game/setup_code.h"
#include "game/difficulty.h"
#include "game/rules.h"
#include <stdio.h>
#include <string.h>

static const char letters[] = "0123456789ABCDEFGHJKMNPQRSTVWXYZ";                // none that looks like another
static const char seed_letters[] = "-0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ";
static const char head[] = "ORC12";
enum { FIELDS = 11, GROUP = 5, CHECK_BITS = 10, BITS = 200 };

typedef struct { uint8_t bit[BITS]; int n; } Bits;
static void put(Bits *b, uint32_t v, int bits) { for (int i = 0; i < bits && b->n < BITS; i++) b->bit[b->n++] = v >> i & 1; }
static uint32_t get(Bits *b, int bits) { uint32_t v = 0; for (int i = 0; i < bits; i++, b->n++) if (b->n < BITS) v |= (uint32_t)b->bit[b->n] << i; return v; }
static uint32_t check(const Bits *b, int n) {
  uint32_t h = 0x811c9dc5u;
  for (int i = 0; i < n; i++) h = (h ^ b->bit[i]) * 0x01000193u;
  h = (h ^ h >> 15) * 0x85ebca6bu;
  h ^= h >> 13;
  return h & ((1u << CHECK_BITS) - 1);
}

void setup_code_write(const RandoRun *run, char out[SETUP_CODE_MAX]) {
  Bits b = {0};
  int n = (int)strlen(run->seed);
  put(&b, run->mode, 3);
  put(&b, (uint32_t)run->players, 2);
  put(&b, run->start, 1);
  put(&b, (uint32_t)(run->damage ? run->damage - 1 : 0), 2);
  put(&b, run->fast, 1);
  put(&b, run->shared_bosses, 1);
  put(&b, run->no_boss_bar, 1);
  put(&b, run->keep_intro, 1);
  put(&b, run->rules, 4);
  put(&b, run->options, 23);
  put(&b, (uint32_t)n, 5);
  for (int i = 0; i < n; i++) { const char *at = strchr(seed_letters, run->seed[i]); put(&b, at ? (uint32_t)(at - seed_letters) : 0, 6); }
  put(&b, check(&b, b.n), CHECK_BITS);
  int k = snprintf(out, SETUP_CODE_MAX, "%s", head), all = (b.n + 4) / 5;
  b.n = 0;
  for (int i = 0; i < all; i++) {
    if (i % GROUP == 0) out[k++] = '-';
    out[k++] = letters[get(&b, 5)];
  }
  out[k] = 0;
}

static int value(char c) {
  if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
  if (c == 'O') c = '0';
  if (c == 'I' || c == 'L') c = '1';
  const char *at = c ? strchr(letters, c) : NULL;
  return at ? (int)(at - letters) : -1;
}

bool setup_code_read(const char *text, RandoRun *run) {
  for (; *text; text++) {
    int i = 0;
    while (head[i] && value(text[i]) >= 0 && value(text[i]) == value(head[i])) i++;
    if (!head[i]) break;
  }
  if (!*text) return false;
  Bits b = {0};
  for (text += strlen(head); *text && b.n + 5 <= BITS; text++) {
    if (*text == '-') continue;
    int v = value(*text);
    if (v < 0) break;
    put(&b, (uint32_t)v, 5);
  }
  int had = b.n;
  b.n = 0;
  RandoRun r = {.player = 1};
  r.mode = (RandoMode)get(&b, 3);
  r.players = (int)get(&b, 2);
  r.start = (uint8_t)get(&b, 1);
  r.damage = (uint8_t)(get(&b, 2) + 1);
  r.fast = get(&b, 1);
  r.shared_bosses = get(&b, 1);
  r.no_boss_bar = get(&b, 1);
  r.keep_intro = get(&b, 1);
  r.rules = (uint8_t)get(&b, 4);
  r.options = get(&b, 23);
  int n = (int)get(&b, 5);
  if (n > RANDO_SEED_MAX || r.mode > RANDO_RUSH || r.players < 1 || r.players > 3 || rando_goal_of(r.options) > GOAL_RANDOM) return false;
  for (int i = 0; i < n; i++) {
    uint32_t v = get(&b, 6);
    if (v >= sizeof seed_letters - 1) return false;
    r.seed[i] = seed_letters[v];
  }
  int whole = b.n;
  if (whole + CHECK_BITS > had || get(&b, CHECK_BITS) != check(&b, whole)) return false;
  for (int i = whole + CHECK_BITS; i < had; i++) if (i >= whole + CHECK_BITS + 4 || b.bit[i]) return false;             // nothing but what fills the last letter
  *run = r;
  return true;
}

static uint32_t dice;
static bool chance(int percent) { dice ^= dice << 13; dice ^= dice >> 17; dice ^= dice << 5; return (int)(dice >> 7) % 100 < percent; }
static int among(int n) { chance(0); return (int)(dice >> 9) % n; }

void setup_daily(int year, int month, int day, RandoRun *run) {
  *run = (RandoRun){.mode = RANDO_SOLO, .players = 1, .player = 1, .damage = 1, .shared_bosses = true};
  snprintf(run->seed, sizeof run->seed, "DAILY-%04d%02d%02d", year % 10000, month % 100, day % 100);
  dice = 0x9e3779b9u;
  for (const char *p = run->seed; *p; p++) dice = (dice ^ (uint8_t)*p) * 0x01000193u;
  dice |= 1;
  for (int i = 0; i < 8; i++) chance(0);
  uint32_t o = RANDO_CHESTS | RANDO_DUNGEONS | RANDO_GIFTS | RANDO_STORES | RANDO_PRICES | RANDO_CROSS | RANDO_RACE;
  static const struct { uint32_t bit; int percent; } more[] = {{RANDO_BOSSES, 50}, {RANDO_GASHA, 30}, {RANDO_ENTRANCES, 40}, {RANDO_BOSS_SWAP, 50}, {RANDO_FLUTES, 40}, {RANDO_TRADES, 40}, {RANDO_BAG, 40}, {RANDO_SWORD, 75}};
  for (size_t i = 0; i < sizeof more / sizeof *more; i++) if (chance(more[i].percent)) o |= more[i].bit;
  int goal = among(3);
  o |= rando_goal_bits(goal == 0 ? GOAL_EACH + 3 + among(4) : goal == 1 ? GOAL_TOTAL + 5 + among(7) : GOAL_RANDOM);     // fewer than all: it is for one day
  run->options = rando_new_options(o);
  run->start = (uint8_t)among(2);
  if (chance(25)) run->rules |= RULE_HERO;
  else if (chance(25)) run->damage = 2;
  if (chance(50)) run->rules |= RULE_CHAOS;
  if (chance(40)) run->rules |= RULE_MUSIC;
  run->fast = chance(25);
}
