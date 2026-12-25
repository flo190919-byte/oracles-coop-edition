#include "game/rings.h"
#include "game/game.h"
#include "game/loadout.h"

static int rupees(GB *gb) { uint8_t lo = mem_rd(gb, wNumRupees), hi = mem_rd(gb, (uint16_t)(wNumRupees + 1)); return (lo & 15) + (lo >> 4) * 10 + (hi & 15) * 100; }
static void set_rupees(GB *gb, int n) {
  if (n > 999) n = 999;
  mem_wr(gb, wNumRupees, (uint8_t)(n / 10 % 10 << 4 | n % 10));
  mem_wr(gb, (uint16_t)(wNumRupees + 1), (uint8_t)(n / 100));
  W8(wStatusBarNeedsRefresh) = 0xff;
}
static uint8_t *unseen(GB *gb) { return &gb->wram[0][wUnappraisedRings & 0xfff]; }
static bool waits(uint8_t v) { return v != RING_NONE && v & 0x40; }              // the game marks those nobody has looked at
static uint8_t box_at(GB *gb, int i) { return mem_rd(gb, (uint16_t)(wRingBoxContents + i)); }

static bool can(GB *gb) { return gb && threads_parked(gb) && loadout_can_take(gb) && !W8(wOpenedMenuType); }

Rings rings_look(GB *gb) {
  static const uint8_t room[] = {0, 1, 3, 5};
  Rings r = {.worn = RING_NONE};
  for (int i = 0; i < RING_BOX; i++) r.box[i] = RING_NONE;
  if (!gb || !loadout_file_running(gb)) return r;
  r.ready = can(gb);
  r.slots = room[W8(wRingBoxLevel) > 3 ? 3 : W8(wRingBoxLevel)];
  for (int i = 0; i < r.slots; i++) r.box[i] = box_at(gb, i) < RINGS_ALL ? box_at(gb, i) : RING_NONE;
  r.worn = W8(wActiveRing) < RINGS_ALL ? W8(wActiveRing) : RING_NONE;
  for (int i = 0; i < 8; i++) r.owned |= (uint64_t)mem_rd(gb, (uint16_t)(wRingsObtained + i)) << i * 8;
  for (int i = 0; i < RINGS_ALL; i++) r.waiting += waits(unseen(gb)[i]);
  r.rupees = rupees(gb);
  return r;
}

bool rings_appraise(GB *gb, int *ring, bool *twice) {
  Rings r = rings_look(gb);
  if (!r.ready || !r.waiting || r.rupees < RING_PRICE) return false;
  uint8_t *list = unseen(gb);
  int at = 0, n = 0;
  while (!waits(list[at])) at++;
  *ring = list[at] & (RINGS_ALL - 1);
  *twice = r.owned >> *ring & 1;
  list[at] = RING_NONE;
  for (int i = 0; i < RINGS_ALL; i++) if (list[i] != RING_NONE) { uint8_t v = list[i]; list[i] = RING_NONE; list[n++] = v; }    // no gaps, as the game keeps it
  W8(wNumUnappraisedRingsBcd) = (uint8_t)(n / 10 << 4 | n % 10);
  uint16_t owned = (uint16_t)(wRingsObtained + *ring / 8);
  mem_wr(gb, owned, (uint8_t)(mem_rd(gb, owned) | 1u << *ring % 8));
  if (W8(wNumRingsAppraised) < 99) W8(wNumRingsAppraised)++;    // the hundredth is a scene at Vasu's
  set_rupees(gb, r.rupees - RING_PRICE + (*twice ? RING_BACK : 0));
  return true;
}

bool rings_pack(GB *gb, int ring) {
  Rings r = rings_look(gb);
  if (!r.ready || !r.slots || ring < 0 || ring >= RINGS_ALL || !(r.owned >> ring & 1)) return false;
  int free = -1;
  for (int i = r.slots - 1; i >= 0; i--) {
    if (r.box[i] == ring) {
      mem_wr(gb, (uint16_t)(wRingBoxContents + i), RING_NONE);
      if (r.worn == ring) W8(wActiveRing) = RING_NONE;
      return true;
    }
    if (r.box[i] == RING_NONE) free = i;
  }
  if (free < 0) return false;
  mem_wr(gb, (uint16_t)(wRingBoxContents + free), (uint8_t)ring);
  return true;
}

void rings_wear(GB *gb, int slot) {
  Rings r = rings_look(gb);
  if (!r.ready || slot < 0 || slot >= r.slots || r.box[slot] == RING_NONE) return;
  W8(wActiveRing) = r.worn == r.box[slot] ? RING_NONE : r.box[slot];
}
