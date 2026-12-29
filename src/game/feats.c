#include "game/feats.h"
#include "game/coop_boss.h"
#include "game/finale.h"
#include "game/game.h"
#include "game/heroes.h"
#include "game/loadout.h"
#include "game/race.h"
#include "game/rando.h"
#include "game/rules.h"
#include "game/rush.h"
#include "game/stats.h"
#include <stdio.h>
#include <string.h>

const FeatText feat_texts[FEATS] = {
  [FEAT_FIRST_FIND] = {{"Erster Fund", "First find"}, {"Finde deinen ersten gemischten Gegenstand.", "Find your first mixed item."}},
  [FEAT_HUNDRED] = {{"Schatzsucher", "Treasure hunter"}, {"100 Fundorte in einem Durchgang.", "100 places in one run."}},
  [FEAT_ALL_CHECKS] = {{"Nichts übersehen", "Nothing missed"}, {"Alle Fundorte eines Durchgangs.", "Every place of a run."}},
  [FEAT_VERAN] = {{"Licht über Labrynna", "Light over Labrynna"}, {"Besiege Veran.", "Defeat Veran."}},
  [FEAT_ONOX] = {{"Frühling für Holodrum", "Spring for Holodrum"}, {"Besiege Onox.", "Defeat Onox."}},
  [FEAT_GANON] = {{"Das wahre Finale", "The true finale"}, {"Besiege Ganon. Öffnet die goldene Tunika.", "Defeat Ganon. Opens the golden tunic."}, HERO_GOLD},
  [FEAT_REVERSE] = {{"Verkehrte Welt", "World turned over"}, {"Meistere das wahre Finale als freigeschaltete Figur.", "Master the true finale as an unlocked character."}},
  [FEAT_NO_SWORD] = {{"Mit leeren Händen", "Empty-handed"}, {"Schaffe einen Randomizer ohne Start-Schwert.", "Finish a randomizer without the starting sword."}},
  [FEAT_NO_DEATH] = {{"Unsterblich", "Immortal"}, {"Schaffe einen Randomizer, ohne einmal umzufallen.", "Finish a randomizer without falling once."}},
  [FEAT_HERO] = {{"Echter Held", "A true hero"}, {"Schaffe einen Randomizer ganz im Heldenmodus. Öffnet die schwarze Tunika.", "Finish a randomizer in hero mode all the way. Opens the black tunic."}, HERO_BLACK},
  [FEAT_HEARTS] = {{"Ein Herz und eine Seele", "One heart, one soul"}, {"Schafft zu zweit oder zu dritt einen Durchgang mit Koop-Seelenband. Öffnet die rosa Tunika.", "Finish a run with shared hearts, two or three of you. Opens the pink tunic."}, HERO_PINK},
  [FEAT_MULTI] = {{"Welten verbunden", "Worlds connected"}, {"Schaffe einen Multiworld-Durchgang.", "Finish a multiworld run."}},
  [FEAT_RACE] = {{"Um eine Nasenlänge", "By a nose"}, {"Gewinne ein Rennen gegen Mitspieler.", "Win a race against other players."}},
  [FEAT_DAILY] = {{"Tagewerk", "A day's work"}, {"Beende einen Daily Seed. Öffnet die weiße Tunika.", "Finish a daily seed. Opens the white tunic."}, HERO_WHITE},
  [FEAT_RUSH] = {{"Einer nach dem anderen", "One after the other"}, {"Schaffe den Boss-Rush. Öffnet die violette Tunika.", "Finish the boss rush. Opens the violet tunic."}, HERO_VIOLET},
  [FEAT_RUSH_CLEAN] = {{"Ohne Pause, ohne Fall", "No rest, no fall"}, {"Schaffe den Boss-Rush, ohne einmal umzufallen.", "Finish the boss rush without falling once."}},
  [FEAT_BOSS_CLEAN] = {{"Unberührt", "Untouched"}, {"Besiege allein einen Boss, ohne getroffen zu werden.", "Defeat a boss alone without being hit."}},
  [FEAT_TRIO_CLEAN] = {{"Drei wie einer", "Three as one"}, {"Besiegt zu dritt einen Boss, ohne dass du getroffen wirst.", "Defeat a boss, three of you, without you being hit."}},
  [FEAT_CHAOS] = {{"Chaos-Freund", "Friend of chaos"}, {"Erlebe zehn Chaos-Truhen in einem Durchgang.", "Live through ten chaos chests in one run."}},
  [FEAT_RINGS] = {{"Ringträger", "Ring bearer"}, {"Besitze 20 geschätzte Ringe in einer Welt.", "Own 20 appraised rings in one world."}},
  [FEAT_TRADES] = {{"Gute Geschäfte", "Good business"}, {"Finde alle zwölf Tauschdinge einer Welt.", "Find all twelve trade items of one world."}},
  [FEAT_TRAVEL] = {{"Weltenbummler", "Globetrotter"}, {"Reise in einem Durchgang 20-mal in die andere Welt. Öffnet die türkise Tunika.", "Travel to the other world 20 times in one run. Opens the turquoise tunic."}, HERO_TEAL}};

static struct { char path[1300]; uint32_t done, news; } book;

static void open_tunics(void) { for (int i = 0; i < FEATS; i++) if (book.done >> i & 1 && feat_texts[i].hero) hero_unlock(feat_texts[i].hero); }

