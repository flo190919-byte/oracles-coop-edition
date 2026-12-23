#include "game/loadout.h"
#include "game/game.h"
#include "game/gen.h"
#include "hooks/hooks.h"
#include <string.h>

// Treasure ids (the same in both games for everything named here)
enum {
  T_SHIELD = 0x01, T_BOMBS = 0x03, T_SWORD = 0x05, T_BOOMERANG = 0x06, T_BIGGORON = 0x0c, T_BOMBCHUS = 0x0d,
  T_SHOVEL = 0x15, T_BRACELET = 0x16, T_FEATHER = 0x17, T_SATCHEL = 0x19, T_FOOLS_ORE = 0x1e,
  T_EMBER = 0x20, T_RING_BOX = 0x2c, T_RING = 0x2d, T_FLIPPERS = 0x2e, T_POTION = 0x2f, T_GASHA = 0x34,
};
// Items that work in both games. The others have no use, icon or level in the other one.
#define SHARED (1u << T_SHIELD | 1u << T_BOMBS | 1u << T_SWORD | 1u << T_BOOMERANG | 1u << T_BIGGORON | 1u << T_BOMBCHUS | \
                1u << T_SHOVEL | 1u << T_BRACELET | 1u << T_FEATHER | 1u << T_SATCHEL)
#define STORAGE 0x10
#define MAX_HEALTH (16 * 4)     // the status bar draws two rows of at most 8 hearts
#define SCROLL_NORMAL 0x01

static bool owned(GB *gb, unsigned t) { return mem_rd(gb, (uint16_t)(wObtainedTreasureFlags + t / 8)) >> (t % 8) & 1; }
static void own(GB *gb, unsigned t, bool yes) {
  uint16_t at = (uint16_t)(wObtainedTreasureFlags + t / 8);
  uint8_t bit = (uint8_t)(1u << (t % 8)), v = mem_rd(gb, at);
  mem_wr(gb, at, yes ? v | bit : v & (uint8_t)~bit);
}
static void raise_to(GB *gb, uint16_t at, uint8_t v) { if (mem_rd(gb, at) < v) mem_wr(gb, at, v); }

bool loadout_file_running(GB *gb) {
  for (int t = 0; t < 4; t++) {
    uint16_t slot = (uint16_t)(wThreadStateBuffer + t * 8);
    if (mem_rd(gb, slot) != 1) continue;
    uint16_t sp = (uint16_t)(mem_rd(gb, slot + 2) | mem_rd(gb, slot + 3) << 8);
    uint16_t ret = (uint16_t)(mem_rd(gb, sp + 6) | mem_rd(gb, sp + 7) << 8);
    if (hook_is(gb, ret, mainThreadStart__nextFrame_hook)) return true;
  }
  return false;
}

bool loadout_can_take(GB *gb) {
  // wGameState 2: a room is loaded; wCutsceneIndex 1: normal play
  return loadout_file_running(gb) && mem_rd(gb, wThreadStateBuffer + 14) == 2 && mem_rd(gb, wThreadStateBuffer + 15) == 1 &&
         W8(wLinkHealth) && !(W8(wLinkHealth) & 0x80) && !W8(wLinkDeathTrigger) && !W8(wGameOverScreenTrigger);
}

bool loadout_can_give(GB *gb) {
  return loadout_can_take(gb) && !W8(wOpenedMenuType) && !W8(wTextIsActive) && (W8(wScrollMode) & 0x0f) == SCROLL_NORMAL;
}

void loadout_take(GB *gb, Loadout *l) {
  memset(l, 0, sizeof *l);
  l->health = W8(wLinkHealth);
  l->max_health = W8(wLinkMaxHealth);
  l->heart_pieces = W8(wNumHeartPieces);
  for (int i = 0; i < 2; i++) l->rupees[i] = mem_rd(gb, (uint16_t)(wNumRupees + i));
  for (unsigned t = 1; t < LOADOUT_ITEMS; t++)
    if ((SHARED >> t & 1) && owned(gb, t)) l->items |= 1u << t;
  for (int i = 0; i < 5; i++) {
    if (owned(gb, T_EMBER + i)) l->seed_types |= (uint8_t)(1u << i);
    l->seeds[i] = mem_rd(gb, (uint16_t)(wNumEmberSeeds + i));
  }
  l->ring_box = owned(gb, T_RING_BOX);
  l->ring_seen = owned(gb, T_RING);
  l->flippers = owned(gb, T_FLIPPERS);
  l->potion = owned(gb, T_POTION);
  l->gasha = owned(gb, T_GASHA);
  l->shield = W8(wShieldLevel);
  l->sword = W8(wSwordLevel);
  l->satchel = W8(wSeedSatchelLevel);
  if (game_seasons) {
    l->boomerang = W8(wBoomerangLevel);
    l->feather = W8(wFeatherLevel);
  } else l->bracelet = W8(wBraceletLevel);
  l->bombs = W8(wNumBombs);
  l->max_bombs = W8(wMaxBombs);
  l->bombchus = W8(wNumBombchus);
  l->gasha_seeds = W8(wNumGashaSeeds);
  l->satchel_seed = W8(wSatchelSelectedSeeds);
  l->hand_b = W8(wInventoryB);
  l->hand_a = W8(wInventoryA);
  for (int i = 0; i < 8; i++) l->rings[i] = mem_rd(gb, (uint16_t)(wRingsObtained + i));
  l->ring_box_level = W8(wRingBoxLevel);
  for (int i = 0; i < 5; i++) l->ring_box_contents[i] = mem_rd(gb, (uint16_t)(wRingBoxContents + i));
  l->active_ring = W8(wActiveRing);
  l->rings_appraised = W8(wNumRingsAppraised);
}

