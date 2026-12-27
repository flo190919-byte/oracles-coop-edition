#include "game/story.h"
#include "game/coop.h"
#include "game/coop_world.h"
#include "game/game.h"
#include "game/loadout.h"
#include "game/rando.h"
#include "game/rush.h"
#include <stdio.h>
#include <string.h>

// What the scenes leave behind. FLAG: one of wGlobalFlags. ROOM: bits of a room, by the page of the room flags (0 and 1 the overworlds and their
// houses, 2 and 3 the groups 4 and 5). gives: what Link gets in that scene and nowhere else, not even in a randomizer.
typedef struct { uint16_t what; uint8_t bits, gives; } Seen;
#define FLAG(n) {(n), 0, 0}
#define FLAG_AND(n, item) {(n), 0, (item)}
#define ROOM(page, room, bits) {(page) << 8 | (room), (bits), 0}

enum { CROWN_KEY = 0x43, LIBRARY_KEY = 0x46, EYEBALL = 0x4f, MAKU_SEED = 0x36, INTRO_DONE = 0x0a,
       TREE_GONE = 0x0c, NAYRU_SAVED = 0x11, TREE_SAVED = 0x12, TWINROVA_SEEN = 0x13, NAYRU_BEATEN = 0x19, NUT_PLACED = 0x29,
       TREE = 0x38, BELOW_TREE = 0x48, SHIP_EYE = 0xba, STAGE_SAVED = 2, STAGE_SEED = 0x0e, STAGE_AFTER = 0x0f };

// New ones go to the end: the places are what the players tell each other.
static const Seen ages[] = {
  FLAG(TREE_GONE), FLAG(NAYRU_SAVED), FLAG(TREE_SAVED), FLAG(TWINROVA_SEEN), FLAG(NAYRU_BEATEN), FLAG(0x1a), FLAG(0x0e), FLAG(0x2b),   // the keep is destroyed; the fairies' game, the forest
  FLAG(0x25), FLAG(0x27), FLAG(NUT_PLACED), FLAG_AND(0x2f, CROWN_KEY), FLAG_AND(0x30, LIBRARY_KEY), FLAG(0x31), FLAG(0x32), FLAG(0x33),        // the bridge, King Zora, the nut, the elder, the clean sea, Ralph
  ROOM(1, SHIP_EYE, 0x80), FLAG_AND(0x34, EYEBALL), FLAG_AND(0x35, MAKU_SEED), FLAG(0x39), FLAG(0x3a), FLAG(0x3c), FLAG(0x3d), FLAG(0x3e), FLAG(0x3f),                      // the ship's eye, the pirates, the seed, Zelda and Vire, the Maku Tree's advice
  FLAG(0x40), FLAG(0x41), FLAG(0x45),                                                                                                                   // Ralph at the portal, the first steps in the past, Ralph at the tower
  ROOM(0, 0x03, 0x40), ROOM(0, 0x0a, 0x40), ROOM(0, 0x3a, 0x40), ROOM(0, 0x8d, 0x40), ROOM(0, 0x83, 0x40), ROOM(0, 0x90, 0x40), ROOM(0, 0xba, 0x40),   // the Maku Tree's voice
  ROOM(1, 0x5c, 0x40), ROOM(1, 0x83, 0x40), ROOM(1, 0x0f, 0x40), ROOM(1, 0x76, 0x01),
  ROOM(0, 0x83, 0x80), ROOM(0, 0x73, 0x80),             // the second dungeon falls in
  ROOM(0, 0x6a, 0x40), ROOM(0, 0x7a, 0x40), ROOM(0, 0x59, 0x80), ROOM(0, 0x39, 0x40), ROOM(0, TREE, 0x80),            // Impa, her stone, Veran takes Nayru, the tree's own story
  ROOM(1, 0x46, 0x40), ROOM(1, 0x97, 0x40), ROOM(2, 0xfe, 0x40), ROOM(2, 0xfc, 0x80),         // Ralph, and the end of the Black Tower
  ROOM(1, 0xa8, 0x40), ROOM(1, 0xaa, 0x40),                                // the raft, the Tokays
  ROOM(2, 0xe6, 0x40), ROOM(3, 0xef, 0x40), ROOM(3, 0xe7, 0x40),                                // Vire
  ROOM(0, 0x09, 0x01),
}, seasons[] = {
  FLAG(0x0d), FLAG(0x13), FLAG(0x15), FLAG(0x16), FLAG(0x17), FLAG_AND(0x19, MAKU_SEED), FLAG(0x1b),            // the autumn temple, the pirates, the volcano, the keep, their ship, the seed, the ghost pirate
  FLAG(0x1c), FLAG(0x1d), FLAG(0x1e), FLAG(0x1f), FLAG(0x20), FLAG(0x22), FLAG(0x23), FLAG(0x26),               // the witches, Zelda, the flames, Impa, Vire
  FLAG(0x27), FLAG(0x29), FLAG(0x2a), FLAG(0x2d),
  ROOM(0, 0x96, 0x40), ROOM(0, 0x8d, 0x40), ROOM(0, 0x60, 0x40), ROOM(0, 0x1d, 0x40), ROOM(0, 0x8a, 0x40), ROOM(0, 0x00, 0x40), ROOM(0, 0xd0, 0x40), // the Maku Tree's voice
  ROOM(1, 0x00, 0x40), ROOM(1, 0x2a, 0x40), ROOM(0, 0xd9, 0x80),                                // and her gate
  ROOM(0, 0x96, 0x80), ROOM(0, 0x81, 0x80), ROOM(0, 0x0d, 0x80), ROOM(0, 0x63, 0x80),           // the keyholes, the four jewels
  ROOM(0, 0x98, 0x40), ROOM(0, 0xb6, 0x40), ROOM(0, 0x5b, 0x40), ROOM(0, 0x5c, 0x40),           // Din, Impa, the keep
  ROOM(0, 0xfc, 0xc0), ROOM(0, 0xe2, 0x40), ROOM(1, 0x29, 0x40), ROOM(2, 0xef, 0xc0),           // the desert's gate, the ship, the temple, the Subrosian at the eighth
  ROOM(0, 0xe9, 0x40), ROOM(0, 0x9b, 0x40), ROOM(0, 0x71, 0x40),                                // Sokra
};
enum { BYTES = 10, AGES_SEEN = sizeof ages / sizeof *ages, SEASONS_SEEN = sizeof seasons / sizeof *seasons };
_Static_assert(AGES_SEEN <= BYTES * 8 && SEASONS_SEEN <= BYTES * 8, "one event for each world");

