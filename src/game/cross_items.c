#include "game/cross_items.h"
#include "game/coop.h"
#include "game/game.h"
#include "game/loadout.h"
#include "game/pictures.h"
#include "game/portal.h"
#include <stdlib.h>
#include <string.h>

CrossHand gCross[2][HANDS];
bool gCrossPanel;

// What an object is made of (Item, SpecialObject and Enemy have it in the same places)
enum { ENABLED, ID, SUBID, VAR03, STATE, SUBSTATE, COUNTER1, COUNTER2, DIRECTION, ANGLE, Y, YH, X, XH, Z, ZH, SPEED, SPEED_Z = 0x14, RELATED1 = 0x16, RELATED2 = 0x18, VISIBLE = 0x1a, FLAGS_BACKUP = 0x1b, FLAGS, TILE,
       ANIM_COUNTER = 0x20, ANIM_PARAMETER, COLLISION_TYPE = 0x24, RADIUS_Y = 0x26, RADIUS_X, HEALTH = 0x29, VAR2A, KNOCKBACK = 0x2d, STUN, VAR2F, VAR30, VAR31, VAR32, VAR33, VAR34, VAR39 = 0x39, VAR3C = 0x3c, VAR3D, VAR3E, VAR3F };
enum { CHAIN = 0x0b, BLOCK = 0x18, EMBER_SEED = 0x20, SEED_KINDS = 5, PARENT = 0xd2, WEAPON = 0xd6, FIRST_ITEM = 0xd6, ITEMS_END = 0xe0 };
enum { SND_CLINK = 0x50, SND_THROW = 0x51, SND_MOVEBLOCK = 0x71, SND_SWORDSLASH = 0x74, SND_BOOMERANG = 0x78, SND_MYSTERY_SEED = 0x7b, SND_CONTAINER = 0x8b, SND_SWITCH2 = 0x8e, SND_SWITCH_HOOK = 0xa7, SND_STRIKE = 0xa6, SND_LIGHT_TORCH = 0x72, SND_GALE_SEED = 0x90, SND_SEED_SHOOTER = 0xcb, SND_SCENT = 0xd0 };
enum { FLUTE_POSE = 0x1b, HOOK_BREAKS = 8, SPEED_80 = 0x14, SPEED_200 = 0x50, SPEED_300 = 0x78, RISE = 15 };
enum { SOLID = 0x0f, BLOCK_TILE = 0xa5 };       // a tile number neither game does anything with

static struct {
  bool repels;                  // the magnet gloves
  uint8_t set[16], angle[16];   // seeds to be turned once they are on their way: by object, 1 and the angle
  struct { bool on; uint8_t link_y, link_x, to_y, to_x, enemy; int t; } swap;            // enemy: its object, 0: a tile
  bool locked;                  // the collisions were switched off for a swap
  uint8_t push;                 // frames Link has pushed the block
  uint16_t room;                // where the block stands
  uint8_t shown[2];             // what the status bar was given
} S;
static bool changed;                    // the item menu shows what was there before

enum { W_CANE, W_ROD, W_SLINGSHOT, W_MAGNET, W_HOOK, W_SHOOTER, WEAPONS, WEAPON_BYTES = 0x100 };
static struct { int size; uint8_t data[WEAPON_BYTES]; } weapon[WEAPONS];

void cross_pictures(GB *gb) {
  static const struct { bool seasons; uint8_t header, to; } from[] = {{false, 0x1c, W_CANE}, {false, 0x1d, W_SHOOTER}, {false, 0x1f, W_HOOK}, {true, 0x1c, W_ROD}, {true, 0x1d, W_SLINGSHOT}, {true, 0x1e, W_MAGNET}};
  size_t bank = (size_t)SYMBANK(uncmpGfxHeaderTable) * 0x4000;
  for (size_t i = 0; i < sizeof from / sizeof *from; i++) {
    if (from[i].seasons != (game_seasons != 0)) continue;
    size_t at = bank + ((SYM(uncmpGfxHeaderTable) + from[i].header * 2) & 0x3fff);
    if (at + 1 >= gb->rom_size) continue;
    const uint8_t *h = gb->rom + bank + ((gb->rom[at] | gb->rom[at + 1] << 8) & 0x3fff);        // bank, address, where to, how many tiles
    size_t data = (size_t)(h[0] & 0x7f) * 0x4000 + ((h[1] << 8 | h[2]) & 0x3fff);
    int size = ((h[5] & 0x7f) + 1) * 16;
    if (size > WEAPON_BYTES || data + (size_t)size > gb->rom_size) continue;
    memcpy(weapon[from[i].to].data, gb->rom + data, (size_t)size);
    weapon[from[i].to].size = size;
  }
}

static void load_weapon(GB *gb, int which) {
  memcpy(&gb->vram[1][0x520], weapon[which].data, (size_t)weapon[which].size);
  mem_wr(gb, wLoadedItemGraphic1, 0);           // the game's own have to be loaded again. 0 is "none"; it loads any other number when a menu is closed
}

void cross_clear(void) { memset(gCross, 0, sizeof gCross); memset(&S, 0, sizeof S); changed = false; }
bool cross_menu(GB *gb) {
  if (!changed || W8(wInventorySubmenu)) return false;
  changed = false;
  return true;
}

static CrossHand *hands(void) { return gCross[game_seasons ? 1 : 0]; }
static uint8_t *object(GB *gb, uint8_t page) { return &gb->wram[1][(page & 15) << 8]; }
static uint8_t *link_(GB *gb) { return object(gb, 0xd0); }
static uint8_t level_of(uint8_t item) { for (int i = 0; i < HANDS; i++) if (hands()[i].item == item) return hands()[i].level; return 1; }
uint8_t cross_hook_level(void) { return level_of(X_HOOK); }
static bool foreign(uint8_t id) { return game_seasons ? id == X_CANE || id == X_HOOK || id == X_SHOOTER || id == X_HARP : id == X_ROD || id == X_MAGNET || id == X_SLINGSHOT; }
static bool cape(GB *gb, const uint8_t *o) { (void)gb; return !game_seasons && o[ID] == X_FEATHER && level_of(X_FEATHER) >= 2; }

// One of the engine's routines, for the object in the page `d`. The registers are those the caller has set.
static void call(GB *gb, uint16_t routine, uint8_t d) {
  uint16_t back = SYM(updateItemPost);
  D = d;
  push_effect(gb, back);
  asm_call(gb, routine, back);
  D = d;
}
#define DO(routine) call(gb, SYM(routine), d)
#define DO_A(a, routine) do { A = (uint8_t)(a); DO(routine); } while (0)
static bool zero(GB *gb) { return (F & FZ) != 0; }
static bool carry(GB *gb) { return (F & FC) != 0; }

// --- in his hands -----------------------------------------------------------------------------------

