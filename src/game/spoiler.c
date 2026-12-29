#include "game/coop.h"
#include "game/difficulty.h"
#include "game/rando.h"
#include <stdio.h>
#include <string.h>

// The run's spoiler.txt, for reading: in German, as the app's own pages are; the places have the names the
// randomizer community gave them.

static const char *world(int w) { return w & 1 ? "Seasons" : "Ages"; }

static int letters(const char *s) {     // printf counts bytes
  int n = 0;
  for (; *s; s++) n += (*s & 0xc0) != 0x80;
  return n;
}
static void column(FILE *f, const char *s, int width) {
  fputs(s, f);
  int n = letters(s);
  do fputc(' ', f); while (++n < width);         // a long one gets its space, too
}
static void title(FILE *f, const char *s) {
  fprintf(f, "\n\n%s\n", s);
  for (int n = letters(s); n; n--) fputc('=', f);
  fputc('\n', f);
}

static void whose(FILE *f, int w, bool several) {
  if (several) fprintf(f, "%s, %s", coop_name(w / 2 + 1, true), world(w));
  else fprintf(f, "%s", world(w));
}

bool rando_spoiler(const char *path) {
  static const char *const modes[] = {"", "Singleplayer", "Koop (geteilter Fortschritt)", "Multiworld (jeder hat eigene Welten)", "Rennen gegeneinander", "Boss-Rush"};
  static const char *const options[] = {"Truhen & Oberwelt-Funde", "Dungeon-Schlüssel, Karten, Kompasse", "NPC-Geschenke, Läden, Minispiele", "Boss-Drops & Essenzen",
                                        "Start-Schwert", "Zufällige Ladenpreise", "Dungeon-Eingänge getauscht", "Endbosse getauscht", "Gasha-Nuss-Funde (Herzteil, Ringe)", "Normale Ladenwaren"};
  const RandoRun *run = rando_run();
  if (!rando_on() || run->options & RANDO_RACE) return false;            // nobody is to look anything up
  FILE *f = fopen(path, "w");
  if (!f) return false;
  bool several = run->mode == RANDO_MULTI;
  int worlds = several ? 2 * run->players : 2, n = rando_places();

  fprintf(f, "ORACLE OF AGES + SEASONS: SPOILER-LOG\n\nSeed         %s\nModus        %s\nStartwelt    Oracle of %s\nSpieler      %d\n", run->seed, modes[run->mode], run->start ? "Seasons" : "Ages", run->players);
  for (int p = 1; p <= run->players; p++) fprintf(f, "             %d: %s%s\n", p, coop_name(p, true), p == run->player && run->players > 1 ? " (dieser Computer)" : "");

  title(f, "EINSTELLUNGEN");
  for (int i = 0; i < 10; i++) { column(f, options[i], 40); fprintf(f, "%s\n", run->options >> i & 1 ? "An" : "Aus"); }

  column(f, "Tauschquest & freie Herzteile", 40);
  fprintf(f, "%s\n", run->options & RANDO_TRADES ? "An" : "Aus");
  bool together;
  int goal = rando_goal(&together);
  column(f, "Essenzen für das Finale", 40);
  fprintf(f, "%d %s%s\n", goal, together ? "von 16, aus beiden Welten zusammen" : "von 8 in jeder Welt", rando_goal_of(run->options) == GOAL_RANDOM ? " (vom Seed ausgelost)" : "");
  column(f, "Schaden, den Link nimmt", 40);
  fprintf(f, "%dx\n", gDifficulty.damage);
  column(f, "Gegner-Geschwindigkeit", 40);
  fprintf(f, "%s\n", gDifficulty.fast ? "Schnell" : "Normal");
  static const char *const rules[] = {"Hero-Mode", "Koop-Seelenband", "Chaos-Truhen", "Musik-Shuffle"};
  for (int i = 0; i < 4; i++) { column(f, rules[i], 40); fprintf(f, "%s\n", gDifficulty.rules >> i & 1 ? "An" : "Aus"); }

  title(f, "DUNGEON-EINGÄNGE");
  if (!(run->options & RANDO_ENTRANCES)) fprintf(f, "Nicht getauscht.\n");
  else for (int w = 0; w < worlds; w++) {
    if (several && !(w & 1)) fprintf(f, "%s%s:\n", w ? "\n" : "", coop_name(w / 2 + 1, true));
    for (int d = 1; d <= 8; d++) {
      int to = rando_behind(w, d);
      fprintf(f, "  Eingang %-7s D%d   führt in   %s D%d\n", world(w), d, world(to >> 4), to & 15);
    }
  }

  title(f, "ENDBOSSE");
  for (int w = 0; w < worlds; w++) {
    if (several && !(w & 1)) fprintf(f, "%s%s:\n", w ? "\n" : "", coop_name(w / 2 + 1, true));
    for (int d = 1; d <= 8; d++) fprintf(f, "  %-7s D%d   %s\n", world(w), d, rando_boss(w, d));
  }

  title(f, "LADENPREISE");
  bool any = false;
  for (int i = 0; i < n; i++) {
    RandoPlace p = rando_place(i);
    if (!p.price || !p.mixed) continue;
    any = true;
    char price[24], where[80];
    snprintf(price, sizeof price, "%d %s", p.price, p.market ? "Erz" : "Rubine");
    snprintf(where, sizeof where, "%s%s%s: %s", several ? coop_name(p.world / 2 + 1, true) : "", several ? ", " : "", world(p.world), p.where);
    fputs("  ", f);
    column(f, where, 52);
    column(f, price, 14);
    fprintf(f, "%s\n", p.item_de);
  }
  if (!any) fprintf(f, "Wie im Original.\n");

  title(f, "ALLE FUNDORTE");
  fprintf(f, "Ort, Gegenstand und für welche Welt er ist. Nicht Gemischtes liegt wie im Original und fehlt hier.\n");
  for (int w = 0; w < worlds; w++) for (int d = 0; d <= 8; d++) {
    bool first = true;
    for (int i = 0; i < n; i++) {
      RandoPlace p = rando_place(i);
      if (p.world != w || p.dungeon != d || !p.mixed) continue;
      if (first) {
        fputs("\n", f);
        whose(f, w, several);
        if (d) fprintf(f, ", Dungeon %d\n", d); else fprintf(f, ", Oberwelt\n");
      }
      first = false;
      fputs("  ", f);
      column(f, p.where, 36);
      column(f, p.item_de, 20);
      fputs("für ", f);
      whose(f, p.to_world, several);
      fputc('\n', f);
    }
  }

  title(f, "LÖSUNG SCHRITT FÜR SCHRITT");
  fprintf(f, "Jeder Schritt ist mit dem zu schaffen, was die Schritte davor gebracht haben. Aufgeführt ist, was\nweiterhilft; alles andere steht oben.\n");
  int last = 0;
  for (int i = 0; i < n; i++) { int s = rando_place(i).sphere; if (s > last) last = s; }
  for (int s = 1, step = 0; s <= last; s++) {
    bool first = true;
    for (int i = 0; i < n; i++) {
      RandoPlace p = rando_place(i);
      bool end = p.treasure == 0x40;    // the dungeon's essence lies there: it is done
      if (p.sphere != s || (!p.key && !end)) continue;
      if (first) fprintf(f, "\nSchritt %d\n", ++step);
      first = false;
      char where[90];
      snprintf(where, sizeof where, "%s%s%s: %s", several ? coop_name(p.world / 2 + 1, true) : "", several ? ", " : "", world(p.world), p.where);
      fputs("  ", f);
      column(f, where, 48);
      column(f, p.item_de, 20);
      if (p.to_world != p.world) { fputs("für ", f); whose(f, p.to_world, several); }
      if (end) fprintf(f, "%s[%s D%d geschafft, Boss: %s]", p.to_world != p.world ? "  " : "", world(p.world), p.dungeon, rando_boss(p.world, p.dungeon));
      fputc('\n', f);
    }
  }
  return fclose(f) == 0;
}
