#include "game/coop_world.h"
#include "game/coop.h"
#include "game/features.h"
#include "game/game.h"
#include "game/loadout.h"
#include "game/rando.h"
#include "game/stats.h"
#include <stdio.h>
#include <string.h>

enum { FLAG_VISITED = 0x10, FLAG_ITEM = 0x20, FLAG_40 = 0x40, NO_DUNGEON = 0xff, DUNGEONS = 16, ROOM_FLAGS = 0x400, LAYOUT = 0xb0,
       SCROLL_NORMAL = 0x01, CHEST = 0xf1, CHEST_OPENED = 0xf0 };
#define ROOM_FLAGS_START (wGroup4RoomFlags - 0x200)     // four pages: two overworlds, then groups 4 and 5

// treasure ids; below 0x20 they are the inventory items
enum {
  T_PUNCH = 0x02, T_BOMBS = 0x03, T_ROD = 0x07, T_BOMBCHUS = 0x0d, T_FLUTE = 0x0e, T_HARP = 0x11, T_FEATHER = 0x17, T_SATCHEL = 0x19, T_FOOLS_ORE = 0x1e,
  T_EMBER = 0x20, T_MYSTERY = 0x24, T_ECHOES = 0x25, T_AGES = 0x27, T_RUPEES = 0x28, T_HEARTS = 0x29, T_CONTAINER = 0x2a, T_PIECE = 0x2b,
  T_RING_BOX = 0x2c, T_RING = 0x2d, T_FLIPPERS = 0x2e, T_SMALL_KEY = 0x30, T_MAKU_SEED = 0x36, T_ESSENCE = 0x40, T_TRADE = 0x41, T_FIRST_KEY = 0x42,
  T_BOMB_FLOWER = 0x49, T_BOMB_FLOWER_2 = 0x58, T_UPGRADES = 0x60,
};

// An event's bytes: type, world (0 Ages, 1 Seasons), then
//   FOUND    page room dungeon treasure parameter once     once: the room's item flag goes with it
//   FLAGS    dungeon key n, n times page room bits          key: a small key was used up for it
//   TILE     group room position old new
//   SWITCHES dungeon, then changed bits and their new values for the three states
// and in the last two bytes the run it is about (rando_id, 0: none), so that what comes late does not get into another game.
enum { E_FOUND = 1, E_FLAGS, E_TILE, E_SWITCHES };
enum { RUN = NET_EVENT_BYTES - 2, FLAG_ENTRIES = 4, WAITING = 1024, PASSING = 256, GIVEN = 8, GIVEN_FOR = 3, FRESH_FOR = 180, SETTLED = 60 };

static struct {
  bool known;                   // the rest is what the last frame looked like
  int seasons, place;           // place: page << 8 | room, as the room flags are laid out
  uint8_t flags[ROOM_FLAGS], keys[DUNGEONS], states[3], layout[LAYOUT];
  bool layout_known;
  int dungeon, dungeon_for;     // and for how many frames
  int partner_dungeon[NET_PLAYERS + 1];
  int fresh;                    // frames left in which a treasure belongs to the item flag just set here
  struct { uint8_t id, param; int age; } given[GIVEN];
  int givens;
  uint8_t last[2];              // the last plain item given in this room, whose flag may come long after it (the first sword)
  uint8_t injected;             // trigger bits held down by the others
  int taken;                    // the room whose one-time item another player took while we are in it, or -1
} W = {.taken = -1};

static struct { uint8_t e[2][WAITING][NET_EVENT_BYTES + 1]; int n[2]; } waiting;        // each with its player's number at the end
static char message[64];
static const GB *active;

void coop_world_reset(void) {
  memset(&W, 0, sizeof W);
  W.taken = -1;
  W.dungeon = NO_DUNGEON;
  for (int i = 0; i <= NET_PLAYERS; i++) W.partner_dungeon[i] = NO_DUNGEON;
}

void coop_world_clear(void) {
  coop_world_reset();
  memset(&waiting, 0, sizeof waiting);
  message[0] = 0;
  active = NULL;
}

