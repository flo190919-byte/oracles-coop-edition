// The randomizer's table: every seed can be finished by its own rules, whatever is mixed, and is the same everywhere.
#include "unit.h"
#include "game/coop.h"
#include "game/rando.h"
#include "game/setup_code.h"

#define DIR "no-such-folder/"
#define HINTS "test-hints-"               // only the beginning of the names

// All switches there are; the goal is a number in the middle of them.
#define EVERYTHING (RANDO_OPTIONS & ~RANDO_GOAL)

static RandoRun run_of(RandoMode mode, int players, int player, uint32_t options, const char *seed) {
  RandoRun r = {.mode = mode, .players = players, .player = player, .options = options};
  snprintf(r.seed, sizeof r.seed, "%s", seed);
  return r;
}

static void every_seed_can_be_finished(void) {
  static const struct { RandoMode mode; int players, seeds, step; } kinds[] = {{RANDO_SOLO, 1, 1, 53}, {RANDO_SHARED, 3, 1, 113}, {RANDO_MULTI, 2, 1, 251}, {RANDO_MULTI, 3, 1, 487}};
  for (size_t m = 0; m < sizeof kinds / sizeof *kinds; m++)
    for (uint32_t low = 0; low <= 65535; low += (uint32_t)kinds[m].step)
      for (int i = 0; i < kinds[m].seeds; i++) {
        uint32_t options = low | (low / (uint32_t)kinds[m].step % 2 ? RANDO_TRADES : 0) | rando_goal_bits((int)(low / (uint32_t)kinds[m].step % 25)) | (low / (uint32_t)kinds[m].step % 5 ? 0 : RANDO_RACE);
        char seed[RANDO_SEED_MAX + 1];
        snprintf(seed, sizeof seed, "T%d", i);
        RandoRun r = run_of(kinds[m].mode, kinds[m].players, kinds[m].players, options, seed);
        ASSERT(rando_start(&r, DIR));
        for (int k = 0; k < rando_places(); k++) ASSERT(rando_place(k).sphere > 0);
      }
}

static void hints_are_kept(void) {
  RandoRun r = run_of(RANDO_MULTI, 2, 1, EVERYTHING, "EULE");
  char path[200];
  snprintf(path, sizeof path, "%shints.txt", HINTS);
  remove(path);
  ASSERT(rando_start(&r, HINTS) && !rando_hints());
  int inside = -1;
  for (int k = 0; k < rando_places() && inside < 0; k++) if (rando_place(k).key && rando_place(k).dungeon == 3 && rando_place(k).world == 1) inside = k;
  FILE *f = fopen(path, "w");
  ASSERT(f && inside >= 0);
  fprintf(f, "%d 2 7\n%d 2 7\n99999 1 3\n", inside, inside);         // twice the same, and nonsense
  fclose(f);
  ASSERT(rando_start(&r, HINTS));
  ASSERT_EQ(rando_hints(), 1);
  RandoHint h = rando_hint(0);
  ASSERT(h.finder == 2 && !h.done && strstr(h.text[1], "Seasons: D3: ") && strstr(h.text[0], "Seasons: D3 "));
  remove(path);
}

// Whoever finds only what the bought hints name can still finish: each is within reach, and there is one until nothing is left.
// The line of the spoiler file about a place: "  where   thing   für Seasons", under the heading of its world and dungeon.
static bool in_spoiler(const char *path, const RandoPlace *p, bool several) {
  FILE *f = fopen(path, "r");
  char line[400], head[100], player[40] = "";
  bool all = false, here = false, found = false;
  if (several) snprintf(player, sizeof player, "%s, ", coop_name(p->world / 2 + 1, true));
  if (p->dungeon) snprintf(head, sizeof head, "%s%s, Dungeon %d\n", player, p->world & 1 ? "Seasons" : "Ages", p->dungeon);
  else snprintf(head, sizeof head, "%s%s, Oberwelt\n", player, p->world & 1 ? "Seasons" : "Ages");
  while (f && fgets(line, sizeof line, f)) {
    if (!strcmp(line, "ALLE FUNDORTE\n")) all = true;
    if (!strcmp(line, "LÖSUNG SCHRITT FÜR SCHRITT\n")) all = false;
    if (line[0] != ' ') here = all && !strcmp(line, head);
    size_t n = strlen(p->where);
    if (!here || strncmp(line, "  ", 2) || strncmp(line + 2, p->where, n) || line[2 + n] != ' ') continue;
    const char *thing = line + 2 + n + strspn(line + 2 + n, " "), *to = strstr(thing, "für ");
    size_t m = strlen(p->item_de);
    found = !strncmp(thing, p->item_de, m) && thing[m] == ' ' && to && strstr(to, p->to_world & 1 ? "Seasons" : "Ages");
    break;
  }
  if (f) fclose(f);
  return found;
}