// What anyone in the run has seen, of both worlds: only ever more. An event is all of a world, so none can be missed.
typedef struct { uint8_t seen[BYTES], stage, advice[2]; } Story;        // stage and advice: how far the Maku Tree of Ages is, and what she says on the map
static Story known[2];
static bool told[2];
static uint32_t told_to;
static uint32_t run;                    // the run it is about

void story_clear(void) {
  memset(known, 0, sizeof known);
  memset(told, 0, sizeof told);
  told_to = 0;
  run = rando_id();
}

static bool has(const Story *s, int i) { return s->seen[i / 8] >> i % 8 & 1; }

static uint8_t *place(GB *gb, const Seen *s, uint8_t *bits) {
  if (s->bits) { *bits = s->bits; return &gb->wram[0][0x700 + s->what]; }
  *bits = (uint8_t)(1u << s->what % 8);
  return &gb->wram[0][(wGlobalFlags & 0xfff) + s->what / 8];
}
static bool flag(GB *gb, int n) { return gb->wram[0][(wGlobalFlags & 0xfff) + n / 8] >> n % 8 & 1; }

static bool join(Story *to, const Story *from) {
  Story was = *to;
  for (int i = 0; i < BYTES; i++) to->seen[i] |= from->seen[i];
  if (from->stage > to->stage) { to->stage = from->stage; memcpy(to->advice, from->advice, sizeof to->advice); }
  return memcmp(&was, to, sizeof was) != 0;
}

static bool tell(int w) {
  const Story *s = &known[w];
  uint8_t e[NET_EVENT_BYTES] = {E_STORY, (uint8_t)w, (uint8_t)run, (uint8_t)(run >> 8)};
  memcpy(e + 4, s->seen, BYTES);
  e[14] = s->stage; e[15] = s->advice[0]; e[16] = s->advice[1];
  return net_send_event(e);
}

void story_event(const uint8_t e[NET_EVENT_BYTES], int from) {
  if (e[0] != E_STORY || from < 1 || from > NET_PLAYERS || e[1] > 1 || !rando_on() || (e[2] | e[3] << 8) != (uint16_t)rando_id()) return;
  if (run != rando_id()) story_clear();
  Story s = {.stage = e[14] > STAGE_AFTER ? 0 : e[14], .advice = {e[15], e[16]}};
  memcpy(s.seen, e + 4, BYTES);
  join(&known[e[1]], &s);               // not told on: whoever told it tells it to all
}