const char *coop_world_message(void) {
  static char out[sizeof message];
  if (!message[0]) return NULL;
  memcpy(out, message, sizeof out);
  message[0] = 0;
  return out;
}

static uint8_t rom_at(const GB *gb, uint8_t bank, uint16_t a) {
  size_t at = a < 0x4000 ? a : (size_t)bank * 0x4000 + (a & 0x3fff);
  return at < gb->rom_size ? gb->rom[at] : 0;
}
static uint8_t *flag_byte(GB *gb, int place) { return &gb->wram[0][(ROOM_FLAGS_START & 0xfff) + (place & 0x3ff)]; }

static uint8_t *at_ram(GB *gb, uint16_t a) { return &gb->wram[0][a & 0xfff]; }

static int place_of(GB *gb, int group, int room) {
  uint8_t page = rom_at(gb, SYMBANK(flagLocationGroupTable), (uint16_t)(SYM(flagLocationGroupTable) + (group & 7)));
  return (page - (ROOM_FLAGS_START >> 8)) << 8 | room;
}

// giveTreasure ran (features.h). Widescreen's copy of the game runs it too, on its own thread.
static void on_given(GB *gb, uint8_t id, uint8_t param) {
  if (gb != active || W.givens >= GIVEN) return;
  W.given[W.givens].id = id;
  W.given[W.givens].param = param;
  W.given[W.givens++].age = 0;
}

// Essences, trade items and the Maku seed come with scenes that move the story on; the flute is the
// animal friend of this file. Whoever is without them gets them himself, so their flag stays unset.
static bool never_shared(uint8_t id) {
  return !id || id == T_PUNCH || id == T_FLUTE || id == T_FOOLS_ORE || id == T_ESSENCE || id == T_TRADE || id == T_MAKU_SEED || id >= T_UPGRADES;
}
// Having it twice is having it once, so it can be shared wherever it came from (a gift, a shop).
static bool plain_item(uint8_t id) {
  if (never_shared(id)) return false;
  if (id < T_EMBER) return id != T_BOMBS && id != T_BOMBCHUS;
  return (id >= T_ECHOES && id <= T_AGES) || id == T_RING_BOX || id == T_FLIPPERS || (id >= T_FIRST_KEY && id < T_FIRST_KEY + (game_seasons ? 3 : 5));
}
static bool refill(uint8_t id) { return id == T_BOMBS || id == T_BOMBCHUS || (id >= T_EMBER && id <= T_MYSTERY) || id == T_RUPEES || id == T_HEARTS; }

static void begin_event(uint8_t e[NET_EVENT_BYTES], int type) {
  memset(e, 0, NET_EVENT_BYTES);
  e[0] = (uint8_t)type;
  e[1] = game_seasons ? 1 : 0;
  e[RUN] = (uint8_t)rando_id();
  e[RUN + 1] = (uint8_t)(rando_id() >> 8);
}
static bool of_this_run(const uint8_t *e) { return (e[RUN] | e[RUN + 1] << 8) == (uint16_t)rando_id(); }

static void send_found(GB *gb, uint8_t id, uint8_t param, bool once) {
  uint8_t e[NET_EVENT_BYTES];
  begin_event(e, E_FOUND);
  e[2] = (uint8_t)(W.place >> 8);
  e[3] = (uint8_t)W.place;
  e[4] = W8(wDungeonIndex);
  e[5] = id;
  e[6] = param;
  e[7] = once;
  net_send_event(e);
}