bool cross_equip(GB *gb, int hand, uint8_t item, uint8_t level) {
  if (hand < 0 || hand >= HANDS) return false;
  changed = W8(wOpenedMenuType) == 1;
  if (!item) { hands()[hand] = (CrossHand){0}; W8(wStatusBarNeedsRefresh) |= 1; return true; }
  uint8_t *a = &W8(wInventoryA), *b = &W8(wInventoryB), *mine = hand == HAND_A ? a : b, *bag = &W8(wInventoryStorage);
  if (*mine) {
    int free = 0;
    while (free < 16 && bag[free]) free++;
    if (free == 16) return false;
    bag[free] = *mine;
    if (*mine == 0x0c) *a = *b = 0;     // Biggoron's Sword is in both
    *mine = 0;
  }
  if (hands()[!hand].item == item) hands()[!hand] = (CrossHand){0};
  hands()[hand] = (CrossHand){item, level ? level : 1};
  W8(wStatusBarNeedsRefresh) |= 1;
  return true;
}

uint8_t cross_used(GB *gb, uint8_t address) { return hands()[address == (uint8_t)wInventoryA ? HAND_A : HAND_B].item; }

bool cross_usage(uint8_t item, uint8_t *how) {
  if (!foreign(item)) return false;
  *how = item == X_CANE ? 0x03 : item == X_HOOK ? 0x73 : item == X_ROD ? 0x33 : item == X_MAGNET ? 0x53 : item == X_HARP ? 0x05 : 0x43;
  return true;
}

// --- Link's part ------------------------------------------------------------------------------------

static void until_shown(GB *gb, uint8_t d, uint8_t *p) {        // parentItemGenericState1
  if (p[ANIM_PARAMETER] & 0x80) DO(clearParentItem); else DO(specialObjectAnimate_optimized);
}

// The seasons do not hear the harp, nor the ages the rod. But each knows its own world, and asks whether to take Link there.
static void travel(GB *gb, uint8_t d) {
  uint16_t text = portal_ask(gb);
  if (W8(wTextIsActive) || !text) return;
  B = (uint8_t)(text >> 8);
  C = (uint8_t)text;
  DO(showText);
}

static void swing(GB *gb, uint8_t d, uint8_t *p) {
  if (p[STATE]) {
    bool ends = p[ANIM_PARAMETER] & 0x80, rod = p[ID] == X_ROD;             // of which nothing is left when it ends
    until_shown(gb, d, p);
    if (ends && rod && !W8(wLinkInAir) && !W8(wLinkSwimmingState)) travel(gb, d);
    return;
  }
  DO(updateLinkDirectionFromAngle);
  DO(parentItemLoadAnimationAndIncState);
  E = 0;
  DO(itemCreateChild);
}

static void hook_parent(GB *gb, uint8_t d, uint8_t *p) {
  uint8_t *o = link_(gb);
  if (!p[STATE]) {
    DO(isLinkInHole);
    if (carry(gb) || W8(wLinkObjectIndex) & 1 || W8(wLinkInAir) || W8(wLinkSwimmingState)) { DO(clearParentItem); return; }
    DO(updateLinkDirectionFromAngle);
    DO(clearVariousLinkVariables);
    p[ENABLED] = 0xff;
    DO(parentItemLoadAnimationAndIncState);
    E = 0;
    DO(itemCreateChild);
    return;
  }
  uint8_t *hook = object(gb, WEAPON);
  if (hook[ID] != X_HOOK || !hook[ENABLED] || !hook[VAR2F]) { DO(clearParentItem); return; }
  W8(wDisallowMountingCompanion) = 1;
  DO(clearVariousLinkVariables);
  if (o[VAR2A] | o[KNOCKBACK]) hook[VAR2F] |= 0x20;             // he was hit
}

static int seeds_left(GB *gb, int kind) { return mem_rd(gb, (uint16_t)(wNumEmberSeeds + kind)); }
// The seeds chosen for the slingshot or the shooter, or else those in the satchel's mouth. -1: none.
static int seed_kind(GB *gb) {
  int kind = W8(wShooterSelectedSeeds), other = mem_rd(gb, wSatchelSelectedSeeds);
  if (kind < SEED_KINDS && seeds_left(gb, kind)) return kind;
  return other < SEED_KINDS && seeds_left(gb, other) ? other : -1;
}

static void shoot(GB *gb, uint8_t d, uint8_t *p) {
  if (p[STATE]) { until_shown(gb, d, p); return; }
  int kind = seed_kind(gb), n = level_of(X_SLINGSHOT) >= 2 ? 3 : 1;
  DO(getNumFreeItemSlots);
  if (W8(wLinkSwimmingState) || W8(wIsSeedShooterInUse) || A <= n || kind < 0) { DO(clearParentItem); return; }
  DO(updateLinkDirectionFromAngle);
  DO(parentItemLoadAnimationAndIncState);
  E = 0;
  DO(itemCreateChild);
  uint8_t straight = (uint8_t)(link_(gb)[DIRECTION] * 8);
  for (int i = 0; i < n; i++) {
    static const int8_t spread[] = {0, 2, -2};
    p[RELATED2 + 1] = 0xd0;
    B = (uint8_t)(EMBER_SEED + kind);
    C = (uint8_t)(i + 1);
    E = 1;
    DO(itemCreateChildWithID);
    if (carry(gb)) break;
    uint8_t *seed = object(gb, H);
    seed[ANGLE] = (uint8_t)(straight & 0x18);                   // what it looks up its place by has only the four sides
    S.set[H & 15] = 1;
    S.angle[H & 15] = (uint8_t)((straight + spread[i]) & 0x1f);
  }
  DO_A(EMBER_SEED + kind, decNumActiveSeeds);
  coop_sound(gb, SND_STRIKE);
}

bool cross_next_seeds(GB *gb) {
  for (int step = 1; step < SEED_KINDS; step++) {
    int kind = seed_kind(gb), next = (kind + step) % SEED_KINDS;
    if (kind < 0) return false;
    if (!seeds_left(gb, next)) continue;
    W8(wShooterSelectedSeeds) = (uint8_t)next;
    return next > kind;
  }
  return false;
}
int cross_seeds(GB *gb) { return seed_kind(gb); }