// Played through by the hints alone. Each must name a thing that brings Link on, in a place that the table opens with what was found so far: when all that
// lies in its first rounds is found, that is the next round. And what it says is what the spoiler file says.
static void hints_tell_the_truth(void) {
  static const struct { RandoMode mode; int players; uint32_t options; } kinds[] = {
    {RANDO_SOLO, 1, EVERYTHING & ~RANDO_RACE}, {RANDO_SOLO, 1, 5119}, {RANDO_SOLO, 1, RANDO_CHESTS | RANDO_GIFTS}, {RANDO_SHARED, 2, 5119 | RANDO_ENTRANCES | RANDO_BAG | RANDO_CROSS}, {RANDO_MULTI, 2, 5119 | RANDO_ENTRANCES}};
  char found[200], hints[200], spoiler[200];
  snprintf(found, sizeof found, "%sfound.txt", HINTS);
  snprintf(hints, sizeof hints, "%shints.txt", HINTS);
  snprintf(spoiler, sizeof spoiler, "%sspoiler.txt", HINTS);
  int seeds = getenv("SEEDS") ? atoi(getenv("SEEDS")) : 1, told = 0;
  for (size_t m = 0; m < sizeof kinds / sizeof *kinds; m++) for (int seed = 0; seed < seeds; seed++) {
    char name[RANDO_SEED_MAX + 1];
    snprintf(name, sizeof name, "KAUF%d", seed);
    RandoRun r = run_of(kinds[m].mode, kinds[m].players, 1, rando_new_options(kinds[m].options), name);
    // round by round: everything of the rounds before is found, so a hint must be from the next one
    remove(found);
    remove(hints);
    ASSERT(rando_start(&r, HINTS) && rando_spoiler(spoiler));
    int last = 0, places = rando_places();
    for (int i = 0; i < places; i++) if (rando_place(i).sphere > last) last = rando_place(i).sphere;
    for (int s = 0; s < last; s++) {
      FILE *f = fopen(found, "w");
      ASSERT(f != NULL);
      for (int i = 0; i < places; i++) if (rando_place(i).mixed && rando_place(i).sphere <= s) fprintf(f, "%d 1\n", i);
      fclose(f);
      ASSERT(rando_start(&r, HINTS));
      int place = rando_next_hint();
      if (place < 0) continue;
      RandoPlace p = rando_place(place);
      // nothing is known of a save here, so what is not mixed counts as taken as soon as it can be
      ASSERT(p.sphere > s && (p.sphere == s + 1 || kinds[m].options != (EVERYTHING & ~RANDO_RACE)));
    }
    // and one after the other
    remove(found);
    ASSERT(rando_start(&r, HINTS));
    int n = 0;
    static bool his[2000];              // what the other one has found
    memset(his, 0, sizeof his);
    for (int place;; n++) {
      // in a multiworld one may have to wait until the other has opened all he can
      while ((place = rando_next_hint()) < 0 && r.mode == RANDO_MULTI) {
        FILE *f = fopen(found, "a");
        ASSERT(f != NULL);
        int more = 0;
        for (int i = 0; i < places; i++) if (rando_place(i).mixed && rando_place(i).world / 2 && !his[i] && rando_reach(i)) { fprintf(f, "%d 2\n", i); his[i] = true; more++; }
        fclose(f);
        if (!more) break;
        ASSERT(rando_start(&r, HINTS));
      }
      if (place < 0) break;
      RandoPlace p = rando_place(place);
      bool end = p.treasure == 0x40;
      ASSERT(p.key || end || strstr(p.item, "Bomb"));                    // bombs, where they stand in for a sword
      ASSERT(p.world / 2 == 0);
      if (p.mixed && !in_spoiler(spoiler, &p, r.mode == RANDO_MULTI)) fprintf(stderr, "  %d %d %s / %s / %d\n", p.world, p.dungeon, p.where, p.item_de, p.to_world);
      ASSERT(!p.mixed || in_spoiler(spoiler, &p, r.mode == RANDO_MULTI));
      rando_buy_hint(place);
      RandoHint h = rando_hint(0);
      ASSERT(h.bought && !h.done && h.open);
      if (p.key) {
        ASSERT(strstr(h.text[1], p.world & 1 ? "Seasons: " : "Ages: ") && !strstr(h.text[1], p.where));         // a German name for each
        ASSERT(strncasecmp(strstr(h.text[0], p.world & 1 ? "Seasons: " : "Ages: ") + (p.world & 1 ? 9 : 6), p.where, strlen(p.where)) == 0 && !strncmp(h.text[0], p.item, strlen(p.item)));
      }
      ASSERT(rando_next_hint() != place);       // nobody pays twice for the same
      FILE *f = fopen(found, "a");
      ASSERT(f != NULL);
      fprintf(f, "%d 1\n", place);
      fclose(f);
      ASSERT(rando_start(&r, HINTS));
      ASSERT(rando_hints() == n + 1 && rando_hint(0).done);
    }
    fprintf(stderr, "  %s, mode %d, options %x: %d hints\n", name, r.mode, r.options, n);
    ASSERT(n > 10);
    told += n;
    int shut = 0;                       // whoever follows them has everything within reach
    for (int i = 0; i < places; i++) shut += !rando_reach(i);
    ASSERT_EQ(shut, 0);
  }
  fprintf(stderr, "  %d hints\n", told);
  remove(found);
  remove(hints);
  remove(spoiler);
  RandoRun race = run_of(RANDO_SOLO, 1, 1, 5119 | RANDO_RACE, "KAUF"), day;
  ASSERT(rando_start(&race, DIR) && !rando_sells_hints() && rando_next_hint() < 0);
  setup_daily(2026, 12, 27, &day);
  ASSERT(rando_start(&day, DIR) && !rando_sells_hints() && rando_next_hint() < 0);
}