static void look_for_finds(GB *gb) {
  if (*flag_byte(gb, W.place) & ~W.flags[W.place] & FLAG_ITEM) W.fresh = FRESH_FOR;
  if (W.fresh && W.givens) {            // the newest that is not just a heart picked up on the way
    int k = W.givens - 1;
    for (int i = W.givens - 1; i >= 0; i--) if (!refill(W.given[i].id)) { k = i; break; }
    if (!never_shared(W.given[k].id)) send_found(gb, W.given[k].id, W.given[k].param, true);
    W.given[k] = W.given[--W.givens];
    W.fresh = W.last[0] = 0;
  } else if (W.fresh == FRESH_FOR && W.last[0]) {
    send_found(gb, W.last[0], W.last[1], true);
    W.fresh = W.last[0] = 0;
  }
  if (W.fresh) W.fresh--;
  // the flag can be a frame behind the treasure
  for (int i = 0; i < W.givens;) {
    if (++W.given[i].age < GIVEN_FOR) { i++; continue; }
    if (plain_item(W.given[i].id)) {
      send_found(gb, W.given[i].id, W.given[i].param, false);
      W.last[0] = W.given[i].id;
      W.last[1] = W.given[i].param;
    }
    W.given[i] = W.given[--W.givens];
  }
}

static bool overworld_switch(uint8_t old, uint8_t now) { return old == (game_seasons ? 0xb1 : 0x9e) && now != old; }

// Doors, key blocks, bombed walls, stairs and solved puzzles. In a dungeon every room flag but
// "visited" and the item's; elsewhere those bits are the story's, except a switch hit in this room.
static void look_for_flags(GB *gb, bool hit_switch) {
  uint8_t e[NET_EVENT_BYTES];
  bool in = W.dungeon != NO_DUNGEON;
  int used = in && W.dungeon < DUNGEONS && (*at_ram(gb, wDungeonSmallKeys + W.dungeon)) < W.keys[W.dungeon];
  begin_event(e, E_FLAGS);
  for (int p = 0; p < ROOM_FLAGS; p++) {
    uint8_t bits = (uint8_t)(*flag_byte(gb, p) & ~W.flags[p]);
    bits &= in ? (uint8_t)~(FLAG_VISITED | FLAG_ITEM) : p == W.place && hit_switch ? FLAG_40 : 0;
    if (!bits) continue;
    uint8_t *f = e + 5 + e[4] * 3;
    f[0] = (uint8_t)(p >> 8); f[1] = (uint8_t)p; f[2] = bits;
    if (++e[4] < FLAG_ENTRIES) continue;
    e[2] = (uint8_t)W.dungeon; e[3] = (uint8_t)used;
    net_send_event(e);
    begin_event(e, E_FLAGS);
    used = 0;
  }
  if (!e[4]) return;
  e[2] = (uint8_t)W.dungeon; e[3] = (uint8_t)used;
  net_send_event(e);
}

// Key doors ($70-$77), key blocks ($1e), bombed walls, levers and floor buttons: the tiles whose change the others should see at once in the same room. Chests go with what
// was in them; shutters open by themselves, from the same buttons and switches.
static bool shared_tile(uint8_t old, uint8_t now) {
  if (old == now) return false;
  if (W.dungeon == NO_DUNGEON) return overworld_switch(old, now);
  return (old >= 0x70 && old <= 0x77) || old == 0x1e || (old >= 0x30 && old <= 0x3b) || old == 0x68 || old == 0x69 ||
         (old == 0x0a && now == 0x0b) || (old == 0x0b && now == 0x0a) || (old == 0x0c && now == 0x0d) || (old == 0x0d && now == 0x0c);
}

static bool look_for_tiles(GB *gb, const PlayerState *local) {
  bool hit = false;
  const uint8_t *now = &gb->wram[0][wRoomLayout & 0xfff];
  if (W.layout_known)
    for (int i = 0; i < LAYOUT; i++) {
      if (!shared_tile(W.layout[i], now[i])) continue;
      hit |= overworld_switch(W.layout[i], now[i]) && W.dungeon == NO_DUNGEON;
      uint8_t e[NET_EVENT_BYTES];
      begin_event(e, E_TILE);
      e[2] = local->group; e[3] = local->room; e[4] = (uint8_t)i; e[5] = W.layout[i]; e[6] = now[i];
      if (hit && !now[i]) e[6] = game_seasons ? 0xb0 : 0x9f;    // the game blanks the layout under a switch it is done with
      net_send_event(e);
    }
  return hit;
}

static uint8_t *state_byte(GB *gb, int i) { return i == 0 ? &W8(wToggleBlocksState) : i == 1 ? &W8(wSwitchState) : &W8(wSpinnerState); }

