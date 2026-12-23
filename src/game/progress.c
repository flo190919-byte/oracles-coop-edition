#include "game/progress.h"
#include <string.h>

// Where the two games keep it, from the start of the save data.
static const struct { uint16_t keys, boss_keys, compasses, maps, treasures, essences, flags; } where[2] = {
  {0x0c2, 0x0d2, 0x0d4, 0x0d6, 0x0ea, 0x10f, 0x120}, {0x0be, 0x0ca, 0x0cc, 0x0ce, 0x0e2, 0x10b, 0x11a}};
enum { NAME = PROGRESS_NAME - PROGRESS_FILE, INTRO_DONE = 0x0a, MERMAID_SUIT = 0x4a, ROOMS = 0x150 };

// the accented letters, as far as the app's own font has them
static const uint8_t game_letter[] = {0x82, 0x8c, 0x90, 0xa2, 0xac, 0xb0, 0x91}, utf8_letter[] = {0x84, 0x96, 0x9c, 0xa4, 0xb6, 0xbc, 0x9f};

void progress_letters(const char *name, uint8_t *letters, int n) {
  int k = 0;
  memset(letters, 0, (size_t)n);
  for (; *name && k < n; name++) {
    uint8_t c = (uint8_t)*name;
    if (c == 0xc3 && name[1]) {
      uint8_t d = (uint8_t)*++name;
      for (int j = 0; j < (int)sizeof utf8_letter; j++) if (utf8_letter[j] == d) letters[k++] = game_letter[j];
    } else if (c >= 0x20 && c < 0x7f) letters[k++] = c;
  }
}

void progress_name(const uint8_t *letters, int n, char *out, int size) {
  int k = 0;
  for (int i = 0; i < n && letters[i] && k + 3 < size; i++) {
    uint8_t c = letters[i];
    if (c >= 0x20 && c < 0x7f) { out[k++] = (char)c; continue; }
    int at = -1;
    for (int j = 0; j < (int)sizeof game_letter; j++) if (game_letter[j] == c) at = j;
    if (at < 0) { out[k++] = '?'; continue; }
    out[k++] = (char)0xc3;
    out[k++] = (char)utf8_letter[at];
  }
  while (k && out[k - 1] == ' ') k--;
  out[k] = 0;
}

Progress progress_read(bool seasons, const uint8_t *file) {
  Progress p = {0};
  int g = seasons;
  progress_name(file + NAME, 5, p.name, sizeof p.name);
  p.started = file[where[g].flags + INTRO_DONE / 8] >> (INTRO_DONE & 7) & 1;
  p.mermaid_suit = !seasons && file[where[g].treasures + MERMAID_SUIT / 8] >> (MERMAID_SUIT & 7) & 1;
  p.essences = file[where[g].essences];
  int count = seasons ? 12 : 16;
  memcpy(p.keys, file + where[g].keys, (size_t)count);
  p.boss_keys = (uint16_t)(file[where[g].boss_keys] | file[where[g].boss_keys + 1] << 8);
  p.maps = (uint16_t)(file[where[g].maps] | file[where[g].maps + 1] << 8);
  p.compasses = (uint16_t)(file[where[g].compasses] | file[where[g].compasses + 1] << 8);
  memcpy(p.treasures, file + where[g].treasures, sizeof p.treasures);
  p.shield = file[seasons ? 0x0f9 : 0x0ff];
  p.sword = file[seasons ? 0x0fc : 0x102];
  if (seasons) {
    p.seasons = file[0x100] & 15;
    p.boomerang = file[0x101];
    p.slingshot = file[0x103];
    p.feather = file[0x104];
  } else {
    p.hook = file[0x106];
    p.bracelet = file[0x108];
  }
  memcpy(p.rooms, file + ROOMS, sizeof p.rooms);
  return p;
}
