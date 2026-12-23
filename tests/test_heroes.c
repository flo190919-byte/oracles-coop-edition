// Who the player goes about as (src/game/heroes.c): the choice, what is kept, and that he fits whatever Link's picture is.
#include "../src/game/heroes.c"
#include <assert.h>

#define KEPT "test-heroes.txt"

static void figure(int hero, int top, int bottom, int left, int right) {
  looks[hero].there = true;
  for (int d = 0; d < 4; d++) for (int s = 0; s < 2; s++) for (int y = top; y <= bottom; y++) for (int x = left; x <= right; x++) looks[hero].px[d][s][y][x] = 5;
}
static uint8_t px[HERO_ROOM][HERO_ROOM];
static Extent worn(int hero, int id, int frame, int top, int bottom, bool flashes) {
  Extent e;
  memset(px, 0, sizeof px);
  for (int y = top; y <= bottom; y++) for (int x = 40; x < 56; x++) px[y][x] = flashes ? 5 << 2 | 1 : 1;
  hero_wear(hero, (uint8_t)id, (uint8_t)frame, 2, flashes, px);
  assert(extent(px[0], HERO_ROOM, &e));
  return e;
}

int main(void) {
  remove(KEPT);
  heroes_load(KEPT);
  figure(HERO_LINK, 16, 31, 16, 31);
  figure(HERO_NAYRU, 16, 31, 16, 31);
  figure(HERO_ONOX, 0, 47, 0, 47);
  for (int k = 0; k < 8; k++) shrink(&shrinks[0], looks[HERO_ONOX].px[k / 2][k % 2]);
  figure(HERO_VERAN, 10, 31, 12, 35);
  assert(hero_chosen() == HERO_LINK && hero_open(HERO_IMPA) && !hero_open(HERO_SHADOW) && !hero_open(HERO_TWINROVA) && !hero_open(-1) && !hero_open(HEROES));
  hero_choose(HERO_VERAN);              // locked
  assert(hero_chosen() == HERO_LINK);
  hero_choose(HERO_NAYRU);
  heroes_won(false);
  assert(hero_news() == HERO_SHADOW && hero_news() == HERO_VERAN && hero_news() == -1 && hero_open(HERO_SHADOW) && !hero_open(HERO_ONOX));
  heroes_won(false);
  assert(hero_news() == -1);            // told once
  heroes_load(KEPT);
  assert(hero_chosen() == HERO_NAYRU && hero_open(HERO_VERAN) && !hero_open(HERO_ONOX) && !hero_open(HERO_TWINROVA));
  hero_choose(HERO_VERAN);
  assert(hero_chosen() == HERO_VERAN);
  // files of 1.4.1, which had one more before Twinrova
  figure(HERO_TWINROVA, 16, 31, 16, 31);
  static const struct { const char *kept; int chosen; bool twinrova; } old[] = {{"10 1984", HERO_TWINROVA, true}, {"9 1984", HERO_LINK, true}, {"7 192", HERO_VERAN, false}, {"9 960", HERO_TWINROVA, true}, {"99 192", HERO_LINK, false}};
  for (int i = 0; i < 5; i++) {
    FILE *f = fopen(KEPT, "w");
    fputs(old[i].kept, f);
    fclose(f);
    heroes_load(KEPT);
    assert(hero_chosen() == old[i].chosen && hero_open(HERO_TWINROVA) == old[i].twinrova && hero_open(HERO_VERAN));
  }
  hero_choose(HERO_VERAN);
  looks[HERO_VERAN].there = false;      // his ROM is gone
  assert(hero_chosen() == HERO_LINK);

  Extent e = worn(HERO_NAYRU, 0, WALK, 40, 55, false);
  assert(e.top == 40 && e.bottom == 55 && e.left == 40 && e.right == 55 && px[50][50] == 5);
  e = worn(HERO_ONOX, 0, WALK, 40, 55, false);
  assert(e.bottom == 55 && e.top == 40 && e.left == 40 && e.right == 55);       // as big as Link, on his feet
  e = worn(HERO_NAYRU, 0, WALK, 44, 51, false);
  assert(e.bottom == 51 && e.bottom - e.top == 7);                              // in the water
  e = worn(HERO_ONOX, 0, 0x09, 45, 50, false);
  assert(e.bottom - e.top < 17);                                                // down a hole
  worn(HERO_NAYRU, 0, WALK, 40, 55, true);
  assert(px[50][50] >> 2 == 5);                                                 // hurt
  for (int h = 1; h < HEROES; h++) for (int id = 0; id < 10; id++) for (int f = 0; f < 256; f++) worn(h, id, f, f % 90, f % 90 + f % 6, f & 1);
  remove(KEPT);
  puts("ok heroes");
  return 0;
}