static void send_switches(GB *gb, bool all) {
  uint8_t e[NET_EVENT_BYTES], any = 0;
  begin_event(e, E_SWITCHES);
  e[2] = (uint8_t)W.dungeon;
  for (int i = 0; i < 3; i++) {
    uint8_t v = *state_byte(gb, i);
    e[3 + i] = all ? 0xff : v ^ W.states[i];
    e[6 + i] = v;
    any |= e[3 + i];
  }
  if (any) net_send_event(e);
}

// --- applying what the others did ---------------------------------------------------------

static void set_tile(GB *gb, uint8_t pos, uint8_t tile) {       // setTile, without running the game's code
  uint8_t tail = (uint8_t)((W8(wChangedTileQueueTail) + 1) & 0x1f);
  if (W8(wChangedTileQueueHead) != tail) {
    W8(wChangedTileQueueTail) = tail;
    gb->wram[2][(w2ChangedTileQueue & 0xfff) + tail * 2] = tile;
    gb->wram[2][(w2ChangedTileQueue & 0xfff) + tail * 2 + 1] = pos;
  }
  gb->wram[0][(wRoomLayout & 0xfff) + pos] = tile;
  gb->wram[0][(wRoomCollisions & 0xfff) + pos] = gb->wram[3][(w3TileCollisions & 0xfff) + tile];
  if (pos < LAYOUT) W.layout[pos] = tile;                      // not a change of ours
}

static uint8_t bcd_add(uint8_t a, uint8_t b) {
  int v = (a >> 4) * 10 + (a & 15) + (b >> 4) * 10 + (b & 15);
  return v > 99 ? 0x99 : (uint8_t)(v / 10 << 4 | v % 10);
}

static void own(GB *gb, uint8_t t, bool yes) {
  uint8_t *p = at_ram(gb, wObtainedTreasureFlags + t / 8), bit = (uint8_t)(1u << (t & 7));
  *p = yes ? *p | bit : *p & (uint8_t)~bit;
}

static void add_ring(GB *gb, uint8_t ring) {
  int n = 0;
  uint8_t *list = at_ram(gb, wUnappraisedRings);
  while (n < 64 && list[n] != 0xff) n++;
  if (n == 64) {                        // like the game: the ring there are most of makes room
    int most = 0, best = 0;
    for (int i = 0; i < 64; i++) {
      int same = 0;
      for (int k = 0; k < 64; k++) same += list[k] == list[i];
      if (same > most) { most = same; best = i; }
    }
    memmove(list + best, list + best + 1, (size_t)(63 - best));
    n = 63;
  }
  list[n++] = (ring & 0x3f) | 0x40;
  W8(wNumUnappraisedRingsBcd) = (uint8_t)(n / 10 << 4 | n % 10);
}