void feats_load(const char *path) {
  book.done = book.news = 0;
  snprintf(book.path, sizeof book.path, "%s", path);
  FILE *f = fopen(path, "r");
  unsigned done;
  if (f && fscanf(f, "%u", &done) == 1) book.done = done & ((1u << FEATS) - 1);
  if (f) fclose(f);
  open_tunics();
}
bool feat_done(int feat) { return feat >= 0 && feat < FEATS && book.done >> feat & 1; }
int feats_count(void) { int n = 0; for (int i = 0; i < FEATS; i++) n += feat_done(i); return n; }
void feat_reach(int feat) {
  if (feat < 0 || feat >= FEATS || feat_done(feat)) return;
  book.done |= 1u << feat;
  book.news |= 1u << feat;
  FILE *f = book.path[0] ? fopen(book.path, "w") : NULL;
  if (f) { fprintf(f, "%u\n", (unsigned)book.done); fclose(f); }
  else if (book.path[0]) fprintf(stderr, "could not write %s\n", book.path);
  fprintf(stderr, "feat: %s\n", feat_texts[feat].name[1]);
  open_tunics();
}
int feat_news(void) {
  for (int i = 0; i < FEATS; i++) if (book.news >> i & 1) { book.news &= ~(1u << i); return i; }
  return -1;
}

// A fight begins with a boss' bar and ends with it: when the bar was nearly empty and Link still stands in its room, the boss fell.
static void fights(GB *gb) {
  static struct { bool on, hit; int health, room, players, gone; float left; } f;
  int room = (game_seasons != 0) << 16 | W8(wActiveGroup) << 8 | W8(wActiveRoom), health = W8(wLinkHealth);
  bool shown = gBossBar.shown || gOwnBossBar.shown;
  int players = gBossBar.shown ? gBossBar.players : 1;
  if (f.on && room != f.room) f.on = false;
  if (shown && !f.on) { f.on = true; f.hit = false; f.room = room; f.players = players; f.health = health; f.gone = 0; }
  if (!f.on) return;
  if (health < f.health) f.hit = true;
  f.health = health;
  if (shown) { f.gone = 0; f.left = gBossBar.shown ? gBossBar.left : gOwnBossBar.left; if (players < f.players) f.players = players; return; }
  if (++f.gone < 60) return;            // another form may follow
  f.on = false;
  uint8_t flags = gb->wram[0][(W8(wActiveGroup) & 1 ? 0xa00 : 0x900) | W8(wActiveRoom)];
  if (f.hit || W8(wActiveGroup) < 4 || !(flags & 0x80)) return;                 // the mark of a boss beaten here
  feat_reach(f.players >= 3 ? FEAT_TRIO_CLEAN : f.players == 1 && !coop_anyone() ? FEAT_BOSS_CLEAN : -1);
}

void feats_frame(GB *gb, int end) {
  static unsigned n;
  const Stats *s = stats();
  const RandoRun *run = rando_run();
  bool rush = rush_on(), mixed = rando_on() && !rush;
  if (!threads_parked(gb) || !loadout_file_running(gb)) return;
  fights(gb);
  if (n++ % 60 == 0) {
    if (finale_won(false) && !rush) feat_reach(FEAT_VERAN);
    if (finale_won(true) && !rush) feat_reach(FEAT_ONOX);
    if (mixed) {
      int found, all, found2, all2;
      rando_checks(false, &found, &all);
      rando_checks(true, &found2, &all2);
      found += found2;
      all += all2;
      if (found) feat_reach(FEAT_FIRST_FIND);
      if (found >= 100) feat_reach(FEAT_HUNDRED);
      if (all && found == all) feat_reach(FEAT_ALL_CHECKS);
      for (int g = 0; g < 2; g++) if (rando_trades(g) == 0xfff) feat_reach(FEAT_TRADES);
    }
    int rings = 0;
    for (int i = 0; i < 8; i++) for (uint8_t b = mem_rd(gb, (uint16_t)(wRingsObtained + i)); b; b &= (uint8_t)(b - 1)) rings++;
    if (rings >= 20) feat_reach(FEAT_RINGS);
    if (s->chaos >= 10) feat_reach(FEAT_CHAOS);
    if (s->trips >= 20) feat_reach(FEAT_TRAVEL);
    if (rando_on() && run->mode == RANDO_RIVALS && race_state() == RACE_DONE) {
      RaceResult r[NET_PLAYERS];
      if (race_results(r) > 1 && r[0].player == run->player) feat_reach(FEAT_RACE);
    }
  }
  if (end != STATS_TRUE) return;
  if (rush) {
    feat_reach(FEAT_RUSH);
    if (!s->deaths) feat_reach(FEAT_RUSH_CLEAN);
    return;
  }
  feat_reach(FEAT_GANON);
  int hero = hero_chosen();
  if (hero >= HERO_SHADOW && hero <= HERO_TWINROVA) feat_reach(FEAT_REVERSE);
  if (s->rules & RULE_HEARTS && s->players > 1) feat_reach(FEAT_HEARTS);
  if (!mixed) return;
  if (!(run->options & RANDO_SWORD)) feat_reach(FEAT_NO_SWORD);
  if (!s->deaths) feat_reach(FEAT_NO_DEATH);
  if (s->rules & RULE_HERO) feat_reach(FEAT_HERO);
  if (run->mode == RANDO_MULTI) feat_reach(FEAT_MULTI);
  if (!strncmp(run->seed, "DAILY-", 6)) feat_reach(FEAT_DAILY);
}