// The seed shooter as Labrynna has it: while its button is held Link stands and turns, by an eighth at a time, to where he is told;
// let go of, it shoots. Holodrum's cartridge still has his poses for that and the shooter's own, it only never shows them.
enum { TURN_FRAMES = 0x10, AFTER_SHOT = 0x0c, AIM_POSE = 0x38, AIM_POSE_CART = 0x40, MINECART = 0x0a, DIRECTION_KEYS = 0xf0, SHOT = 0x0f, BOUNCES = 3 };
static void shooter_aim(uint8_t *p, int to) { p[ANGLE] = (uint8_t)(to & 7); p[COUNTER2] = TURN_FRAMES; }
static void shooter_pose(GB *gb, uint8_t *p) {
  p[VAR31] = (uint8_t)((object(gb, 0xd1)[ID] == MINECART ? AIM_POSE_CART : AIM_POSE) + p[ANGLE]);
  p[VAR3F] = 4;
}
static void shooter_parent(GB *gb, uint8_t d, uint8_t *p) {
  if (p[STATE] == 2) {
    if (--p[COUNTER2]) return;
    uint8_t keys = W8(wLinkAngle);
    W8(wLinkAngle) = (uint8_t)(p[ANGLE] * 4);
    DO(updateLinkDirectionFromAngle);
    W8(wLinkAngle) = keys;
    DO(clearParentItem);
    return;
  }
  int kind = seed_kind(gb);
  if (kind < 0 || W8(wLinkSwimmingState)) { DO(clearParentItem); return; }
  int aim = W8(wLinkAngle) & 0x80 ? -1 : (W8(wLinkAngle) + 2) >> 2 & 7;           // where he is told to
  if (!p[STATE]) {
    DO(updateLinkDirectionFromAngle);
    DO(parentItemLoadAnimationAndIncState);
    E = 0;
    DO(itemCreateChild);
    shooter_aim(p, aim < 0 ? link_(gb)[DIRECTION] * 2 : aim);
    shooter_pose(gb, p);
    return;
  }
  DO(parentItemCheckButtonPressed);
  if (!zero(gb)) {
    bool turn = W8(wGameKeysJustPressed) & DIRECTION_KEYS;
    if (!turn) turn = !--p[COUNTER2];
    if (turn && aim >= 0) {
      int way = (aim - p[ANGLE]) & 7;
      if (way) shooter_aim(p, p[ANGLE] + (way & 4 ? -1 : 1));
    }
    shooter_pose(gb, p);
    return;
  }
  if (W8(wIsSeedShooterInUse)) { DO(clearParentItem); return; }
  p[RELATED2 + 1] = 0xd0;
  B = (uint8_t)(EMBER_SEED + kind);
  C = SHOT;
  E = 1;
  DO(itemCreateChildWithID);
  if (carry(gb)) return;
  object(gb, H)[ANGLE] = (uint8_t)(p[ANGLE] * 4);
  DO_A(EMBER_SEED + kind, decNumActiveSeeds);
  p[STATE] = 2;
  p[COUNTER2] = AFTER_SHOT;
  coop_sound(gb, SND_SEED_SHOOTER);
}

static bool light_enemy(const uint8_t *o) { return o[ENABLED] && o[ID] >= 0x08 && o[ID] < 0x60 && o[STATE] >= 8 && o[COLLISION_TYPE] & 0x80 && o[HEALTH]; }

// Labrynna has nothing of magnetic stone. What the gloves move there is what is light: things that lie about, and small enemies.
static void magnet_pull(GB *gb) {
  const uint8_t *o = link_(gb);
  static const int8_t to[4][2] = {{-1, 0}, {0, 1}, {1, 0}, {0, -1}};
  int dy = to[o[DIRECTION] & 3][0], dx = to[o[DIRECTION] & 3][1], way = S.repels ? 1 : -1;
  for (int i = 0; i < 16; i++) for (int part = 0; part < 2; part++) {
    uint8_t *q = &gb->wram[1][i << 8 | (part ? 0xc0 : 0x80)];
    bool drop = part && q[ENABLED] && q[ID] == 0x01;
    if (!drop && (part || !light_enemy(q))) continue;
    int y = q[YH] - o[YH], x = q[XH] - o[XH], along = y * dy + x * dx, across = abs(y * dx + x * dy);
    if (along < (S.repels ? 4 : drop ? 2 : 14) || along > 96 || across > 12) continue;
    int speed = drop ? 2 : 1, ny = q[YH] + dy * way * speed, nx = q[XH] + dx * way * speed;
    if (ny < 8 || ny > 0x7c || nx < 8 || nx > 0xf0 || !coop_can_pass(gb, ny, nx)) continue;
    q[YH] = (uint8_t)ny;
    q[XH] = (uint8_t)nx;
    if (drop && across) { if (dy) q[XH] = (uint8_t)(q[XH] + (x > 0 ? -1 : 1)); else q[YH] = (uint8_t)(q[YH] + (y > 0 ? -1 : 1)); }
    if (!drop && q[STUN] < 2) q[STUN] = 2;                      // it can't get away
  }
}

static void magnet_parent(GB *gb, uint8_t d, uint8_t *p) {
  bool swims = W8(wLinkSwimmingState) != 0;
  if (!p[STATE]) {
    if (swims || W8(wLinkClimbingVine) == 0xff) { DO(clearParentItem); return; }
    p[STATE] = 1;
    p[RELATED2] = 0;
    p[RELATED2 + 1] = WEAPON;
    E = 0;
    DO(itemCreateChild);
    DO(updateLinkDirectionFromAngle);
    p[COUNTER1] = 0;
  }
  DO(parentItemCheckButtonPressed);
  if (swims || W8(wLinkInAir) & 0x80 || zero(gb)) { S.repels = !S.repels; DO(clearParentItem); return; }
  if (!(p[COUNTER1]++ & 7)) coop_sound(gb, SND_SWITCH_HOOK);
  DO(itemDisableLinkTurning);
  magnet_pull(gb);
}

int cross_magnet(GB *gb) {
  for (int d = PARENT; d < WEAPON; d++) { const uint8_t *p = object(gb, (uint8_t)d); if (p[ENABLED] && p[ID] == X_MAGNET && p[STATE]) return S.repels ? 2 : 1; }
  return 0;
}

static void cape_parent(GB *gb, uint8_t d, uint8_t *p) {
  uint8_t *o = link_(gb);
  if (!p[STATE]) {
    DO(isLinkUnderwater);
    bool no = !zero(gb) || object(gb, PARENT)[ID] == X_HOOK || W8(wLinkObjectIndex) & 1 || W8(wLinkGrabState) || W8(wLinkSwimmingState);
    if (!no) { DO(isLinkInHole); no = carry(gb); }
    uint8_t air = W8(wLinkInAir);
    if (no || air & 0x80 || (air && !(air & 0x40)) || (!air && o[ZH])) { DO(clearParentItem); return; }
    if (!air) {
      uint16_t up = W8(wActiveGroup) >= 6 ? 0xfdd0 : 0xfe20;
      o[SPEED_Z] = (uint8_t)up;
      o[SPEED_Z + 1] = (uint8_t)(up >> 8);
      W8(wLinkInAir) = 0x41;
      p[STATE] = 1;
      return;
    }
  }
  if (W8(wLinkInAir) & 0x20 || !W8(wLinkInAir)) { DO(clearParentItem); return; }
  DO(parentItemCheckButtonPressed);
  if (zero(gb)) { DO(clearParentItem); return; }
  int16_t fall = (int16_t)(o[SPEED_Z] | o[SPEED_Z + 1] << 8);
  if (fall < 0x100) return;
  o[SPEED_Z] = 0x80;                    // up again a little, and slower down from there; Labrynna has no picture of it
  o[SPEED_Z + 1] = 0xff;
  W8(wLinkInAir) |= 0x20;
  coop_sound(gb, SND_THROW);
  DO(clearParentItem);
}

