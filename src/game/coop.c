#include <stdio.h>
#include "game/rush.h"
#include "game/coop.h"
#include "game/game.h"
#include "game/loadout.h"
#include "game/coop_world.h"
#include "game/rando.h"
#include <string.h>

RemotePlayer gRemote[NET_PLAYERS + 1];
int gPlayer;

enum { BODY = 12, STATE_MS = 1000 / 30, SETTLE_MS = 50, CROSSING_MAX = 180, SCROLL_NORMAL = 0x01, SIDESCROLL = 0x20, LINK_NORMAL = 0x01 };

static uint8_t obj(const GB *gb, uint16_t a) { return gb->wram[1][a & 0xfff]; }

static uint8_t rom_at(const GB *gb, uint8_t bank, uint16_t a) {
  size_t at = a < 0x4000 ? a : (size_t)bank * 0x4000 + (a & 0x3fff);
  return at < gb->rom_size ? gb->rom[at] : 0;
}

static PlayerSprite sprite_of(const GB *gb, uint16_t base) {
  return (PlayerSprite){obj(gb, base + 0x01), obj(gb, base + 0x32), obj(gb, base + 0x1c), obj(gb, base + 0x0b), obj(gb, base + 0x0d),
                        (int8_t)obj(gb, base + 0x0f), (obj(gb, base + 0x1a) & 0x80) != 0};
}

// The sprites of the item objects ($d6-$df), as drawObject makes them, with their tiles from VRAM
static void items_of(GB *gb, PlayerState *out) {
  int first = game_seasons ? 0x12 : 0x13, link_y = out->link.y;
  for (int i = 0x6; i <= 0xf; i++) {
    const uint8_t *o = &gb->wram[1][i << 8];
    if (!o[0] || !(o[0x1a] & 0x80)) continue;
    uint16_t at = (uint16_t)(o[0x1e] | o[0x1f] << 8);
    uint8_t bank = (uint8_t)(first + (at >> 14)), n;
    at = (uint16_t)(0x4000 | (at & 0x3fff));
    n = rom_at(gb, bank, at++);
    for (int k = 0; k < n && k < 16 && out->items < NET_ITEM_SPRITES; k++, at += 4) {
      ItemSprite *s = &out->item[out->items++];
      s->y = (int16_t)(o[0x0b] + (int8_t)o[0x0f] + (int8_t)rom_at(gb, bank, at) - 16);
      s->x = (int16_t)(o[0x0d] + (int8_t)rom_at(gb, bank, (uint16_t)(at + 1)) - 8);
      uint8_t tile = (uint8_t)(o[0x1d] + rom_at(gb, bank, (uint16_t)(at + 2))) & 0xfe, attr = o[0x1c] ^ rom_at(gb, bank, (uint16_t)(at + 3));
      s->attr = (uint8_t)((attr & ~0x08) | (o[0x0b] < link_y ? 0x08 : 0));
      memcpy(s->tile, &gb->vram[attr >> 3 & 1][tile * 16], 32);
    }
  }
}