// giveTreasure's effect on the file, by the game's own table (treasureCollectionBehaviourTable: the
// variable, and what the parameter does to it). `dungeon` is where it was found, not where we are.
static void give(GB *gb, uint8_t id, uint8_t c, uint8_t dungeon) {
  uint8_t bank = SYMBANK(treasureCollectionBehaviourTable);
  uint16_t row = (uint16_t)(SYM(treasureCollectionBehaviourTable) + id * 3);
  uint8_t var = rom_at(gb, bank, row), mode = rom_at(gb, bank, row + 1) & 0x0f, *v = &gb->wram[0][0x600 | var];
  if (game_seasons) {                   // giveTreasure's itemsToRemoveTable
    if (id == 0x46) own(gb, 0x45, false);
    if (id == 0x52) { own(gb, 0x50, false); own(gb, 0x51, false); }
    if (id == T_FEATHER) own(gb, T_FOOLS_ORE, false);
  }
  if (id < T_EMBER && !loadout_put_item(gb, id)) return;
  own(gb, id, true);
  if (var || mode == 11) switch (mode) {
  case 1: v[c >> 3 & 1] |= (uint8_t)(1u << (c & 7)); break;
  case 2: ++*v; break;
  case 3: *v = bcd_add(*v, 1); break;
  case 4: *v = bcd_add(*v, c); break;
  case 5: *v = c; break;
  case 6: if (dungeon < DUNGEONS) v[dungeon >> 3] |= (uint8_t)(1u << (dungeon & 7)); break;
  case 7: if (dungeon < DUNGEONS) v[dungeon]++; break;
  case 8: if (*v < c) *v = c; break;
  case 9: add_ring(gb, c); break;
  case 10: *v = (uint8_t)(*v + c); break;
  case 12: *v = *v + c > v[1] ? v[1] : (uint8_t)(*v + c); break;
  case 13: *v = bcd_add(*v, c); if (*v > v[1]) *v = v[1]; break;
  case 14: {
    uint16_t t = (uint16_t)(SYM(getRupeeValue__rupeeValues) + (c > 20 ? 0 : c) * 2);
    uint8_t lo = rom_at(gb, 0, t), hi = rom_at(gb, 0, t + 1);
    int sum = (v[0] >> 4) * 10 + (v[0] & 15) + (v[1] & 15) * 100 + (lo >> 4) * 10 + (lo & 15) + (hi & 15) * 100;
    if (sum > 999) sum = 999;
    v[0] = (uint8_t)(sum / 10 % 10 << 4 | sum % 10);
    v[1] = (uint8_t)(sum / 100);
    break;
  }
  case 15: {
    static const uint8_t caps[4] = {0x20, 0x20, 0x50, 0x99};
    uint8_t cap = caps[W8(wSeedSatchelLevel) & 3];
    *v = bcd_add(*v, c);
    if (*v > cap) *v = cap;
    break;
  }
  }
  if (id == T_PIECE && W8(wNumHeartPieces) >= 4) {              // the text box does this when it was ours
    W8(wNumHeartPieces) -= 4;
    W8(wLinkMaxHealth) += 4;
    id = T_CONTAINER;
  }
  if (id == T_CONTAINER) {
    if (W8(wLinkMaxHealth) > 64) W8(wLinkMaxHealth) = 64;
    W8(wLinkHealth) = W8(wLinkMaxHealth);
  }
  if (id == T_SATCHEL) give(gb, T_EMBER, 0x20, dungeon);
  if (id == T_BOMB_FLOWER) give(gb, T_BOMB_FLOWER_2, 0, dungeon);
  if (id == T_ECHOES && !game_seasons) give(gb, T_HARP, 1, dungeon);
  W8(wStatusBarNeedsRefresh) = 0xff;
}

void coop_world_give(GB *gb, uint8_t treasure, uint8_t param, uint8_t dungeon) { give(gb, treasure, param, dungeon); }
void coop_world_mark(GB *gb, uint8_t group, uint8_t room) { *flag_byte(gb, place_of(gb, group, room)) |= FLAG_ITEM; }
bool coop_world_marked(GB *gb, uint8_t group, uint8_t room) { return *flag_byte(gb, place_of(gb, group, room)) & FLAG_ITEM; }
void coop_world_set_tile(GB *gb, uint8_t pos, uint8_t tile) { set_tile(gb, pos, tile); }
void coop_world_open_tile(GB *gb, uint8_t pos, uint8_t tile) {
  uint8_t was = pos < LAYOUT ? W.layout[pos] : 0;
  set_tile(gb, pos, tile);
  if (pos < LAYOUT) W.layout[pos] = was;
}