static void entrances_are_a_secret(void) {
  char path[200];
  snprintf(path, sizeof path, "%sentrances.txt", HINTS);
  remove(path);
  RandoRun r = run_of(RANDO_SOLO, 1, 1, 5119 | RANDO_ENTRANCES, "TUER");
  ASSERT(rando_start(&r, HINTS));
  for (int g = 0; g < 2; g++) for (int d = 1; d <= 8; d++) ASSERT(!rando_door(g, d));
  FILE *f = fopen(path, "w");
  ASSERT(f != NULL);
  fprintf(f, "0 3\n1 8\n1 8\n7 1\n0 9\n");
  fclose(f);
  ASSERT(rando_start(&r, HINTS));
  for (int g = 0; g < 2; g++) for (int d = 1; d <= 8; d++) ASSERT_EQ(rando_door(g, d), (g == 0 && d == 3) || (g == 1 && d == 8) ? rando_behind(g, d) : 0);
  remove(path);
  r.options &= ~(uint32_t)RANDO_ENTRANCES;
  ASSERT(rando_start(&r, HINTS));
  for (int g = 0; g < 2; g++) for (int d = 1; d <= 8; d++) ASSERT_EQ(rando_door(g, d), g << 4 | d);
}

static void nothing_is_lost_or_doubled(void) {
  int to[6] = {0}, in[6] = {0}, mixed = 0;
  RandoRun r = run_of(RANDO_MULTI, 3, 1, RANDO_CHESTS | RANDO_GIFTS, "ZELDA");
  ASSERT(rando_start(&r, DIR));
  for (int k = 0; k < rando_places(); k++) {
    RandoPlace p = rando_place(k);
    in[p.world]++;
    to[p.to_world]++;
    mixed += p.mixed;
    if (!p.mixed) ASSERT(p.to_world == p.world);
  }
  for (int w = 0; w < 6; w++) ASSERT_EQ(in[w], to[w]);
  ASSERT_EQ(mixed, 3 * rando_count(RANDO_CHESTS | RANDO_GIFTS));
}