// Where the game's own map screen would show him (loadMinimapDisplayRoom), and for the map of the land also
// when he is in a dungeon: at its entrance, or else where he was last seen outside.
static void map_place(GB *gb, const PlayerState *was, PlayerState *out) {
  uint8_t group = W8(wMinimapGroup), room = W8(wMinimapRoom), tiles = W8(wTilesetFlags);
  bool second = false, inside = false;
  if (!game_seasons) {
    inside = tiles & 0x08 && !(tiles & 0x10);
    second = tiles & 0x80;
    if (tiles & 0x02) room = 0x38;                      // the Maku tree
  } else if (group == 1) second = true;
  else if (group == 0) { if (room == 0xc9) room = 0x40; }                    // where the sword is made better
  else if (group == 2) room = 0xc9;                     // the Maku tree
  else if (group == 4 && W8(wActiveGroup) == 3 && W8(wActiveRoom) == 0x98) room = 0;           // the top of the sixth dungeon
  else inside = group >= 4;
  if (!inside) {
    out->map = (uint8_t)(MAP_LAND | (second ? MAP_SECOND : 0));
    out->map_room = room;
    return;
  }
  out->map = (uint8_t)(MAP_DUNGEON | (W8(wMinimapDungeonFloor) & 15) * MAP_FLOOR);
  out->map_spot = W8(wMinimapDungeonMapPosition);
  uint8_t at_group, at_room;
  if (rando_entrance(game_seasons, out->dungeon, &at_group, &at_room)) {
    out->map |= (uint8_t)(MAP_LAND | (at_group == 1 ? MAP_SECOND : 0));
    out->map_room = at_room;
  } else if (was->in_game && was->seasons == out->seasons) {
    out->map |= was->map & (MAP_LAND | MAP_SECOND);
    out->map_room = was->map_room;
  }
}

void coop_read_local(GB *gb, PlayerState *out) {
  // a frame that ran out of time (a chest opens, a room loads) is no news; without this we would leave the game for a frame
  if (out->in_game && out->seasons == (game_seasons != 0) && !threads_parked(gb)) return;
  static int crossing_for;
  PlayerState was = *out;
  was.items = 0;
  memset(out, 0, sizeof *out);
  out->seasons = game_seasons != 0;
  // wGameState 2: a room is loaded (not the title, the file menu or the credits)
  out->in_game = loadout_file_running(gb) && mem_rd(gb, wThreadStateBuffer + 14) == 2;
  out->dungeon = 0xff;
  out->run = rando_id();
  if (!out->in_game) return;
  out->group = W8(wActiveGroup);
  out->room = W8(wActiveRoom);
  // The game sets the new room first and scrolls then, with Link at the old room's edge: seen from the new one, the opposite side.
  bool moved = was.in_game && (was.group != out->group || was.room != out->room || was.seasons != out->seasons);
  crossing_for = moved ? 1 : was.crossing ? crossing_for + 1 : 0;
  out->crossing = moved || (was.crossing && (W8(wScrollMode) & 0x0f) != SCROLL_NORMAL && crossing_for < CROSSING_MAX);
  out->direction = obj(gb, w1Link_direction) & 3;
  out->link = sprite_of(gb, w1Link_enabled);
  out->dungeon = W8(wDungeonIndex);
  map_place(gb, &was, out);
  out->triggers = coop_own_triggers(gb);
  items_of(gb, out);
  out->riding = W8(wLinkObjectIndex) == 0xd1;
  if (out->riding) out->mount = sprite_of(gb, w1Companion_id & 0xff00);
  out->solid = out->link.visible && !out->riding && obj(gb, w1Link_state) == LINK_NORMAL && !W8(wLinkInAir) && !out->link.z &&
               mem_rd(gb, wThreadStateBuffer + 15) == 1 && (W8(wScrollMode) & 0x0f) == SCROLL_NORMAL;
}

static bool same_place(const PlayerState *a, const PlayerState *b) {
  return a->in_game && b->in_game && a->seasons == b->seasons && a->group == b->group && a->room == b->room;
}

bool coop_together(const PlayerState *local, int player) { return gRemote[player].there && same_place(local, &gRemote[player].now); }
bool coop_together_any(const PlayerState *local) {
  for (int p = 1; p <= NET_PLAYERS; p++) if (coop_together(local, p)) return true;
  return false;
}
bool coop_anyone(void) {
  for (int p = 1; p <= NET_PLAYERS; p++) if (gRemote[p].there) return true;
  return false;
}

bool coop_shown(const PlayerState *local, int player, uint64_t now) {
  const RemotePlayer *r = &gRemote[player];
  return coop_together(local, player) && !local->crossing && !r->now.crossing && now - r->entered >= SETTLE_MS;
}