static void harp_parent(GB *gb, uint8_t d, uint8_t *p) {
  if (!p[STATE]) {
    DO(checkLinkOnGround);
    bool no = !zero(gb);
    if (!no) { DO(isLinkInHole); no = carry(gb); }
    if (no) { DO(clearParentItem); return; }
    DO(parentItemLoadAnimationAndIncState);
    DO_A(FLUTE_POSE, specialObjectSetAnimationWithLinkData);    // Seasons has none for the harp
    p[COUNTER1] = 0x70;
    coop_sound(gb, SND_CONTAINER);
  }
  if (!(p[COUNTER1] & 0x1f)) {
    B = 0xfc;
    C = p[ANIM_PARAMETER] & 1 ? 0x08 : 0xf8;
    A = p[COUNTER1] >> 5 & 1;
    call(gb, SYM(objectCreateFloatingMusicNote), 0xd0);
  }
  if (--p[COUNTER1]) { DO(specialObjectAnimate_optimized); return; }
  DO(clearParentItem);
  travel(gb, d);
}

bool cross_parent(GB *gb) {
  uint8_t d = D, *p = object(gb, d);
  if (!foreign(p[ID]) && !cape(gb, p)) return false;
  switch (p[ID]) {
  case X_CANE: case X_ROD: swing(gb, d, p); break;
  case X_HOOK: hook_parent(gb, d, p); break;
  case X_SLINGSHOT: shoot(gb, d, p); break;
  case X_SHOOTER: shooter_parent(gb, d, p); break;
  case X_MAGNET: magnet_parent(gb, d, p); break;
  case X_HARP: harp_parent(gb, d, p); break;
  default: cape_parent(gb, d, p);
  }
  D = d;
  return true;
}

// --- the things themselves --------------------------------------------------------------------------

static void set_state(uint8_t *o, uint8_t state) { o[STATE] = state; o[SUBSTATE] = 0; }

static void show_weapon(GB *gb, uint8_t d, int which) {
  load_weapon(gb, which);
  DO(loadAttributesAndGraphicsAndIncState);
}

static void swung(GB *gb, uint8_t d, uint8_t *o) {
  DO(itemTransferKnockbackToLink);
  if (!o[STATE]) {
    show_weapon(gb, d, o[ID] == X_CANE ? W_CANE : W_ROD);
    coop_sound(gb, SND_SWORDSLASH);
    DO_A(0, itemSetAnimation);
    DO(objectSetVisible82);
    return;
  }
  if (o[ID] != X_CANE || o[STATE] != 1 || (object(gb, o[RELATED1 + 1])[ANIM_PARAMETER] & 0x1f) != 6) return;
  o[STATE] = 2;
  for (int i = FIRST_ITEM; i < ITEMS_END; i++) if (object(gb, (uint8_t)i)[ENABLED] && object(gb, (uint8_t)i)[ID] == BLOCK) object(gb, (uint8_t)i)[VAR2F] |= 0x20;           // the one before goes
  static const int8_t at[4][2] = {{-0x14, 0}, {0, 0x13}, {0x13, 0}, {0, -0x14}};
  const uint8_t *l = link_(gb);
  DO(getFreeItemSlot);
  if (!zero(gb)) return;
  uint8_t *block = object(gb, H);
  block[ENABLED] = 1;
  block[ID] = BLOCK;
  block[YH] = (uint8_t)(l[YH] + at[l[DIRECTION] & 3][0]);
  block[XH] = (uint8_t)(l[XH] + at[l[DIRECTION] & 3][1]);
  block[ZH] = l[ZH];
}

static uint8_t *collisions(GB *gb) { return &gb->wram[0][wRoomCollisions & 0xfff]; }
static uint8_t *room_layout(GB *gb) { return &gb->wram[0][wRoomLayout & 0xfff]; }
static uint16_t this_room(GB *gb) { return (uint16_t)(W8(wActiveGroup) << 8 | W8(wActiveRoom)); }

static bool block_stands(GB *gb, const uint8_t *o) { return S.room == this_room(gb) && room_layout(gb)[o[VAR32]] == BLOCK_TILE && collisions(gb)[o[VAR32]] == SOLID; }
static void block_away(GB *gb, uint8_t d, const uint8_t *o) {
  if (!block_stands(gb, o)) return;
  DO_A(o[VAR32], getTileIndexFromRoomLayoutBuffer);
  C = o[VAR32];
  DO(setTile);
}
static void block_puff(GB *gb, uint8_t d, const uint8_t *o) {
  if (!(o[VAR2F] & 0x10)) DO(objectCreatePuff);
  DO(itemDelete);
}
static bool block_fits(GB *gb, uint8_t d, const uint8_t *o) {
  if ((uint8_t)(o[ZH] - 1) < 0xfc) return false;                // high in the air
  DO(objectGetTileCollisions);
  if (!zero(gb)) return false;
  if (!(W8(wTilesetFlags) & 0x20)) return true;
  return collisions(gb)[(uint8_t)(L + 0x10)] == SOLID;          // from the side: it needs a floor
}
static void block_align(GB *gb, uint8_t d, uint8_t *o) { DO(objectCenterOnTile); o[YH] = (uint8_t)(o[YH] - 2); }
static void block_place(GB *gb, uint8_t d, uint8_t *o) {
  bool ok = block_fits(gb, d, o);
  if (ok) {
    block_align(gb, d, o);
    DO(objectGetTileAtPosition);
    SET_HL(SYM(hazardCollisionTable));
    DO(lookupCollisionTable);
    ok = !carry(gb);
  }
  if (!ok) { block_puff(gb, d, o); return; }
  DO(objectGetTileAtPosition);
  uint8_t pos = L, tile = room_layout(gb)[L];
  o[VAR32] = pos;
  B = tile;
  C = pos;
  DO(setTileInRoomLayoutBuffer);
  room_layout(gb)[pos] = BLOCK_TILE;
  collisions(gb)[pos] = SOLID;
  S.room = this_room(gb);
  S.push = 0;
  o[ZH] = 0;
  set_state(o, 3);
  o[RADIUS_Y] = o[RADIUS_X] = 4;
  o[VAR2F] &= 0xf0;
  DO_A(1, itemSetAnimation);
}
static void keep_link_out(GB *gb, uint8_t d, uint8_t *o) {
  o[RADIUS_Y] = 7;
  SET_HL(w1Link_enabled);
  DO(preventObjectHFromPassingObjectD);
}

