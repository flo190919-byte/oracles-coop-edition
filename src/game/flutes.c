#include "game/flutes.h"
#include "game/coop_world.h"
#include "game/game.h"
#include "game/loadout.h"
#include <stdio.h>
#include <string.h>

enum { T_FLUTE = 0x0e, RICKY = 0x0b, DIMITRI = 0x0c, MOOSH = 0x0d };
enum { CAN_BUY_FLUTE = 0x1d, GOT_FLUTE = 0x23 };                // global flags of Ages
enum { SCRIPTS = 0x71, GHINIS = 0x73, SPAWNER = 0x67 };         // interactions of Ages
enum { NO_SHOP_FLUTE = 0x20, NOT_IN_SWAMP = 0x20, DONE = 0xe0 };                // in the animals' states: bit 7 follows Link, 6 has left, 5 was helped

static struct { int owned; bool on; } F_;
static char message[96];

const char *flutes_message(void) {
  static char out[sizeof message];
  if (!message[0]) return NULL;
  memcpy(out, message, sizeof out);
  message[0] = 0;
  return out;
}
void flutes_stop(void) { memset(&F_, 0, sizeof F_); message[0] = 0; }

const Picture *flutes_picture(int animal) {
  static Picture out[3];
  static const uint8_t palette[3] = {3, 2, 1};                  // as the games colour them over Link's head
  const Picture *p = picture_of(true, 0x23);
  if (!p) p = picture_of(false, 0x23);
  if (!p || animal < RICKY || animal > MOOSH) return NULL;
  Picture *q = &out[animal - RICKY];
  *q = *p;
  q->palette = palette[animal - RICKY];
  return q;
}

static void flag(GB *gb, int n, bool on) {
  uint8_t *p = &gb->wram[0][(wGlobalFlags & 0xfff) + n / 8], bit = (uint8_t)(1u << n % 8);
  *p = on ? *p | bit : *p & (uint8_t)~bit;
}
static bool flute(GB *gb) { return mem_rd(gb, wObtainedTreasureFlags + T_FLUTE / 8) >> (T_FLUTE % 8) & 1; }

static void choose(GB *gb, int animal) {
  W8(wAnimalCompanion) = (uint8_t)animal;
  W8(wFluteIcon) = (uint8_t)(animal - RICKY + 1);
  W8(wStatusBarNeedsRefresh) |= 1;
}

static void take_flute(GB *gb) {        // one the game gave by itself
  gb->wram[0][(wObtainedTreasureFlags & 0xfff) + T_FLUTE / 8] &= (uint8_t)~(1u << T_FLUTE % 8);
  uint8_t *items = &gb->wram[0][wInventoryB & 0xfff];           // B, A and the bag
  for (int i = 0; i < 18; i++) if (items[i] == T_FLUTE) items[i] = 0;
  W8(wStatusBarNeedsRefresh) |= 1;
}

// In Ages three animals are met before the first flute can be had: they carry Link over the graveyard's holes, off Crescent Island and up the shore's cliff.
// Those scenes count on nobody else being there. While one is still to come, no flute is heard in its room, and it does not begin while Link has
// another animal with him.
static void scenes(GB *gb) {
  static const struct { uint8_t room, animal; } rooms[] = {{0x6c, MOOSH}, {0x6a, RICKY}, {0xaa, DIMITRI}};
  if (game_seasons || W8(wActiveGroup)) return;
  for (int i = 0; i < 3; i++) {
    if (W8(wActiveRoom) != rooms[i].room || (&W8(wRickyState))[rooms[i].animal - RICKY] & 0x60) continue;
    W8(wInstrumentsDisabledCounter) = 4;
    const uint8_t *with = &gb->wram[1][w1Companion_enabled & 0xfff];
    if (!with[0] || with[1] < RICKY || with[1] > MOOSH || with[1] == rooms[i].animal) return;
    bool any = false;
    for (int k = 2; k < 16; k++) {
      uint8_t *o = &gb->wram[1][k << 8 | 0x40];
      if (!o[0] || (o[1] != SCRIPTS && o[1] != GHINIS && o[1] != SPAWNER)) continue;
      memset(o, 0, 0x40);
      any = true;
    }
    if (any) W8(wDisableScreenTransitions) = W8(wDiggingUpEnemiesForbidden) = W8(wDisabledObjects) = W8(wMenuDisabled) = 0;
  }
}

// Link's flutes mean that what came before them is over for that animal; but not while it is there, in the middle of it.
static void done(GB *gb, uint8_t *state, int animal, uint8_t bits) {
  const uint8_t *with = &gb->wram[1][w1Companion_enabled & 0xfff];
  if ((*state & bits) != bits && (!with[0] || with[1] != animal)) *state |= bits;
}