static Story look(GB *gb, const Seen *list, int n) {
  Story s = {0};
  for (int i = 0; i < n; i++) {
    uint8_t bits, *at = place(gb, &list[i], &bits);
    if ((*at & bits) != bits) continue;
    // with Nayru beaten the story goes on to the next scene at once, where she is free and gives her song
    if (list == ages && list[i].what == NAYRU_BEATEN && !list[i].bits && !flag(gb, NAYRU_SAVED)) continue;
    s.seen[i / 8] |= (uint8_t)(1u << i % 8);
  }
  if (list == ages && flag(gb, TREE_SAVED)) {
    s.stage = W8(wMakuTreeState);
    if (s.stage == STAGE_SEED) s.stage--;       // that is set with the essences (rando.c)
    if (s.stage > STAGE_AFTER) s.stage = STAGE_AFTER;
    s.advice[0] = W8(wMakuMapTextPresent);
    s.advice[1] = W8(wMakuMapTextPast);
  }
  return s;
}

static void see(GB *gb, const Story *s, const Seen *list, int n) {
  int news = 0;
  bool saved = list == ages && flag(gb, TREE_SAVED), nut = list == ages && flag(gb, NUT_PLACED);
  for (int i = 0; i < n; i++) {
    uint8_t bits, *at = place(gb, &list[i], &bits);
    if (!has(s, i) || (*at & bits) == bits) continue;
    *at |= bits;
    news++;
    uint8_t t = list[i].gives;
    if (t == EYEBALL && gb->wram[0][0x800 + SHIP_EYE] & 0x80) continue;         // it is where it belongs
    if (t && !(gb->wram[0][(wObtainedTreasureFlags & 0xfff) + t / 8] >> t % 8 & 1)) coop_world_give(gb, t, 0, 0xff);
  }
  if (list == ages) {
    uint8_t *rooms = &gb->wram[0][0x700], *past = &gb->wram[0][0x800];
    if (flag(gb, TREE_SAVED)) {
      if (!saved) { rooms[TREE] &= (uint8_t)~1; past[TREE] |= 0x80; past[BELOW_TREE] |= 1; }      // she stands there again, her gate is open
      uint8_t stage = s->stage < STAGE_SAVED ? STAGE_SAVED : s->stage;
      if (W8(wMakuTreeState) < stage) {
        W8(wMakuTreeState) = stage;
        W8(wMakuMapTextPresent) = s->advice[0];
        W8(wMakuMapTextPast) = s->advice[1];
        news++;
      }
    } else if (flag(gb, TREE_GONE)) {
      rooms[TREE] |= 1;
      if (!W8(wMakuTreeState)) W8(wMakuTreeState) = 1;
    }
    if (!nut && flag(gb, NUT_PLACED)) for (int r = 0x02; r <= 0x14; r = r == 0x04 ? 0x12 : r + 1) rooms[r] |= 1;       // Symmetry City as it was
  }
  if (news) fprintf(stderr, "story: %d scenes the others have seen are over here as well\n", news);
}

void story_frame(GB *gb, bool shared) {
  if (!shared || !rando_on() || rando_run()->mode != RANDO_SHARED || rush_on() || !loadout_file_running(gb) || !coop_anyone()) { told_to = 0; return; }
  if (run != rando_id()) story_clear();
  int g = game_seasons ? 1 : 0;
  const Seen *list = g ? seasons : ages;
  int n = g ? SEASONS_SEEN : AGES_SEEN;
  // between two scenes: what is set in the middle of one is not over yet
  if (threads_parked(gb) && loadout_can_give(gb) && !W8(wDisabledObjects) && !W8(wMenuDisabled) && flag(gb, INTRO_DONE)) {
    Story here = look(gb, list, n);
    if (join(&known[g], &here)) told[g] = false;
    if (memcmp(&known[g], &here, sizeof here)) see(gb, &known[g], list, n);
  }
  uint32_t there = 0;
  for (int i = 1; i <= NET_PLAYERS; i++) if (gRemote[i].there && gRemote[i].now.in_game && gRemote[i].now.run == rando_id()) there |= 1u << i;
  if (there & ~told_to) told[0] = told[1] = false;
  told_to = there;
  static const Story nothing;
  for (int w = 0; there && w < 2; w++) if (!told[w] && memcmp(&known[w], &nothing, sizeof nothing)) told[w] = tell(w);
}