static void block(GB *gb, uint8_t d, uint8_t *o) {
  switch (o[STATE]) {
  case 0:
    DO(itemMergeZPositionIfSidescrollingArea);
    block_align(gb, d, o);
    DO(itemLoadAttributesAndGraphics);
    DO_A(0, itemSetAnimation);
    o[STATE] = 1;
    coop_sound(gb, SND_MYSTERY_SEED);
    DO(objectSetVisible83);
    return;
  case 1:                               // it appears
    if (block_fits(gb, d, o)) keep_link_out(gb, d, o);
    DO(itemAnimate);
    if (!o[ANIM_PARAMETER]) return;
    o[FLAGS_BACKUP] = o[FLAGS] = 0x0d;
    o[TILE] = 0x36;
    o[COLLISION_TYPE] |= 0x80;
    block_place(gb, d, o);
    return;
  case 2:                               // carried and thrown
    if (!o[SUBSTATE]) {
      o[SUBSTATE] = 1;
      block_away(gb, d, o);
      DO(objectSetVisiblec1);
      DO_A(2, itemSetAnimation);
    } else if (o[SUBSTATE] == 1) {
      DO(itemUpdateDamageToApply);
      if (!carry(gb)) return;
      DO(dropLinkHeldItem);
      block_puff(gb, d, o);
    } else {
      DO(objectCheckWithinRoomBoundary);
      if (!carry(gb)) { DO(itemDelete); return; }
      DO(bombUpdateThrowingLaterally);
      if (o[VAR2F] & 0x20) { block_puff(gb, d, o); return; }
      C = o[VAR39];
      DO(itemUpdateThrowingVerticallyAndCheckHazards);
      if (carry(gb)) DO(itemDelete);
      else if (!zero(gb)) block_puff(gb, d, o);
    }
    return;
  case 3: {                             // it stands
    if (!block_stands(gb, o)) { block_puff(gb, d, o); return; }
    DO(itemUpdateDamageToApply);
    bool gone = carry(gb) || o[VAR2F] & 0x20 || W8(wActiveTilePos) == o[VAR32];
    if (W8(wTilesetFlags) & 0x20 && collisions(gb)[(uint8_t)(o[VAR32] + 0x10)] != SOLID) gone = true;
    if (gone) { block_away(gb, d, o); block_puff(gb, d, o); return; }
    const uint8_t *l = link_(gb);
    static const uint8_t keys[4] = {JOY_UP, JOY_RIGHT, JOY_DOWN, JOY_LEFT};
    static const int8_t to[4][2] = {{-1, 0}, {0, 1}, {1, 0}, {0, -1}};
    int f = l[DIRECTION] & 3, y = o[YH] + 2 - l[YH], x = o[XH] - l[XH], along = y * to[f][0] + x * to[f][1], across = abs(y * to[f][1] + x * to[f][0]);
    if (W8(wGameKeysPressed) & keys[f] && along > 0 && along < 18 && across < 9 && !W8(wLinkInAir) && !W8(wLinkGrabState)) S.push++; else S.push = 0;
    if (S.push < 20) { DO(objectAddToGrabbableObjectBuffer); return; }
    S.push = 0;
    set_state(o, 4);
    o[DIRECTION] = (uint8_t)f;
    o[ANGLE] = (uint8_t)(f * 8);
    o[SPEED] = SPEED_80;
    o[COUNTER1] = 0x20;
    coop_sound(gb, SND_MOVEBLOCK);
    block_away(gb, d, o);
  }
    // fall through
  default:                              // pushed
    DO(itemUpdateDamageToApply);
    if (carry(gb) || o[VAR2F] & 0x20) { block_puff(gb, d, o); return; }
    DO(objectApplySpeed);
    keep_link_out(gb, d, o);
    o[RADIUS_Y] = o[RADIUS_X] = 4;
    if (!--o[COUNTER1]) block_place(gb, d, o);
  }
}

static void retract(uint8_t *o) { o[COLLISION_TYPE] &= 0x7f; set_state(o, 2); }
static void lock(GB *gb, bool on) { W8(wDisableLinkCollisionsAndMenu) = on ? 0xff : 0; S.locked = on; }

static void swap_over(GB *gb) {         // also when it ends before its time: Link comes down
  if (S.swap.on) link_(gb)[ZH] = 0;
  S.swap.on = false;
  lock(gb, false);
}

static void hook_sound(GB *gb, const uint8_t *o) { if (!(o[COUNTER1] & 3)) coop_sound(gb, SND_BOOMERANG); }

// What the hook holds and Link change places: both rise, are where the other was, and come down.
static bool swap_begin(GB *gb, uint8_t *o, uint8_t enemy, int y, int x) {
  const uint8_t *l = link_(gb);
  if (!coop_can_stand(gb, y, x)) return false;
  S.swap.on = true;
  S.swap.t = 0;
  S.swap.enemy = enemy;
  S.swap.link_y = l[YH]; S.swap.link_x = l[XH];
  S.swap.to_y = (uint8_t)y; S.swap.to_x = (uint8_t)x;
  set_state(o, 4);
  o[COLLISION_TYPE] &= 0x7f;
  lock(gb, true);
  coop_sound(gb, SND_SWITCH2);
  return true;
}

static void swap_step(GB *gb, uint8_t d, uint8_t *o) {
  uint8_t *l = link_(gb), *q = S.swap.enemy ? &gb->wram[1][(S.swap.enemy & 15) << 8 | 0x80] : NULL;
  if (!S.swap.on || (q && !q[ENABLED])) { swap_over(gb); DO(itemDelete); return; }
  int t = ++S.swap.t;
  bool over = t >= RISE;
  uint8_t z = (uint8_t)-(over ? 2 * RISE - t : t);
  if (t == RISE) l[DIRECTION] ^= 2;
  l[YH] = over ? S.swap.to_y : S.swap.link_y;
  l[XH] = over ? S.swap.to_x : S.swap.link_x;
  l[Y] = l[X] = 0;
  l[ZH] = z;
  uint8_t *held = q ? q : o;
  held[YH] = over ? S.swap.link_y : S.swap.to_y;
  held[XH] = over ? S.swap.link_x : S.swap.to_x;
  held[ZH] = z;
  if (q) q[STUN] = 20;
  if (t < 2 * RISE) return;
  swap_over(gb);
  if (!q) {
    SET_HL(SYM(itemMakeInteractionForBreakableTile));
    E = SYMBANK(itemMakeInteractionForBreakableTile);
    D = d;
    // interBankCall takes the bank in E, the object stays in D
    DO(interBankCall);
  }
  DO(itemDelete);
}

