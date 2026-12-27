#include "game/doors.h"
#include "game/coop.h"
#include "game/coop_world.h"
#include "game/game.h"
#include "game/loadout.h"
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

enum { UP, RIGHT, DOWN, LEFT };
enum { LINK_NORMAL = 1, NO_DUNGEON = 0xff, KEY_DOORS = 0x70, BOSS_DOORS = 0x74, DOORS_END = 0x78, WALLS = 0x30, WALLS_END = 0x3c, BURNT = 0x68, OPEN = 0xa0, COLUMNS = 16 };
enum { PUSH = 20, NEAR = 6, ENTERED = 28, ARRIVING = 60, SND_GETSEED = 0x5e, SND_DOORCLOSE = 0x70, KEYS_CHANGED = 0x10 };
static const uint8_t toward[4] = {JOY_UP, JOY_RIGHT, JOY_DOWN, JOY_LEFT};

static struct { const GB *gb; int room, from, since, side, pushed; } way = {.room = -1, .side = -1};       // side: that of the shut door he came through

static bool locked(uint8_t t) { return t >= KEY_DOORS && t < DOORS_END; }
// Locked, or a wall that is to be bombed or burnt, and still as it was
static bool shut(uint8_t t) { return locked(t) || (t >= WALLS && t < WALLS_END) || t == BURNT || t == BURNT + 1; }

static bool has_key(GB *gb, uint8_t tile) {
  uint8_t d = W8(wDungeonIndex);
  if (tile >= BOSS_DOORS) return gb->wram[0][(wDungeonBossKeys & 0xfff) + d / 8] >> d % 8 & 1;
  return gb->wram[0][(wDungeonSmallKeys & 0xfff) + d] != 0;
}

// The room beside this one on the dungeon's map (getRoomInDungeon)
static uint8_t beside(GB *gb, int side) {
  static const int8_t step[4] = {-8, 1, 8, -1};
  uint16_t layout = (uint16_t)(w2DungeonLayout + W8(wDungeonFloor) * 64);
  return gb->wram[2][(layout + ((W8(wDungeonMapPosition) + step[side]) & 63)) & 0xfff];
}

// What the game does with a key in front of a door (nextToKeyDoor), for the door he stands in.
static void unlock(GB *gb, int side, uint8_t pos, uint8_t tile) {
  uint8_t *flags = &gb->wram[0][(W8(wDungeonFlagsAddressH) << 8) & 0xfff];
  if (tile < BOSS_DOORS) { gb->wram[0][(wDungeonSmallKeys & 0xfff) + W8(wDungeonIndex)]--; W8(wStatusBarNeedsRefresh) |= KEYS_CHANGED; }
  flags[W8(wActiveRoom)] |= (uint8_t)(1u << side);
  flags[beside(gb, side)] |= (uint8_t)(1u << (side ^ 2));
  coop_world_open_tile(gb, pos, OPEN);
  coop_sound(gb, SND_GETSEED);
  coop_sound(gb, SND_DOORCLOSE);
  fprintf(stderr, "door: unlocked from inside, room %x:%02x\n", W8(wActiveGroup), W8(wActiveRoom));
}

void doors_frame(GB *gb) {
  if (!threads_parked(gb) || !loadout_can_give(gb)) return;
  int room = W8(wActiveGroup) << 8 | W8(wActiveRoom);
  if (way.gb != gb || way.room != room) { way.from = way.gb == gb ? way.room : -1; way.gb = gb; way.room = room; way.side = -1; way.pushed = way.since = 0; }
  bool arrived = way.since < ARRIVING;   // the number of the room changes before the picture and his place do
  way.since += arrived;
  uint8_t *o = &gb->wram[1][w1Link_enabled & 0xfff], *y = &o[0x0b], *x = &o[0x0d], keys = W8(wGameKeysPressed);
  if (W8(wDungeonIndex) == NO_DUNGEON || W8(wDisabledObjects) || W8(wLinkInAir) || o[4] != LINK_NORMAL) return;
  int last_row = W8(wRoomHeight) / 2 - 1, last_column = W8(wRoomWidth) / 2 - 1, row = *y / 16, column = *x / 16;
  if (row > last_row) row = last_row;
  if (column > last_column) column = last_column;
  int side = row == 0 ? UP : row == last_row ? DOWN : column == 0 ? LEFT : column == last_column ? RIGHT : -1;
  uint8_t pos = (uint8_t)(row * COLUMNS + column), tile = gb->wram[0][(wRoomLayout & 0xfff) + pos];
  bool in = side >= 0 && shut(tile) && gb->wram[0][(wRoomCollisions & 0xfff) + pos];           // in the frame, his middle is in its tile
  if (in && arrived) way.side = side;
  for (int s = 0; arrived && way.side < 0 && s < 4; s++) {              // he may be past the frame when the picture stands still
    int at = s == UP ? last_column / 2 : s == DOWN ? last_row * COLUMNS + last_column / 2 : last_row / 2 * COLUMNS + (s == LEFT ? 0 : last_column);
    int far_ = s == UP ? *y : s == DOWN ? last_row * 16 + 15 - *y : s == LEFT ? *x : last_column * 16 + 15 - *x;
    if (far_ < ENTERED && way.from == (W8(wActiveGroup) << 8 | beside(gb, s)) && shut(gb->wram[0][(wRoomLayout & 0xfff) + at])) way.side = s;
  }
  if (!in) {
    // Out of the frame into the room, which the upper doors let him: back the same way as long as he is here. With a key the game opens it.
    way.pushed = 0;
    side = way.side;
    if (side < 0 || !(keys & toward[side])) return;
    row = side == UP ? 0 : side == DOWN ? last_row : row;
    column = side == LEFT ? 0 : side == RIGHT ? last_column : column;
    tile = gb->wram[0][(wRoomLayout & 0xfff) + row * COLUMNS + column];
    int away = side == UP ? *y - 16 : side == DOWN ? last_row * 16 - *y : side == LEFT ? *x - 16 : last_column * 16 - *x;
    int aside = (side & 1 ? *y : *x) % 16 - 8;
    if (!shut(tile) || away > NEAR || aside > NEAR || aside < -NEAR || (locked(tile) && has_key(gb, tile))) return;
  } else if (keys & toward[side ^ 2] && side != DOWN && locked(tile) && has_key(gb, tile)) {    // at a lower door the game does it itself
    if (++way.pushed >= PUSH) { unlock(gb, side, pos, tile); way.pushed = 0; way.side = -1; }
    return;
  } else way.pushed = 0;
  if (!(keys & toward[side])) return;
  // one step at a time; at the edge the game changes the room itself
  W8(wPushingAgainstTileCounter) = PUSH;                 // no "you need a key" on the way out
  if (side == UP) --*y; else if (side == DOWN) ++*y; else if (side == LEFT) --*x; else ++*x;
  uint8_t *across = side & 1 ? y : x;
  int off = *across % 16 - 8;
  if (off) *across = (uint8_t)(*across + (off > 0 ? -1 : 1));
}
