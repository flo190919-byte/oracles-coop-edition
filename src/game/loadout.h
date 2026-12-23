#pragma once
// What Link carries between Ages and Seasons when the app switches worlds: hearts, rupees, the
// items both games have, and rings. Both games keep these in the same block of RAM but at different
// addresses, so they go through a Loadout, read and written by the RAM names of the game that is
// active (hooks_activate). Story, dungeon keys, essences, trade items, the flute and each game's own
// items (harp, rod of seasons, ...) are never in it.
#include <stdbool.h>
#include <stdint.h>

struct GB;

#define LOADOUT_ITEMS 0x20      // treasure ids below this are the inventory items
typedef struct {
  uint8_t health, max_health, heart_pieces;       // health in quarter hearts
  uint8_t rupees[2];                              // BCD, low byte first
  uint32_t items;                                 // bit n: inventory item n, shared items only
  uint8_t seed_types;                             // bit n: seed type n (ember first) was found
  bool ring_box, ring_seen, flippers, potion, gasha;
  uint8_t shield, sword, boomerang, bracelet, feather, satchel;       // levels; 0: this game has none
  uint8_t bombs, max_bombs, bombchus, seeds[5], gasha_seeds, satchel_seed;
  uint8_t hand_b, hand_a;
  uint8_t rings[8], ring_box_level, ring_box_contents[5], active_ring, rings_appraised;
} Loadout;

// A save file is being played (not the intro, title or file select). Call it with threads parked.
bool loadout_file_running(struct GB *gb);
// Link can leave this world: playing normally and alive.
bool loadout_can_take(struct GB *gb);
// The active game can be given a loadout: as above, with no menu, text or screen scroll going on.
bool loadout_can_give(struct GB *gb);
void loadout_take(struct GB *gb, Loadout *l);
// Current health, rupees and ammo become the loadout's. Everything that is owned (items, levels,
// heart containers, rings) is added to what this world already has and never taken away.
void loadout_give(struct GB *gb, const Loadout *l);
// Puts an inventory item (treasure id below LOADOUT_ITEMS) in the first free place, unless Link has it
// already. False when there is no place.
bool loadout_put_item(struct GB *gb, uint8_t item);