static uint8_t hooked_enemy(GB *gb, const uint8_t *o) {
  for (int i = 0; i < 16; i++) {
    const uint8_t *q = &gb->wram[1][i << 8 | 0x80];
    if (light_enemy(q) && abs(q[YH] - o[YH]) < 10 && abs(q[XH] - o[XH]) < 10) return (uint8_t)(0xd0 | i);
  }
  return 0;
}

static void hook_item(GB *gb, uint8_t d, uint8_t *o) {
  W8(wDisableRingTransformations) = 8;
  switch (o[STATE]) {
  case 0: {
    load_weapon(gb, W_HOOK);
    static const int8_t at[4][2] = {{1, 0}, {3, 1}, {1, 0}, {3, -1}};
    int f = o[DIRECTION] & 3;
    o[YH] = (uint8_t)(o[YH] + at[f][0]);
    o[XH] = (uint8_t)(o[XH] + at[f][1]);
    DO(objectSetVisible82);
    DO(loadAttributesAndGraphicsAndIncState);
    bool far = level_of(X_HOOK) >= 2;
    o[SPEED] = far ? SPEED_300 : SPEED_200;
    o[COUNTER1] = far ? 0x26 : 0x29;
    o[VAR2F] = 1;
    o[ANGLE] = (uint8_t)(f * 8);
    DO_A(f + 2, itemSetAnimation);
    return;
  }
  case 1: {
    // Holodrum's enemies have never heard of the hook: whether it has one is found out here
    uint8_t enemy = hooked_enemy(gb, o);
    if (enemy || o[VAR2A]) {
      uint8_t *q = &gb->wram[1][(enemy & 15) << 8 | 0x80];
      if (enemy && swap_begin(gb, o, enemy, q[YH], q[XH])) { DO(objectSetInvisible); return; }
      if (enemy) q[STUN] = 60;
      retract(o);
      return;
    }
    if (o[VAR2F] & 0x20) { DO(itemDelete); return; }
    if (!--o[COUNTER1]) { retract(o); return; }
    DO(objectCheckWithinRoomBoundary);
    if (!carry(gb)) { retract(o); return; }
    DO(objectCheckTileCollision_allowHoles);
    bool hit = carry(gb);
    if (hit) { DO(itemCheckCanPassSolidTile); hit = !zero(gb); }
    if (!hit) {
      if (!(o[VAR2F] & 8)) {
        DO(getFreeItemSlot);
        if (zero(gb)) { uint8_t *c = object(gb, H); c[ENABLED] = 1; c[ID] = CHAIN; o[VAR2F] |= 8; }
      }
      hook_sound(gb, o);
      DO(objectApplySpeed);
      return;
    }
    DO(objectCreateClinkInteraction);
    DO_A(0x80 | HOOK_BREAKS, itemTryToBreakTile);               // asks only
    if (!carry(gb)) { retract(o); return; }
    set_state(o, 3);
    o[COLLISION_TYPE] &= 0x7f;
    return;
  }
  case 2:
    if (o[SUBSTATE]) {
      const uint8_t *l = link_(gb);
      o[YH] = l[YH]; o[XH] = l[XH];
      if (!--o[COUNTER1]) DO(itemDelete);
      return;
    }
    o[COUNTER1]--;
    hook_sound(gb, o);
    DO(objectGetAngleTowardLink);
    o[ANGLE] = A;
    DO(objectApplySpeed);
    if (abs(o[YH] - link_(gb)[YH]) >= 8 || abs(o[XH] - link_(gb)[XH]) >= 8) return;
    o[SUBSTATE] = 1;
    o[COUNTER1] = 3;
    o[VAR2F] |= 0x10;
    DO(objectSetInvisible);
    return;
  case 3: {                             // it has bitten into something
    if (o[VAR2F] & 0x20) { DO(itemDelete); return; }
    if (!(o[ANIM_PARAMETER] & 0x80)) { DO(itemAnimate); return; }
    DO_A(HOOK_BREAKS, itemTryToBreakTile);
    if (!carry(gb)) { retract(o); return; }
    uint8_t pos = H8(hFF93), tile = H8(hFF92);
    o[VAR03] = H8(hFF8E);
    DO_A(tile, itemMimicBgTile);
    DO(objectSetVisiblec2);
    if (!swap_begin(gb, o, 0, (pos & 0xf0) + 8, (pos << 4 & 0xf0) + 8)) { DO(itemDelete); return; }
    o[SUBID] = 1;
    return;
  }
  default: swap_step(gb, d, o);
  }
}

static void chain(GB *gb, uint8_t d, uint8_t *o) {
  if (o[STATE]) return;
  DO(itemLoadAttributesAndGraphics);
  o[STATE] = 1;
  o[COUNTER1] = 3;
  DO_A(0, itemSetAnimation);
  DO(objectSetVisible83);
}

// --- what the seed shooter shoots -------------------------------------------------------------------

static bool shot(const uint8_t *o) { return game_seasons && o[ID] >= EMBER_SEED && o[ID] < EMBER_SEED + SEED_KINDS && o[SUBID] == SHOT; }

// What a seed is there for, bushes and trees that burn and torches, it does not bounce off. Labrynna's table, with Holodrum's tiles.
static bool seed_takes(GB *gb, uint8_t tile) {
  static const uint8_t burns[] = {0xc3, 0xc4, 0xc5, 0xc6, 0xc7, 0xc8, 0xc9, 0xca, 0xcb, 0xd8, 0xe5};
  enum { SUBROSIA = 1, MAKU_TREE, DUNGEONS = 4, TORCH = 0x08, LIT_TORCH };
  uint8_t place = W8(wActiveCollisions);
  if (place == DUNGEONS) return tile == TORCH || tile == LIT_TORCH;
  return place <= MAKU_TREE && place != SUBROSIA && memchr(burns, tile, sizeof burns);
}

// Whether there is something in its way at that place: walls, but not ledges it may pass at its height
static bool seed_blocked(GB *gb, uint8_t d, const uint8_t *o, int dy, int dx) {
  SET_BC((uint8_t)(o[YH] + dy) << 8 | (uint8_t)(o[XH] + dx));
  DO(checkTileCollisionAt_allowHoles);
  if (!carry(gb)) return false;
  SET_BC((uint8_t)(o[YH] + dy) << 8 | (uint8_t)(o[XH] + dx));
  DO(getTileAtPosition);
  E = A;
  if (seed_takes(gb, E)) return false;          // it goes on until it is there
  B = o[ANGLE];
  DO(checkTileIsPassableFromDirection);
  if (!carry(gb)) return true;
  return !zero(gb) && (uint8_t)(o[VAR3E] + A) & 0x80;
}