static void all_players_get_the_same_table(void) {
  static RandoPlace one[1000];
  char seed[RANDO_SEED_MAX + 1];
  ASSERT(rando_clean_seed(" hyrule 42!", seed) && !strcmp(seed, "HYRULE42"));
  ASSERT(!rando_clean_seed(" !?", seed));
  RandoRun r = run_of(RANDO_MULTI, 3, 1, RANDO_ALL, "hyrule 42");
  ASSERT(rando_start(&r, DIR));
  uint32_t id = rando_id();
  int n = rando_places();
  ASSERT(n <= 1000);
  for (int k = 0; k < n; k++) one[k] = rando_place(k);
  for (int player = 2; player <= 3; player++) {
    r = run_of(RANDO_MULTI, 3, player, RANDO_ALL, "HYRULE42");
    ASSERT(rando_start(&r, DIR));
    ASSERT(rando_id() == id && rando_places() == n);
    for (int k = 0; k < n; k++) { RandoPlace p = rando_place(k); ASSERT(p.item == one[k].item && p.to_world == one[k].to_world); }
  }
  r.options = RANDO_CHESTS;
  ASSERT(rando_start(&r, DIR) && rando_id() != id);
  r.player = 4;
  ASSERT(!rando_start(&r, DIR));
  ASSERT(!rando_on() && !rando_id() && !rando_places());
}

static void entrances_and_bosses_only_change_places(void) {
  RandoRun r = run_of(RANDO_MULTI, 2, 1, RANDO_ALL, "DOORS");
  ASSERT(rando_start(&r, DIR));
  int elsewhere = 0;
  for (int pair = 0; pair < 4; pair += 2) {
    bool seen[2][9] = {{false}};
    for (int w = pair; w < pair + 2; w++) {
      const char *boss[9];
      for (int d = 1; d <= 8; d++) {
        int to = rando_behind(w, d);
        ASSERT(to % 16 >= 1 && to % 16 <= 8 && !seen[to / 16][to % 16]);
        seen[to / 16][to % 16] = true;
        elsewhere += to != (w & 1) * 16 + d;
        boss[d] = rando_boss(w, d);
        ASSERT(boss[d] != NULL);
        for (int k = 1; k < d; k++) ASSERT(strcmp(boss[k], boss[d]));
      }
    }
  }
  ASSERT(elsewhere > 8);
  r = run_of(RANDO_SOLO, 1, 1, RANDO_CHESTS, "DOORS");
  ASSERT(rando_start(&r, DIR));
  for (int w = 0; w < 2; w++) for (int d = 1; d <= 8; d++) ASSERT_EQ(rando_behind(w, d), w * 16 + d);
}

static void prices_are_fair(void) {
  RandoRun r = run_of(RANDO_SOLO, 1, 1, RANDO_GIFTS | RANDO_PRICES, "SHOP");
  ASSERT(rando_start(&r, DIR));
  int priced = 0;
  for (int k = 0; k < rando_places(); k++) {
    RandoPlace p = rando_place(k);
    if (!p.price) continue;
    priced++;
    ASSERT(p.price >= 10 && p.price <= 300 && p.treasure >= 0x80);
  }
  ASSERT_EQ(priced, 12);
}

// Runs from before the stores could be mixed go on as they are: the same places, the same table.
static void a_run_without_the_stores_is_as_before(void) {
  RandoRun r = run_of(RANDO_MULTI, 3, 1, RANDO_ALL & ~RANDO_STORES, "HYRULE42");
  ASSERT(rando_start(&r, DIR));
  ASSERT_EQ(rando_id(), 1896334545u);
  ASSERT_EQ(rando_places(), 909);
  for (int k = 0; k < rando_places(); k++) ASSERT(rando_place(k).treasure != 0x81 && rando_place(k).treasure != 0xc5);
  ASSERT_EQ(rando_count(RANDO_STORES), 14);
  r.options = RANDO_ALL;
  ASSERT(rando_start(&r, DIR));
  ASSERT_EQ(rando_places(), 909 + 3 * 14);
  for (int k = 0; k < rando_places(); k++) {
    RandoPlace p = rando_place(k);
    if (p.treasure == 0x83 || p.treasure == 0x84) ASSERT(p.price < 100);       // two digits on the shelf
    if (p.treasure == 0x81 || p.treasure == 0xc5) ASSERT(p.mixed && !p.key);
  }
}