static const char *name_of(uint8_t id, bool de) {
  static const char *const items[2][T_EMBER] = {{
    [0x01] = "Shield", [0x03] = "Bombs", [0x04] = "Cane of Somaria", [0x05] = "Sword", [0x06] = "Boomerang", [0x07] = "Rod of Seasons", [0x08] = "Magnetic Gloves",
    [0x0a] = "Switch Hook", [0x0c] = "Biggoron's Sword", [0x0d] = "Bombchus", [0x0f] = "Seed Shooter", [0x11] = "Harp of Ages", [0x13] = "Slingshot",
    [0x15] = "Shovel", [0x16] = "Bracelet", [0x17] = "Feather", [0x19] = "Seed Satchel"}, {
    [0x01] = "Schild", [0x03] = "Bomben", [0x04] = "Somaria-Stab", [0x05] = "Schwert", [0x06] = "Bumerang", [0x07] = "Stab der Jahreszeiten", [0x08] = "Magnethandschuhe",
    [0x0a] = "Tausch-Haken", [0x0c] = "Biggoron-Schwert", [0x0d] = "Krabbelminen", [0x0f] = "Blasrohr", [0x11] = "Harfe der Zeit", [0x13] = "Schleuder",
    [0x15] = "Schaufel", [0x16] = "Kraftarmband", [0x17] = "Greifenfeder", [0x19] = "Saatbeutel"}};
  static const char *const others[2][T_MAKU_SEED - 1 - T_EMBER] = {
    {"Ember Seeds", "Scent Seeds", "Pegasus Seeds", "Gale Seeds", "Mystery Seeds", "Tune of Echoes", "Tune of Currents", "Tune of Ages",
     "Rupees", "Heart", "Heart Container", "Piece of Heart", "Ring Box", "Ring", "Flippers", "Potion", "Small Key", "Boss Key", "Compass", "Dungeon Map", "Gasha Seed"},
    {"Glut-Kerne", "Duft-Kerne", "Pegasus-Kerne", "Wind-Kerne", "Arkanum-Kerne", "Lied des Echos", "Lied des Zeitstroms", "Lied der Zeit",
     "Rubine", "Herz", "Herzcontainer", "Herzteil", "Ring-Etui", "Ring", "Zoras Flossen", "Trank", "Kleiner Schlüssel", "Großer Schlüssel", "Kompass", "Karte", "Gasha-Kern"}};
  const char *n = id < T_EMBER ? items[de][id] : id < T_EMBER + sizeof others[0] / sizeof *others[0] ? others[de][id - T_EMBER] : NULL;
  if (n) return n;
  if (id >= T_FIRST_KEY && id < T_FIRST_KEY + (game_seasons ? 3 : 5)) return de ? "Schlüssel eines Dungeons" : "Dungeon entrance key";
  return de ? "Gegenstand" : "Item";
}

// Our own copy of what another player just took: a treasure lying here that would set the flag
// that is set already. A script can still drop it later, so this is checked while we stay.
static void remove_taken(GB *gb) {
  for (int i = 0; i < 16; i++) {
    uint8_t *o = &gb->wram[1][i << 8 | 0x40];
    if (o[0] && o[1] == 0x60 && o[0x33] && o[4] < 3 && !W8(wDisableLinkCollisionsAndMenu)) memset(o, 0, 0x40);
  }
}

static void apply_found(GB *gb, const uint8_t *e) {
  int place = (e[2] & 3) << 8 | e[3];
  uint8_t id = e[5];
  if (never_shared(id) || (!e[7] && !plain_item(id))) return;
  if (e[7]) {
    uint8_t *f = flag_byte(gb, place);
    if (*f & FLAG_ITEM) return;         // we have been there ourselves
    *f |= FLAG_ITEM;
    if (place == W.place) {
      W.taken = place;
      remove_taken(gb);
      for (int i = 0; i < LAYOUT; i++) if (gb->wram[0][(wRoomLayout & 0xfff) + i] == CHEST) set_tile(gb, (uint8_t)i, CHEST_OPENED);
    }
  }
  uint8_t before[0x60], *file = &W8(wInventoryB);          // from the item buttons to the last level and count
  memcpy(before, file, sizeof before);
  give(gb, id, e[6], e[4]);
  if (plain_item(id) && !memcmp(before, file, sizeof before)) return;     // had it already
  bool de = W8(wActiveLanguage) == 2;
  if (id == T_HEARTS && !e[6]) return;  // a place of the randomizer, which tells what it was itself
  stats_shared();
  snprintf(message, sizeof message, de ? "%s fand: %s" : "%s found: %s", coop_name(e[NET_EVENT_BYTES], de), name_of(id, de));
}