void coop_remote_arrived(int player, const PlayerState *s, uint64_t now) {
  RemotePlayer *r = &gRemote[player];
  r->before = r->now;
  r->now = *s;
  r->arrived = now;
  int dy = s->link.y - r->before.link.y, dx = s->link.x - r->before.link.x;
  // a new room, a warp or a respawn: be there at once instead of sliding across
  bool entered = !same_place(s, &r->before) || r->before.crossing;
  if (entered) r->entered = now;
  if (entered || dy > 24 || dy < -24 || dx > 24 || dx < -24) r->before = *s;
}

void coop_remote_position(int player, uint64_t now, int *y, int *x) {
  const RemotePlayer *r = &gRemote[player];
  int t = now - r->arrived >= STATE_MS ? 256 : (int)((now - r->arrived) * 256 / STATE_MS);
  const PlayerSprite *a = &r->before.link, *b = &r->now.link;
  *y = a->y * 256 + (b->y - a->y) * t;
  *x = a->x * 256 + (b->x - a->x) * t;
}

int coop_palette(int player) { return player == 2 ? 2 : player == 3 ? 1 : 0; }

void coop_dress(GB *gb) {
  uint8_t *o = &gb->wram[1][w1Link_enabled & 0xfff], *normal = o + 0x1b, *now = o + 0x1c;
  int want = !coop_anyone() && rush_tunic() ? rush_tunic() : coop_palette(gPlayer), has = *normal & 7;
  if (!loadout_file_running(gb) || !o[0] || (o[1] && o[1] != 9) || has == want || has > 2) return;     // as himself, not as an Octorok
  *normal = (uint8_t)((*normal & ~7) | want);
  if ((*now & 7) == has) *now = (uint8_t)((*now & ~7) | want);  // not while he flashes
}

// Water, a hole or lava at that point (hazardCollisionTable)
static bool hazard_at(GB *gb, int y, int x) {
  uint8_t tile = mem_rd(gb, (uint16_t)(wRoomLayout + ((y & 0xf0) | (x >> 4 & 0x0f)))), bank = SYMBANK(hazardCollisionTable);
  uint16_t t = (uint16_t)(SYM(hazardCollisionTable) + W8(wActiveCollisions) * 2);
  uint16_t list = (uint16_t)(rom_at(gb, bank, t) | rom_at(gb, bank, t + 1) << 8);
  for (int i = 0; i < 64; i++, list += 2) {
    uint8_t v = rom_at(gb, bank, list);
    if (!v) return false;
    if (v == tile) return true;
  }
  return true;
}

static bool hazard(GB *gb, int y, int x) { return hazard_at(gb, y + 5, x); }     // under Link's feet, as objectCheckIsOverHazard

// wRoomCollisions: a bit for each quarter of the tile, or $10 and up for stairs, ledges, holes and
// the like, which a push never moves Link onto.
static bool blocked_at(GB *gb, int y, int x) {
  uint8_t c = mem_rd(gb, (uint16_t)(wRoomCollisions + ((y & 0xf0) | (x >> 4 & 0x0f))));
  if (c >= 0x10) return true;
  return c >> ((y & 8 ? 0 : 2) + (x & 8 ? 0 : 1)) & 1;
}

// Link could stand there: his body's corners as calculateAdjacentWallsBitset tests them
static bool room_for_link(GB *gb, int y, int x) {
  int w = W8(wRoomWidth) * 8, h = W8(wRoomHeight) * 8;
  if (y < 10 || x < 10 || y > h - 12 || x > w - 10) return false;        // so a push never changes rooms
  return !blocked_at(gb, y - 2, x - 4) && !blocked_at(gb, y - 2, x + 3) && !blocked_at(gb, y + 6, x - 4) && !blocked_at(gb, y + 6, x + 3) && !hazard(gb, y, x);
}

