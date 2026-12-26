#include "game/finale.h"
#include "game/game.h"
#include "game/loadout.h"
#include <stdio.h>
#include <string.h>

enum { CUTSCENE_BLACK_TOWER_ESCAPE = 9, CUTSCENE_DIN_CRYSTAL_DESCENDING = 9 };          // what follows the last blow
enum { BLACK_TOWER = 0x0f, BLACK_TOWER_TOP = 0xe7, VERANS_FIRST = 0xd0, VERANS_ROOM = 0xd4, ONOX_CASTLE = 9 };
static struct { char path[1300]; uint8_t won; const char *news[2]; } fin;          // news: in English and in German

void finale_load(const char *path) {
  fin.won = 0;
  fin.news[0] = fin.news[1] = NULL;
  snprintf(fin.path, sizeof fin.path, "%s", path);
  FILE *f = fopen(path, "r");
  char word[16];
  while (f && fscanf(f, "%15s", word) == 1) fin.won |= !strcmp(word, "ages") ? 1 : !strcmp(word, "seasons") ? 2 : 0;
  if (f) fclose(f);
}

bool finale_won(bool seasons) { return fin.won >> seasons & 1; }

static bool note(bool seasons) {
  if (finale_won(seasons)) return false;
  fin.won |= (uint8_t)(1 << seasons);
  FILE *f = fin.path[0] ? fopen(fin.path, "w") : NULL;
  if (f) {
    fprintf(f, "%s%s\n", fin.won & 1 ? "ages " : "", fin.won & 2 ? "seasons" : "");
    fclose(f);
  } else fprintf(stderr, "could not write %s\n", fin.path);
  return true;
}
void finale_won_now(bool seasons) {
  if (!note(seasons)) return;
  if (!finale_won(!seasons)) {
    fin.news[0] = seasons ? "Onox is beaten: in Ages the true finale now follows Veran" : "Veran is beaten: in Seasons the true finale now follows Onox";
    fin.news[1] = seasons ? "Onox ist besiegt: In Ages wartet nach Veran jetzt das wahre Finale" : "Veran ist besiegt: In Seasons wartet nach Onox jetzt das wahre Finale";
  }
  fprintf(stderr, "finale: %s beaten\n", seasons ? "Onox" : "Veran");
}

// The top of the Black Tower, and what comes after it, which belongs to no dungeon.
static bool last_rooms_of_ages(GB *gb) {
  uint8_t room = W8(wActiveRoom);
  if (W8(wActiveGroup) != 4) return false;
  return W8(wDungeonIndex) == BLACK_TOWER ? room >= BLACK_TOWER_TOP : room >= VERANS_FIRST && room <= VERANS_ROOM;
}

bool finale_frame(GB *gb) {
  if (!threads_parked(gb) || !loadout_file_running(gb)) return false;
  bool here = game_seasons, news = false;
  uint8_t scene = mem_rd(gb, wThreadStateBuffer + 15), finished = here ? 0x28 : 0x14;   // GLOBALFLAG_FINISHEDGAME: from before we kept count
  bool in_game = mem_rd(gb, wThreadStateBuffer + 14) == 2;
  if ((in_game && scene == (here ? CUTSCENE_DIN_CRYSTAL_DESCENDING : CUTSCENE_BLACK_TOWER_ESCAPE)) || mem_rd(gb, (uint16_t)(wGlobalFlags + finished / 8)) >> finished % 8 & 1) {
    news = !finale_won(here);
    if (news) finale_won_now(here);
  }
  if (in_game && finale_won(!here) && !W8(wIsLinkedGame) &&
      (here ? W8(wDungeonIndex) == ONOX_CASTLE : last_rooms_of_ages(gb)) && scene == 1) {
    W8(wIsLinkedGame) = 1;
    W8(wFileIsLinkedGame) |= 1;
    fin.news[0] = here ? "Veran is beaten already: the true finale follows Onox" : "Onox is beaten already: the true finale follows Veran";
    fin.news[1] = here ? "Veran ist schon besiegt: Nach Onox folgt das wahre Finale" : "Onox ist schon besiegt: Nach Veran folgt das wahre Finale";
    fprintf(stderr, "finale: this is a linked game now\n");
  }
  return news;
}

const char *finale_message(bool german) {
  const char *s = fin.news[german];
  fin.news[0] = fin.news[1] = NULL;
  return s;
}