static void the_counts_add_up(void) {
  RandoRun run = {.mode = RANDO_MULTI, .players = 2, .player = 2, .options = RANDO_ALL, .seed = "COUNT"};
  ASSERT(rando_start(&run, "/nowhere/"));
  int found[2], all[2];
  for (int g = 0; g < 2; g++) rando_checks(g, &found[g], &all[g]);
  ASSERT_EQ(all[0] + all[1], rando_count(RANDO_ALL));
  ASSERT_EQ(found[0] + found[1], 0);
  ASSERT_EQ(rando_got(true, 0x05, -1), 0);
  rando_stop();
  rando_checks(false, &found[0], &all[0]);
  ASSERT_EQ(all[0], 0);
  uint8_t flags[0x400];
  memset(flags, 0xff, sizeof flags);
  rando_rooms(true, flags, &found[1], &all[1]);
  ASSERT(all[1] > 80 && found[1] == all[1]);
}

// Runs from 1.4.3: begun without a sword, each world's first one lies somewhere, once, and only three places in Seasons can be had before it.
static void nothing_asks_for_a_sword_before_it_is_there(void) {
  for (int i = 0; i < 60; i++) {
    char seed[RANDO_SEED_MAX + 1];
    snprintf(seed, sizeof seed, "S%d", i);
    static const RandoMode modes[] = {RANDO_SOLO, RANDO_SHARED, RANDO_MULTI};
    int options = rando_new_options((uint16_t)(i < 30 ? RANDO_ALL & ~RANDO_SWORD : (i * 547) & RANDO_ALL & ~RANDO_SWORD)) & ~RANDO_TOOLS;
    RandoRun r = run_of(modes[i % 3], i % 3 ? 2 + i % 2 : 1, 1, options, seed);
    ASSERT(options & RANDO_SWORDS && rando_start(&r, DIR));
    int sword[6] = {0}, swords[6] = {0}, worlds = i % 3 == 2 ? 2 * r.players : 2, early = 0;
    for (int k = 0; k < rando_places(); k++) {
      RandoPlace p = rando_place(k);
      if (!strcmp(p.item, "Wooden Sword")) { ASSERT(p.key && p.mixed); sword[p.to_world] = p.sphere; swords[p.to_world]++; }
    }
    for (int w = 0; w < worlds; w++) ASSERT_EQ(swords[w], 1);
    for (int k = 0; k < rando_places(); k++) {
      RandoPlace p = rando_place(k);
      bool free = p.world & 1 && ((p.group == 3 && p.room == 0x86) || (p.group == 4 && (p.room == 0x03 || p.room == 0x06)));
      early += free;
      if (!free) ASSERT(p.sphere > sword[p.world]);
      else if (p.room != 0x06) ASSERT_EQ(p.sphere, 1);
    }
    ASSERT_EQ(early, 3 * worlds / 2);
  }
  ASSERT_EQ(rando_new_options(RANDO_ALL) & (RANDO_SWORDS | RANDO_TOOLS), 0);
  ASSERT(rando_new_options(RANDO_CROSS) & RANDO_OWN && !(rando_new_options(RANDO_ALL | RANDO_OWN) & RANDO_OWN));
  RandoRun r = run_of(RANDO_SOLO, 1, 1, 16367, "ALT143");
  ASSERT(rando_start(&r, DIR));
  ASSERT_EQ(rando_id(), 1612735878u);
}

