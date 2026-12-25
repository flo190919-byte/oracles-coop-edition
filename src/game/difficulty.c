#include "game/difficulty.h"
#include "game/game.h"
#include "game/rules.h"
#include "game/rush.h"

Difficulty gDifficulty = {1, false, true, true, 0};

void difficulty_set(int damage, bool fast, bool shared_bosses, bool boss_bar, int rules) {
  gDifficulty.damage = (uint8_t)(damage < 1 ? 1 : damage > DAMAGE_MAX ? DAMAGE_MAX : damage);
  gDifficulty.fast = fast;
  gDifficulty.shared_bosses = shared_bosses;
  gDifficulty.boss_bar = boss_bar;
  gDifficulty.rules = (uint8_t)(rules & RULES_ALL);
}

uint8_t difficulty_damage(uint8_t add) {
  int hit = -(int8_t)add;               // in eighths of a heart
  int times = gDifficulty.damage * (gDifficulty.rules & RULE_HERO ? 2 : 1);
  if (hit <= 0) return add;
  hit = rush_taken_damage(hit) * times;
  return (uint8_t)-(hit > 126 ? 126 : hit);
}

bool difficulty_extra_frame(GB *gb) {
  static unsigned n;
  if (!gDifficulty.fast) return false;
  enum { CUTSCENE_INGAME = 1 };
  if (mem_rd(gb, wThreadStateBuffer + 0x0f) != CUTSCENE_INGAME || W8(wDisabledObjects) || W8(wMenuDisabled) || W8(wLinkDeathTrigger)) return false;
  // not while something is still being put together: its parts look for each other
  for (int i = 0; i < 16; i++) { const uint8_t *o = &gb->wram[1][i << 8 | 0x80]; if (o[0] && !o[4]) return false; }
  n++;
  return n % 9 & 1;                   // 1, 3, 5, 7: no even rhythm, which would hit only every other wFrameCounter
}

bool difficulty_hurries(const uint8_t *o) {
  return o[0] && o[4] >= 8;             // on its own feet: the states before are being set up, carried, hooked, blown away
}