// True: it goes off here.
static bool seed_bounces(GB *gb, uint8_t d, uint8_t *o) {
  DO(objectGetTileAtPosition);
  if (seed_takes(gb, A)) return true;
  bool up_down, sideways;
  if (o[ANGLE] & 4) {
    int dy = o[ANGLE] < 8 || o[ANGLE] >= 0x18 ? -4 : 3, dx = o[ANGLE] < 0x10 ? 3 : -4;
    up_down = seed_blocked(gb, d, o, dy, 0);
    sideways = seed_blocked(gb, d, o, 0, dx);
    DO(itemCheckCanPassSolidTile);              // it remembers what it is over
    if (!up_down && !sideways) return false;
  } else {
    DO(objectCheckTileCollision_allowHoles);
    if (!carry(gb)) return false;
    DO(itemCheckCanPassSolidTile);
    if (zero(gb)) return false;
    up_down = sideways = true;
  }
  o[KNOCKBACK] = 0;
  if (!--o[VAR34]) return true;
  uint8_t a = o[ANGLE];
  if (up_down && sideways) a ^= 0x10;
  else a = (uint8_t)((up_down ? 0x10 - a : -a) & 0x1f);
  o[ANGLE] = a;
  return false;
}

static void seed_goes_off(GB *gb, uint8_t d, uint8_t *o) {
  static const struct { uint8_t flags, tile, frames, sound; } as[SEED_KINDS] = {
    {0x0a, 0x06, 0x3a, SND_LIGHT_TORCH}, {0x0b, 0x10, 0x3c, SND_SCENT}, {0x09, 0x18, 0, SND_LIGHT_TORCH}, {0x09, 0x28, 0x1e, SND_GALE_SEED}, {0x08, 0x18, 0, SND_MYSTERY_SEED}};
  enum { EMBER, SCENT, PEGASUS, GALE, MYSTERY, BREAKS_GALE = 0x0d };
  int kind = o[ID] - EMBER_SEED;
  DO(itemAnimate);
  if (kind == GALE) { DO_A(BREAKS_GALE, itemTryToBreakTile); o[COLLISION_TYPE] &= 0x7f; }
  else if (kind != EMBER) o[COLLISION_TYPE] = 0;
  set_state(o, 3);
  o[FLAGS_BACKUP] = o[FLAGS] = as[kind].flags;
  o[TILE] = as[kind].tile;
  o[COUNTER1] = as[kind].frames;
  coop_sound(gb, as[kind].sound);
  if (kind != SCENT && kind != PEGASUS) DO(objectSetVisible82);
}

static void seed_flies(GB *gb, uint8_t d, uint8_t *o) {
  if (!o[STATE]) {
    static const int8_t from[8][2] = {{-14, -4}, {-4, 11}, {5, 12}, {9, 11}, {13, 3}, {10, -8}, {5, -13}, {-8, -8}};
    enum { MYSTERY = 0x24, AS_EMBER = 0x9b };
    DO(itemLoadAttributesAndGraphics);
    DO_A(0, itemSetAnimation);
    DO(objectSetVisiblec1);
    o[STATE] = 1;
    o[SPEED_Z] = 0xe0;
    o[SPEED_Z + 1] = 0xff;
    o[VAR34] = BOUNCES;
    const int8_t *at = from[o[ANGLE] >> 2 & 7];
    o[YH] = (uint8_t)(o[YH] + at[0]);
    o[XH] = (uint8_t)(o[XH] + at[1]);
    o[ZH] -= 2;
    W8(wIsSeedShooterInUse)++;
    o[SPEED] = SPEED_300;
    if (o[ID] == MYSTERY) {                     // what it will be to an enemy
      DO(getRandomNumber_noPreserveVars);
      o[VAR03] = A & 3;
      o[COLLISION_TYPE] = (uint8_t)(AS_EMBER + o[VAR03]);
    }
    return;
  }
  DO(itemUpdateDamageToApply);
  if (seed_bounces(gb, d, o)) { seed_goes_off(gb, d, o); return; }
  DO(objectCheckWithinRoomBoundary);
  if (carry(gb)) DO(objectApplySpeed);
  else DO(seedItemDelete);
}

bool cross_item(GB *gb) {
  uint8_t d = D, *o = object(gb, d), id = o[ID];
  if (shot(o) && (!o[STATE] || (o[STATE] == 1 && !o[VAR2A]))) {         // that it hit someone, and what comes after, is as with the slingshot's
    seed_flies(gb, d, o);
    D = d;
    return true;
  }
  if (!(foreign(id) && id != X_HARP) && !(game_seasons && (id == CHAIN || id == BLOCK))) return false;
  switch (id) {
  case X_CANE: case X_ROD: swung(gb, d, o); break;
  case X_HOOK: hook_item(gb, d, o); break;
  case CHAIN: chain(gb, d, o); break;
  case BLOCK: block(gb, d, o); break;
  case X_SLINGSHOT:
    if (o[STATE]) break;
    show_weapon(gb, d, W_SLINGSHOT);
    o[FLAGS_BACKUP] = o[FLAGS] = (uint8_t)(level_of(X_SLINGSHOT) | 8);
    DO(objectSetVisible81);
    break;
  case X_SHOOTER:
    if (o[STATE]) break;
    show_weapon(gb, d, W_SHOOTER);
    o[VAR30] = 0xff;
    DO(objectSetVisible81);
    break;
  case X_MAGNET:
    if (!o[STATE]) { show_weapon(gb, d, W_MAGNET); DO(objectSetVisible81); }
    o[FLAGS_BACKUP] = o[FLAGS] = S.repels ? 0x0d : 0x0c;
    break;
  default: DO(itemDelete);
  }
  D = d;
  return true;
}

bool cross_item_post(GB *gb) {
  uint8_t d = D, *o = object(gb, d), id = o[ID];
  if (foreign(id) && (id == X_CANE || id == X_ROD)) {
    if (o[RELATED1 + 1] >= PARENT && o[RELATED1 + 1] < WEAPON) object(gb, o[RELATED1 + 1])[ANIM_PARAMETER] &= (uint8_t)~0x40;     // it cuts nothing
    return false;                       // the rest is as with a sword
  }
  if (game_seasons && id == X_SHOOTER) {
    const uint8_t *l = link_(gb), *p = object(gb, PARENT);
    DO(cpRelatedObject1ID);
    if (!zero(gb)) DO(itemDelete);
    else {
      o[RADIUS_Y] = o[RADIUS_X] = 0;
      o[YH] = l[YH]; o[XH] = l[XH]; o[ZH] = l[ZH];
      if (o[RELATED1 + 1] >= PARENT && o[RELATED1 + 1] < WEAPON) p = object(gb, o[RELATED1 + 1]);
      if (o[VAR30] != p[ANGLE]) { o[VAR30] = p[ANGLE]; DO_A(p[ANGLE], itemSetAnimation); }
    }
    D = d;
    return true;
  }
  if (!game_seasons || (id != X_HOOK && id != CHAIN)) return false;
  uint8_t *hook = object(gb, WEAPON);
  if (id == X_HOOK) {
    DO(cpRelatedObject1ID);
    if (!zero(gb) && o[STATE] < 4) DO(itemDelete);
  } else if (hook[ID] != X_HOOK || !hook[ENABLED] || hook[VAR2F] & 0x10 || hook[STATE] == 4) DO(itemDelete);
  else {
    const uint8_t *l = link_(gb);
    o[ZH] = hook[ZH];
    if (!--o[COUNTER1]) o[COUNTER1] = 3;
    o[YH] = (uint8_t)(l[YH] + (hook[YH] - l[YH]) / 4 * o[COUNTER1] + 3);
    o[XH] = (uint8_t)(l[XH] + (hook[XH] - l[XH]) / 4 * o[COUNTER1]);
  }
  D = d;
  return true;
}