// Since 1.4.4 other things make up for it, where they do: much can be had before the sword, but never what takes a blade.
static void tools_make_up_for_the_sword(void) {
  int before[2] = {0};
  for (int i = 0; i < 60; i++) {
    char seed[RANDO_SEED_MAX + 1];
    snprintf(seed, sizeof seed, "W%d", i);
    RandoRun r = run_of(i % 2 ? RANDO_MULTI : RANDO_SOLO, i % 2 ? 2 : 1, 1, rando_new_options(RANDO_ALL & ~RANDO_SWORD), seed);
    ASSERT(r.options & RANDO_TOOLS && rando_start(&r, DIR));
    int sword[6] = {0}, swords = 0;
    for (int k = 0; k < rando_places(); k++) {
      RandoPlace p = rando_place(k);
      ASSERT(p.sphere > 0);
      if (!strcmp(p.item, "Wooden Sword")) { sword[p.to_world] = p.sphere; swords++; }
    }
    ASSERT_EQ(swords, 2 * r.players);
    for (int k = 0; k < rando_places(); k++) {
      RandoPlace p = rando_place(k);
      if (!strcmp(p.where, "black tower worker")) ASSERT_EQ(p.sphere, 1);
      if (p.sphere > sword[p.world]) continue;
      before[p.world & 1]++;
      ASSERT(strcmp(p.where, "d8 maze chest") && strcmp(p.where, "d8 armos chest") && strcmp(p.where, "d5 basement") && strcmp(p.where, "rescue nayru") && strncmp(p.where, "gasha", 5));
    }
  }
  ASSERT(before[0] > 90 * 4 && before[1] > 90 * 3);
}

// With one bag for both worlds everything can still be had, and each world gets what lies there for the other.
static void one_bag_does_for_both_worlds(void) {
  for (int i = 0; i < 24; i++) {
    char seed[RANDO_SEED_MAX + 1];
    snprintf(seed, sizeof seed, "B%d", i);
    RandoRun r = run_of(i % 3 ? i % 3 == 1 ? RANDO_SHARED : RANDO_MULTI : RANDO_SOLO, i % 3 ? 2 : 1, 1, rando_new_options((uint16_t)(RANDO_BAG | (i % 2 ? RANDO_ALL : RANDO_ALL & ~RANDO_SWORD) | (i % 4 < 2 ? RANDO_CROSS : 0))), seed);
    ASSERT(r.options & RANDO_BAG && rando_start(&r, DIR));
    ASSERT(rando_bag(0x19) && !rando_bag(0x05));
    int feathers = 0, bracelets = 0, shovels = 0, boomerangs = 0;
    for (int k = 0; k < rando_places(); k++) {
      RandoPlace p = rando_place(k);
      ASSERT(p.sphere > 0);
      feathers += !strcmp(p.item, "Roc's Feather");
      bracelets += !strcmp(p.item, "Power Bracelet");
      shovels += !strcmp(p.item, "Shovel");
      boomerangs += !strcmp(p.item, "Boomerang");
    }
    int pairs = i % 3 == 2 ? 2 : 1;
    ASSERT(feathers == 2 * pairs && bracelets == 2 * pairs && shovels == pairs && boomerangs == 2 * pairs);
  }
  rando_stop();
  ASSERT(!rando_bag(0x19));
}

// The flutes are three finds of the pool, each once, and somebody without one is never sent where an animal is needed.
static void the_flutes_are_three_finds(void) {
  for (int i = 0; i < 40; i++) {
    char seed[RANDO_SEED_MAX + 1];
    snprintf(seed, sizeof seed, "F%d", i);
    RandoRun r = run_of(i % 2 ? RANDO_MULTI : RANDO_SOLO, i % 2 ? 2 : 1, 1, RANDO_RULES | RANDO_FLUTES | RANDO_CHESTS | RANDO_GIFTS | RANDO_DUNGEONS, seed);
    ASSERT(rando_start(&r, DIR));
    int n[2][3] = {{0}}, first[2] = {255, 255}, natzu[2] = {255, 255};
    for (int k = 0; k < rando_places(); k++) {
      RandoPlace p = rando_place(k);
      for (int a = 0; a < 3; a++) if (!strcmp(p.item, a == 0 ? "Ricky's Flute" : a == 1 ? "Dimitri's Flute" : "Moosh's Flute")) {
        n[p.to_world / 2][a]++;
        if (p.sphere < first[p.to_world / 2]) first[p.to_world / 2] = p.sphere;
      }
      if (p.world % 2 && p.dungeon == 4 && p.sphere < natzu[p.world / 2]) natzu[p.world / 2] = p.sphere;
    }
    for (int pair = 0; pair < (i % 2 ? 2 : 1); pair++) {
      for (int a = 0; a < 3; a++) ASSERT_EQ(n[pair][a], 1);
      ASSERT(first[pair] < natzu[pair]);
    }
  }
  ASSERT_EQ(rando_count(RANDO_FLUTES), 3);
}