// Where an item is: B, A, or its place in the storage; 0 when it is nowhere. An empty place is item 0.
static uint16_t find_item(GB *gb, uint8_t item) {
  if (item && W8(wInventoryB) == item) return wInventoryB;
  if (item && W8(wInventoryA) == item) return wInventoryA;
  for (int i = 0; i < STORAGE; i++)
    if (mem_rd(gb, (uint16_t)(wInventoryStorage + i)) == item) return (uint16_t)(wInventoryStorage + i);
  return 0;
}

bool loadout_put_item(GB *gb, uint8_t item) {
  if (find_item(gb, item)) return true;
  uint16_t at = find_item(gb, 0);
  if (!at && item != T_BIGGORON) at = !W8(wInventoryB) ? wInventoryB : !W8(wInventoryA) ? wInventoryA : 0;
  if (!at) return false;
  mem_wr(gb, at, item);
  return true;
}

// Hold in this hand what Link held in it, when it exists here; what was there goes in its place.
static void hold(GB *gb, uint16_t hand, uint8_t item) {
  if (!item || item >= LOADOUT_ITEMS || !(SHARED >> item & 1)) return;
  uint16_t at = find_item(gb, item);
  if (!at || at == hand) return;
  mem_wr(gb, at, mem_rd(gb, hand));
  mem_wr(gb, hand, item);
}

void loadout_give(GB *gb, const Loadout *l) {
  // hearts: whichever world is further along (containers first, then pieces)
  uint8_t max = W8(wLinkMaxHealth), top = l->max_health > MAX_HEALTH ? MAX_HEALTH : l->max_health;
  if (top > max) { max = top; W8(wNumHeartPieces) = l->heart_pieces; }
  else if (top == max) raise_to(gb, wNumHeartPieces, l->heart_pieces);
  W8(wLinkMaxHealth) = max;
  W8(wLinkHealth) = W8(wDisplayedHearts) = l->health > max ? max : l->health;
  for (int i = 0; i < 2; i++) mem_wr(gb, (uint16_t)(wNumRupees + i), l->rupees[i]);
  // Seasons counts ore chunks in the same display while Link is in Subrosia
  if (!game_seasons || W8(wDisplayedMoneyAddress) == (uint8_t)wNumRupees)
    for (int i = 0; i < 2; i++) mem_wr(gb, (uint16_t)(wDisplayedRupees + i), l->rupees[i]);

  uint32_t items = l->items;
  // the Strange Brothers hold the feather while Link has Fool's Ore: it comes back through them
  if (game_seasons && owned(gb, T_FOOLS_ORE)) items &= ~(1u << T_FEATHER);
  for (unsigned t = 1; t < LOADOUT_ITEMS; t++)
    if ((items >> t & 1) && loadout_put_item(gb, (uint8_t)t)) own(gb, t, true);

  if (items >> T_SHIELD & 1) raise_to(gb, wShieldLevel, l->shield);
  if (items >> T_SWORD & 1) raise_to(gb, wSwordLevel, l->sword);
  if (game_seasons) {                   // Ages has one boomerang and one feather, without a level
    if (items >> T_BOOMERANG & 1) raise_to(gb, wBoomerangLevel, l->boomerang ? l->boomerang : 1);
    if (items >> T_FEATHER & 1) raise_to(gb, wFeatherLevel, l->feather ? l->feather : 1);
  } else if (items >> T_BRACELET & 1) raise_to(gb, wBraceletLevel, l->bracelet ? l->bracelet : 1);
  if (items >> T_BOMBS & 1) {
    raise_to(gb, wMaxBombs, l->max_bombs);
    W8(wNumBombs) = l->bombs;
  }
  if (items >> T_BOMBCHUS & 1) W8(wNumBombchus) = l->bombchus;
  if (items >> T_SATCHEL & 1) {
    raise_to(gb, wSeedSatchelLevel, l->satchel);
    for (int i = 0; i < 5; i++)
      if (l->seed_types >> i & 1) {
        own(gb, T_EMBER + i, true);
        mem_wr(gb, (uint16_t)(wNumEmberSeeds + i), l->seeds[i]);
      }
    if (l->satchel_seed < 5 && (l->seed_types >> l->satchel_seed & 1)) W8(wSatchelSelectedSeeds) = l->satchel_seed;
  }
  if (l->flippers) own(gb, T_FLIPPERS, true);
  own(gb, T_POTION, l->potion);         // used up, so it is where Link is
  if (l->gasha) own(gb, T_GASHA, true);
  if (owned(gb, T_GASHA)) W8(wNumGashaSeeds) = l->gasha ? l->gasha_seeds : 0;

  // Biggoron's Sword fills both hands: with it in either world, each keeps what it has in hand
  if (l->hand_b != T_BIGGORON && l->hand_a != T_BIGGORON && W8(wInventoryB) != T_BIGGORON && W8(wInventoryA) != T_BIGGORON) {
    hold(gb, wInventoryB, l->hand_b);
    hold(gb, wInventoryA, l->hand_a);
  }

  for (int i = 0; i < 8; i++) {
    uint16_t at = (uint16_t)(wRingsObtained + i);
    mem_wr(gb, at, mem_rd(gb, at) | l->rings[i]);
  }
  if (l->ring_seen) own(gb, T_RING, true);
  raise_to(gb, wNumRingsAppraised, l->rings_appraised);
  if (l->ring_box) {
    own(gb, T_RING_BOX, true);
    raise_to(gb, wRingBoxLevel, l->ring_box_level);
    for (int i = 0; i < 5; i++) mem_wr(gb, (uint16_t)(wRingBoxContents + i), l->ring_box_contents[i]);
    W8(wActiveRing) = l->active_ring;
  }
  W8(wStatusBarNeedsRefresh) = 0xff;
}