// --- after each frame -------------------------------------------------------------------------------

enum { ICON_TILES = 0x780 };
// The picture of what is in our hand, in the place the game has one for its own.
static void icon(GB *gb, int hand, const CrossHand *h) {
  const Picture *p = picture_in_hand(!game_seasons, h->item, h->level);
  uint8_t *v = &gb->wram[0][(hand == HAND_A ? wAItemTreasure : wBItemTreasure) & 0xfff];       // treasure, two attributes, the second half's place, what is counted
  uint8_t with[PICTURE_BYTES], palette[2];
  int kind = seed_kind(gb);             // what is shot; with none left the one that is chosen, and 00
  if (kind < 0) kind = W8(wShooterSelectedSeeds) < SEED_KINDS ? W8(wShooterSelectedSeeds) : 0;
  bool seeds = picture_with_seeds(!game_seasons, h->item, h->level, kind, with, palette);
  if (!p && !seeds) return;
  const uint8_t *tiles = seeds ? with : p->tiles;
  v[0] = 0;
  v[1] = (uint8_t)(8 | (seeds ? palette[0] : p->palette));
  v[2] = (uint8_t)(8 | (seeds ? palette[1] : p->palette));
  v[3] = 8;
  v[4] = 0xff;
  memcpy(&gb->vram[1][ICON_TILES + (hand == HAND_A ? 0x40 : 0)], tiles, PICTURE_BYTES);
  memcpy(&gb->wram[4][(w4ItemIconGfx & 0xfff) + (hand == HAND_A ? 0x40 : 0)], tiles, PICTURE_BYTES);
  // the sprites are only written anew when the bar is
  uint8_t *oam = &gb->wram[0][(wOam & 0xfff) + (hand == HAND_A ? 8 : 0)], tile = (uint8_t)(hand == HAND_A ? 0x7c : 0x78);
  if (oam[2] != tile || oam[6] != tile + 2) return;
  oam[3] = v[1];
  oam[7] = v[2];
  oam[5] = (uint8_t)(oam[1] + 8);
  int column = hand == HAND_A ? 7 - (W8(wcbe8) & 1) : 2;        // the bar lets sprites through there
  for (int i = 0; i < 4; i++) gb->vram[1][0x1fc0 + (i / 2) * 32 + column - i % 2] = gb->wram[4][(w4StatusBarAttributeMap & 0xfff) + (i / 2) * 32 + column - i % 2] = 0;
  // below the seeds how many there are; beside anything else nothing, whatever the game had there before
  for (int i = 0; i < 2; i++) {
    int at = 32 + column + i, left = seeds ? seeds_left(gb, kind) : 0;
    uint8_t *bar = &gb->wram[4][w4StatusBarTileMap & 0xfff];
    uint8_t digit = seeds ? (uint8_t)(0x10 + (i ? left & 15 : left >> 4)) : bar[at - 32];           // the place above is empty
    bar[at] = gb->vram[0][0x1fc0 + at] = digit;
    if (seeds) gb->wram[4][(w4StatusBarAttributeMap & 0xfff) + at] = gb->vram[1][0x1fc0 + at] = 0x80;
  }
}

bool cross_picture(GB *gb, int hand, uint8_t tiles[64], uint8_t palette[2], int *count) {
  const CrossHand *h = &hands()[hand];
  if (!h->item) return false;
  const Picture *p = picture_in_hand(!game_seasons, h->item, h->level);
  int kind = seed_kind(gb);
  if (kind < 0) kind = W8(wShooterSelectedSeeds) < SEED_KINDS ? W8(wShooterSelectedSeeds) : 0;
  *count = -1;
  if (picture_with_seeds(!game_seasons, h->item, h->level, kind, tiles, palette)) { int left = seeds_left(gb, kind); *count = (left >> 4) * 10 + (left & 15); return true; }
  if (!p) return false;
  memcpy(tiles, p->tiles, PICTURE_BYTES);
  palette[0] = palette[1] = p->palette;
  return true;
}

void cross_bar_anew(GB *gb) {
  W8(wLoadedItemGraphic1) = W8(wLoadedItemGraphic2) = 0;
  W8(wStatusBarNeedsRefresh) = 0xff;
  if (!W8(wPaletteThread_mode)) H8(hDirtySprPalettes) = 0xff;           // a fade writes them by itself
}

void cross_frame(GB *gb, bool on) {
  if (S.locked && (object(gb, WEAPON)[ID] != X_HOOK || !object(gb, WEAPON)[ENABLED])) swap_over(gb);
  // Saves of 1.3.3 and before can hold a number here that stands for no graphics: reloadObjectGfx would take rubbish for them and
  // write it over the pictures in the status bar.
  if (W8(wLoadedItemGraphic1) == 0xff) W8(wLoadedItemGraphic1) = 0;
  if (W8(wLoadedItemGraphic2) == 0xff) W8(wLoadedItemGraphic2) = 0;
  if (!loadout_file_running(gb)) return;
  for (int i = 0; i < 16; i++) {        // seeds that are under way get the way they were aimed
    if (!S.set[i]) continue;
    uint8_t *o = &gb->wram[1][i << 8];
    if (o[ENABLED] && !o[STATE] && S.set[i] < 8) { S.set[i]++; continue; }
    if (o[ENABLED] && o[STATE] == 1) o[ANGLE] = S.angle[i];
    S.set[i] = 0;
  }
  for (int hand = 0; hand < HANDS; hand++) {
    CrossHand *h = &hands()[hand];
    if (h->item && (!on || (hand == HAND_A ? W8(wInventoryA) : W8(wInventoryB)))) { *h = (CrossHand){0}; W8(wStatusBarNeedsRefresh) |= 1; }           // the game put its own there
    if (h->item) icon(gb, hand, h);
  }
}