// The rules since 1.2: what lies in the first dungeon of Ages behind its pots waits for the bracelet, and the basement for all keys.
static void the_first_dungeon_closes_no_way(void) {
  for (int i = 0; i < 60; i++) {
    char seed[RANDO_SEED_MAX + 1];
    snprintf(seed, sizeof seed, "D%d", i);
    RandoRun r = run_of(RANDO_SOLO, 1, 1, RANDO_RULES | RANDO_CHESTS | RANDO_GIFTS | RANDO_DUNGEONS, seed);
    ASSERT(rando_start(&r, DIR));
    int bracelet = 255, key = 0, pot = 255, basement = 255;
    for (int k = 0; k < rando_places(); k++) {
      RandoPlace p = rando_place(k);
      if (p.to_world == 0 && !strcmp(p.item, "Power Bracelet") && p.sphere < bracelet) bracelet = p.sphere;
      if (p.to_world == 0 && !strcmp(p.item, "Small Key D1") && p.sphere > key) key = p.sphere;
      if (!strcmp(p.where, "d1 pot chest") || !strcmp(p.where, "d1 west terrace")) { if (p.sphere < pot) pot = p.sphere; }
      if (!p.world && !strcmp(p.where, "d1 basement")) basement = p.sphere;
    }
    ASSERT(pot > bracelet && basement > key);
  }
}

static void a_setup_code_comes_back_whole(void) {
  RandoRun q = {.mode = RANDO_SHARED, .players = 3, .player = 1, .options = 0x637e2f, .start = 1, .damage = 3, .fast = true, .no_boss_bar = true, .rules = 11}, r;
  snprintf(q.seed, sizeof q.seed, "AB-12Z");
  char code[SETUP_CODE_MAX], text[120];
  setup_code_write(&q, code);
  snprintf(text, sizeof text, "nimm %s !", code);
  ASSERT(setup_code_read(text, &r));
  ASSERT(r.mode == q.mode && r.players == 3 && r.options == q.options && r.start == 1 && r.damage == 3 && r.fast && r.no_boss_bar && !r.shared_bosses && r.rules == 11 && !strcmp(r.seed, q.seed));
  code[9] = code[9] == 'A' ? 'B' : 'A';
  ASSERT(!setup_code_read(code, &r));
  ASSERT(!setup_code_read("", &r) && !setup_code_read("ORC12-", &r));
}
static void a_day_is_the_same_for_all(void) {
  RandoRun a, b;
  setup_daily(2026, 12, 25, &a);
  setup_daily(2026, 12, 25, &b);
  ASSERT(!memcmp(&a, &b, sizeof a) && !strcmp(a.seed, "DAILY-20261225") && a.options & RANDO_RACE);
}

int main(void) {
  RUN(a_setup_code_comes_back_whole);
  RUN(a_day_is_the_same_for_all);
  RUN(the_flutes_are_three_finds);
  RUN(the_first_dungeon_closes_no_way);
  RUN(the_counts_add_up);
  RUN(nothing_asks_for_a_sword_before_it_is_there);
  RUN(tools_make_up_for_the_sword);
  RUN(one_bag_does_for_both_worlds);
  if (!getenv("QUICK")) RUN(every_seed_can_be_finished);
  RUN(hints_are_kept);
  RUN(hints_tell_the_truth);
  RUN(entrances_are_a_secret);
  RUN(nothing_is_lost_or_doubled);
  RUN(all_players_get_the_same_table);
  RUN(entrances_and_bosses_only_change_places);
  RUN(prices_are_fair);
  RUN(a_run_without_the_stores_is_as_before);
  return 0;
}