void flutes_frame(GB *gb, int owned) {
  F_.on = true;
  F_.owned = owned;
  uint8_t *ricky = &W8(wRickyState), *dimitri = &W8(wDimitriState), *moosh = &W8(wMooshState), animal = W8(wAnimalCompanion);
  if (game_seasons) {
    *ricky |= NO_SHOP_FLUTE;            // nor from the dance
    *moosh |= NOT_IN_SWAMP;
    if (owned & FLUTE_RICKY) done(gb, ricky, RICKY, DONE);
    if (owned & FLUTE_DIMITRI) done(gb, dimitri, DIMITRI, DONE);
  } else {
    flag(gb, CAN_BUY_FLUTE, false);     // and none from the shooting gallery
    flag(gb, GOT_FLUTE, true);          // nobody is lost in the woods, and the head carpenter lets Link help
    if (owned & FLUTE_RICKY) done(gb, ricky, RICKY, DONE);
    if (owned & FLUTE_DIMITRI) done(gb, dimitri, DIMITRI, DONE | 3);            // the Tokays have forgotten him
    if (owned & FLUTE_MOOSH) done(gb, moosh, MOOSH, DONE);
    scenes(gb);
  }
  if (!owned) {
    // Moosh is the one whose own scene in Seasons can be left out; without a flute it is only the ground that asks
    if (animal != MOOSH) W8(wAnimalCompanion) = MOOSH;
    W8(wFluteIcon) = 0;
    if (flute(gb)) take_flute(gb);
    return;
  }
  if (animal < RICKY || animal > MOOSH || !(owned >> (animal - RICKY) & 1)) animal = (uint8_t)(owned & 1 ? RICKY : owned & 2 ? DIMITRI : MOOSH);
  if (animal != W8(wAnimalCompanion) || W8(wFluteIcon) != animal - RICKY + 1) choose(gb, animal);
  if (!flute(gb)) { coop_world_give(gb, T_FLUTE, animal, 0xff); W8(wAnimalCompanion) = animal; }
}

// The rooms whose ground goes by the animal, and the caves among them.
static bool region(GB *gb, int room) {
  size_t at = (size_t)SYMBANK(roomPackData) * 0x4000 + ((SYM(roomPackData) + room) & 0x3fff);
  uint8_t pack = at < gb->rom_size ? gb->rom[at] : 0;
  return game_seasons ? pack == 0xff : (pack & 0x7f) == 0x7f;
}

static const char *const names[3] = {"Ricky", "Dimitri", "Moosh"};

bool flutes_menu(GB *gb) {
  if (!F_.on || !(W8(wKeysJustPressed) & JOY_SELECT) || W8(wInventorySubmenu)) return false;
  bool de = W8(wActiveLanguage) == 2;
  uint8_t under = mem_rd(gb, (uint16_t)(wInventoryStorage + (W8(wInventorySubmenu0CursorPos) & 15)));
  bool held = W8(wInventoryA) == T_FLUTE || W8(wInventoryB) == T_FLUTE;
  if (!F_.owned || (under != T_FLUTE && (under || !held))) return false;         // on to the next page
  W8(wKeysJustPressed) = 0;
  int now = W8(wAnimalCompanion) - RICKY, next = now;
  for (int k = 1; k < 3; k++) if (F_.owned >> (now + k) % 3 & 1) { next = (now + k) % 3; break; }
  const uint8_t *with = &gb->wram[1][w1Companion_enabled & 0xfff];
  bool there = with[0] && with[1] >= RICKY && with[1] <= MOOSH;
  if (next == now) snprintf(message, sizeof message, de ? "%s ist dein einziger Begleiter: finde erst eine weitere Flöte" : "%s is your only companion: find another flute first", names[now]);
  else if (there) snprintf(message, sizeof message, de ? "Erst weitergehen: Ein Begleiter ist noch hier" : "Move on first: a companion is still here");
  else if ((!W8(wActiveGroup) && region(gb, W8(wActiveRoom))) || (!W8(wMinimapGroup) && region(gb, W8(wMinimapRoom))))
    snprintf(message, sizeof message, de ? "In %s richtet sich der Weg nach dem Begleiter: Wechsle draußen" : "In %s the ground goes by the companion: change outside", game_seasons ? "Natzu" : de ? "Nuun" : "Nuun");
  else {
    choose(gb, RICKY + next);
    W8(wRememberedCompanionId) = 0;     // the one before does not wait anywhere
    W8(wDeathRespawnBuffer_rememberedCompanionId) = 0;
    if (under != T_FLUTE) snprintf(message, sizeof message, de ? "Begleiter: %s" : "Companion: %s", names[next]);        // else the line of text says it
  }
  return true;
}