static void apply_flags(GB *gb, const uint8_t *e) {
  bool news = false;
  for (int i = 0; i < e[4] && i < FLAG_ENTRIES; i++) {
    const uint8_t *f = e + 5 + i * 3;
    uint8_t *at = flag_byte(gb, (f[0] & 3) << 8 | f[1]), bits = f[2] & (uint8_t)~(FLAG_VISITED | FLAG_ITEM);
    news |= (bits & ~*at) != 0;
    *at |= bits;
  }
  // Everyone has found every key, so everyone has one less now
  if (news && e[3] && e[2] < DUNGEONS && (*at_ram(gb, wDungeonSmallKeys + e[2]))) {
    (*at_ram(gb, wDungeonSmallKeys + e[2]))--;
    W8(wStatusBarNeedsRefresh) |= 0x10;
  }
}

// The floor buttons in this room that our own Link (or a pot or block here) holds down
static uint8_t pressed_here(const GB *gb) {
  uint8_t bits = 0;
  for (int i = 0; i < 16; i++) {
    const uint8_t *o = &gb->wram[1][i << 8 | 0xc0];
    if (o[0] && o[1] == 0x09 && (o[0x30] & 1)) bits |= (uint8_t)(1u << (o[3] & 7));
  }
  return bits;
}

static void apply_tile(GB *gb, const uint8_t *e, const PlayerState *local) {
  if (e[2] != local->group || e[3] != local->room || e[4] >= LAYOUT || !W.layout_known || !shared_tile(e[5], e[6])) return;
  if (gb->wram[0][(wRoomLayout & 0xfff) + e[4]] != e[5]) return;
  if (e[5] == 0x0d && pressed_here(gb)) return;
  set_tile(gb, e[4], e[6]);
}

static void apply_switches(GB *gb, const uint8_t *e) {
  if (e[2] == NO_DUNGEON || e[2] != W8(wDungeonIndex)) return;
  for (int i = 0; i < 3; i++) {
    uint8_t *s = state_byte(gb, i);
    *s = (uint8_t)((*s & ~e[3 + i]) | (e[6 + i] & e[3 + i]));
  }
}

static void apply_waiting(GB *gb, const PlayerState *local) {
  int w = game_seasons ? 1 : 0, done = 0;
  while (done < waiting.n[w] && !message[0]) {                  // one announcement at a time
    const uint8_t *e = waiting.e[w][done++];
    if (!of_this_run(e)) continue;
    switch (e[0]) {
    case E_FOUND: apply_found(gb, e); break;
    case E_FLAGS: apply_flags(gb, e); break;
    case E_TILE: apply_tile(gb, e, local); break;
    case E_SWITCHES: apply_switches(gb, e); break;
    }
  }
  if (!done) return;
  waiting.n[w] -= done;
  memmove(waiting.e[w][0], waiting.e[w][done], (size_t)waiting.n[w] * sizeof waiting.e[w][0]);
}

// A button one of us stands on is down for all who are in the room.
static void share_triggers(GB *gb, const PlayerState *local) {
  uint8_t theirs = 0, here = pressed_here(gb);
  for (int p = 1; p <= NET_PLAYERS; p++) if (coop_together(local, p)) theirs |= gRemote[p].now.triggers;
  uint8_t let_go = W.injected & (uint8_t)~theirs & (uint8_t)~here;
  W8(wActiveTriggers) = (uint8_t)((W8(wActiveTriggers) & ~let_go) | theirs);
  W.injected = theirs;
}

uint8_t coop_own_triggers(GB *gb) { return (uint8_t)((W8(wActiveTriggers) & ~W.injected) | (W8(wActiveTriggers) & pressed_here(gb))); }

static void remember(GB *gb, bool settled) {
  W.known = true;
  memcpy(W.flags, flag_byte(gb, 0), ROOM_FLAGS);
  for (int i = 0; i < DUNGEONS; i++) W.keys[i] = (*at_ram(gb, wDungeonSmallKeys + i));
  for (int i = 0; i < 3; i++) W.states[i] = *state_byte(gb, i);
  W.layout_known = settled;
  if (settled) memcpy(W.layout, &gb->wram[0][wRoomLayout & 0xfff], LAYOUT);
}

