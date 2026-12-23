#include "game/rescue.h"
#include "game/game.h"
#include "game/loadout.h"
#include <string.h>

enum { INTRO_DONE = 0x0a, LINK_NORMAL = 1, LINK_OBJECT = 0xd0, FILE_SIZE = 0x550, FILES = 3, BLOCK = 0x5b0 };

static uint8_t town(void) { return game_seasons ? 0xe8 : 0x58; }

bool rescue_allowed(GB *gb) { return loadout_file_running(gb) && mem_rd(gb, wGlobalFlags + INTRO_DONE / 8) >> INTRO_DONE % 8 & 1; }

// Where the game goes on after a death or from the save file: group, room, season, facing, y, x
static void respawn_there(GB *gb) {
  const uint8_t at[] = {0, town(), 0, 2, 0x58, 0x58};
  memcpy(&gb->wram[0][wDeathRespawnBuffer_group & 0xfff], at, sizeof at);
}

bool rescue_now(GB *gb) {
  if (!threads_parked(gb) || !loadout_can_give(gb)) return false;
  W8(wUseSimulatedInput) = W8(wSimulatedInputValue) = 0;
  W8(wDisabledObjects) = W8(wMenuDisabled) = W8(wDisableLinkCollisionsAndMenu) = 0;
  W8(wDisableScreenTransitions) = W8(wDisableWarpTiles) = W8(wWarpsDisabled) = 0;
  W8(wLinkForceState) = W8(wLinkGrabState) = W8(wLinkGrabState2) = W8(wLinkImmobilized) = 0;
  W8(wLinkInAir) = W8(wLinkSwimmingState) = W8(wLinkClimbingVine) = W8(wLinkRidingObject) = 0;
  W8(wLinkTurningDisabled) = W8(wLinkPlayingInstrument) = 0;
  if (W8(wLinkObjectIndex) != LINK_OBJECT) {    // off the animal, the raft or the minecart, which stays behind
    W8(wLinkObjectIndex) = LINK_OBJECT;
    memset(&gb->wram[1][w1Companion_enabled & 0xfff], 0, 0x40);
  }
  uint8_t *link = &gb->wram[1][w1Link_enabled & 0xfff];
  link[4] = LINK_NORMAL;
  link[5] = link[0x0e] = link[0x0f] = 0;
  respawn_there(gb);
  const uint8_t to[] = {0x80, town(), 0, 0x55, 1};              // group, room, transition, position, transition 2
  memcpy(&gb->wram[0][wWarpDestGroup & 0xfff], to, sizeof to);
  return true;
}

int rescue_by_file(GB *gb) {
  int file = H8(hActiveFileSlot);
  if (!loadout_file_running(gb) || file >= FILES || gb->eram_size < 0x1000 + FILES * FILE_SIZE) return -1;
  respawn_there(gb);
  uint8_t copy[FILE_SIZE];
  memcpy(copy, &gb->wram[0][BLOCK], sizeof copy);
  unsigned sum = 0;
  for (int i = 2; i < FILE_SIZE; i += 2) sum += (unsigned)(copy[i] | copy[i + 1] << 8);
  copy[0] = (uint8_t)sum;
  copy[1] = (uint8_t)(sum >> 8);
  memcpy(gb->eram + 0x10 + file * FILE_SIZE, copy, sizeof copy);
  memcpy(gb->eram + 0x1000 + file * FILE_SIZE, copy, sizeof copy);
  return file;
}