bool coop_can_stand(GB *gb, int y, int x) { return room_for_link(gb, y, x); }
static bool in_the_way(GB *gb, int y, int x) { return blocked_at(gb, y, x) && !hazard_at(gb, y, x); }          // water counts as blocked, too
bool coop_can_pass(GB *gb, int y, int x) {
  return !in_the_way(gb, y - 2, x - 4) && !in_the_way(gb, y - 2, x + 3) && !in_the_way(gb, y + 6, x - 4) && !in_the_way(gb, y + 6, x + 3);
}

void coop_sound(GB *gb, uint8_t sound) {                        // playSound
  if (H8(hFFB7) & 8) return;
  uint8_t tail = H8(hMusicQueueTail);
  gb->wram[0][(wMusicQueue & 0xfff) + (tail & 0x0f)] = sound;
  H8(hMusicQueueTail) = (uint8_t)((tail + 1) & 0xaf);
}

static int clamp(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

// One of them, at y, x in 1/256 pixels
static void push_from(GB *gb, int player, uint64_t now, int *y, int *x) {
  int ry, rx;
  coop_remote_position(player, now, &ry, &rx);
  int dy = *y - ry, dx = *x - rx, ay = dy < 0 ? -dy : dy, ax = dx < 0 ? -dx : dx, side = gPlayer < player ? -1 : 1;
  if (ay >= BODY * 256 || ax >= BODY * 256) return;
  // Out by the shorter way, faster the deeper they overlap: from a touch to past walking speed, so
  // nobody walks through. Across it a slower slide, so walking into someone goes around him.
  bool across = ax >= ay;
  int depth = BODY * 256 - (across ? ax : ay), push = clamp(0x40 + depth * 3 / 16, 0, 0x1c0);
  int sy = dy > 0 ? 1 : dy < 0 ? -1 : side, sx = dx > 0 ? 1 : dx < 0 ? -1 : side;
  int my = sy * (across ? 0x40 : push), mx = sx * (across ? push : 0x40);
  if (W8(wTilesetFlags) & SIDESCROLL) my = 0;                  // gravity's business
  if (my && room_for_link(gb, (*y + my) >> 8, *x >> 8)) *y += my;
  if (mx && room_for_link(gb, *y >> 8, (*x + mx) >> 8)) *x += mx;
}

void coop_push(GB *gb, const PlayerState *local, uint64_t now) {
  if (!coop_together_any(local) || !local->solid || W8(wDisabledObjects) || !threads_parked(gb) || !loadout_can_give(gb)) return;
  uint8_t *p = gb->wram[1];
  int y = p[w1Link_yh & 0xfff] << 8 | p[w1Link_y & 0xfff], x = p[w1Link_xh & 0xfff] << 8 | p[w1Link_x & 0xfff];
  for (int k = 1; k <= NET_PLAYERS; k++) if (coop_together(local, k) && gRemote[k].now.solid) push_from(gb, k, now, &y, &x);
  p[w1Link_yh & 0xfff] = (uint8_t)(y >> 8);
  p[w1Link_y & 0xfff] = (uint8_t)y;
  p[w1Link_xh & 0xfff] = (uint8_t)(x >> 8);
  p[w1Link_x & 0xfff] = (uint8_t)x;
}

static char names[NET_PLAYERS + 1][20];
const char *coop_name(int player, bool german) {
  static char plain[2][20];
  static int turn;
  if (player >= 1 && player <= NET_PLAYERS && names[player][0]) return names[player];
  turn ^= 1;                            // two of them may be in one line
  snprintf(plain[turn], sizeof plain[turn], german ? "Spieler %d" : "Player %d", player & 7);
  return plain[turn];
}
const char *coop_known_name(int player) { return player >= 1 && player <= NET_PLAYERS ? names[player] : ""; }
void coop_set_name(int player, const char *name) {
  if (player >= 1 && player <= NET_PLAYERS) snprintf(names[player], sizeof names[player], "%s", name ? name : "");
}