// Kept for the world they are about until Link is in it and at rest. Never left with the network: who stays away for long would hold up everything
// that is behind them, and in the end the other players' own. Finds and doors are few. What passes, tiles and switches, counts by how it ends, and
// only for the world Link is in: a room and a dungeon he comes into later have it by themselves or from who is there.
void coop_world_event(const uint8_t e[NET_EVENT_BYTES], int from) {
  if (e[1] > 1 || e[0] < E_FOUND || e[0] > E_SWITCHES) return;
  int w = e[1], n = waiting.n[w];
  if (e[0] == E_TILE || e[0] == E_SWITCHES) {
    if (w != (game_seasons ? 1 : 0)) return;
    for (int i = n - 1; i >= 0; i--) {
      uint8_t *old = waiting.e[w][i];
      if (old[0] != e[0] || memcmp(old + RUN, e + RUN, 2) || memcmp(old + 2, e + 2, e[0] == E_TILE ? 3 : 1)) continue;
      if (e[0] == E_TILE) { if (old[6] != e[5]) break; old[6] = e[6]; }
      else for (int k = 0; k < 3; k++) { old[6 + k] = (uint8_t)((old[6 + k] & ~e[3 + k]) | (e[6 + k] & e[3 + k])); old[3 + k] |= e[3 + k]; }
      return;
    }
    if (n >= PASSING) return;
  }
  if (n == WAITING) return;
  memcpy(waiting.e[w][n], e, NET_EVENT_BYTES);
  waiting.e[w][n][NET_EVENT_BYTES] = (uint8_t)from;
  waiting.n[w]++;
}

void coop_world_frame(GB *gb, const PlayerState *local) {
  active = gb;
  features.treasure_given = on_given;
  uint8_t e[NET_EVENT_BYTES];
  int from = 0;
  while (net_peek_event(e) && e[0] < 0x10 && net_take_event(e, &from)) coop_world_event(e, from);       // from there on the randomizer's
  if (!threads_parked(gb)) return;      // in the middle of something
  if (!loadout_file_running(gb)) { coop_world_reset(); return; }
  if (!local->in_game) return;

  int place = place_of(gb, local->group, local->room), dungeon = W8(wDungeonIndex);
  bool settled = (W8(wScrollMode) & 0x0f) == SCROLL_NORMAL;
  if (!W.known || W.seasons != game_seasons) {
    coop_world_reset();
    W.seasons = game_seasons;
    W.place = place;
    W.dungeon = dungeon;
    remember(gb, settled);
  }
  if (place != W.place) {
    W.place = place;
    W.layout_known = false;
    W.injected = 0;
    W.fresh = W.last[0] = 0;
    W.taken = -1;
  }
  if (dungeon != W.dungeon) {           // its switches start over
    W.dungeon = dungeon;
    W.dungeon_for = 0;
    for (int i = 0; i < 3; i++) W.states[i] = *state_byte(gb, i);
  } else W.dungeon_for++;

  look_for_finds(gb);
  if (!settled) W.layout_known = false;
  bool hit = settled && look_for_tiles(gb, local);
  look_for_flags(gb, hit);
  if (dungeon != NO_DUNGEON && W.dungeon_for > SETTLED) send_switches(gb, false);
  // someone who comes into a dungeon we are in already gets its switches as they are
  bool newcomer = false;
  for (int p = 1; p <= NET_PLAYERS; p++) {
    const RemotePlayer *r = &gRemote[p];
    int theirs = r->there && r->now.in_game && r->now.seasons == local->seasons ? r->now.dungeon : NO_DUNGEON;
    newcomer |= theirs != W.partner_dungeon[p] && theirs == dungeon;
    W.partner_dungeon[p] = theirs;
  }
  if (newcomer && dungeon != NO_DUNGEON && W.dungeon_for > SETTLED) send_switches(gb, true);
  remember(gb, settled);

  if (loadout_can_give(gb)) apply_waiting(gb, local);
  if (W.taken == place) remove_taken(gb);
  if (settled) share_triggers(gb, local);
  remember(gb, settled);
}
