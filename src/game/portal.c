#include "game/portal.h"
#include "game/rescue.h"
#include "game/coop.h"
#include "game/game.h"
#include "game/loadout.h"
#include "game/texts.h"
#include "hooks/hooks.h"
#include <string.h>

// Who takes Link to the other world stands on the left in Vasu's shop: Nayru in Lynna City, Din in Horon Village. The past of Lynna has no such
// shop, so there Nayru stands on the green beside the village street, too.
// Their own objects belong to scenes, so it is one of the game's people whose script only says a text when
// asked, with a text of ours and an Oracle's looks.
enum { BESIDE = 0x51 };                 // positions as $yx
static const struct { uint8_t group, room, at; } spots[2][2] = {{{2, 0xee, 0x31}, {1, 0x57, 0x48}}, {{3, 0x91, 0x31}, {0}}};
enum { MUSTACHE_MAN = 0x42, WISE_MAN = 0x38, NAYRU = 0x36, DIN = 0xa5 };
enum { FACING_DOWN = 2 };                // the animation of either; also a subid of Din's that has her picture
enum { O_ON, O_ID, O_SUBID, O_STATE = 4, O_Y = 0x0b, O_X = 0x0d, O_TEXT = 0x32 };                // in an interaction
enum { INTRO_DONE = 0x0a, SND_WARP_START = 0x95, SOLID = 0x0f, TEXT = 0x7f00, ITEM_TEXT = 0x7f01 };

static bool asked;                      // our text box is up
static const uint8_t *drawn_from;       // the ROM her pictures are read from

// Where she stands in this room, 0: nowhere.
static uint8_t her_place(GB *gb) {
  for (int i = 0; i < 2; i++) if (spots[game_seasons ? 1 : 0][i].at && spots[game_seasons ? 1 : 0][i].group == W8(wActiveGroup) && spots[game_seasons ? 1 : 0][i].room == W8(wActiveRoom)) return spots[game_seasons ? 1 : 0][i].at;
  return 0;
}

void portal_reset(void) { asked = false; drawn_from = NULL; }

static uint8_t *traveller(GB *gb, uint8_t place, bool make) {
  uint8_t id = game_seasons ? WISE_MAN : MUSTACHE_MAN, *room = NULL;
  for (int i = 2; i < 16; i++) {
    uint8_t *o = &gb->wram[1][i << 8 | 0x40];
    if (o[O_ON] && o[O_ID] == id) return o;
    if (!o[O_ON] && !room) room = o;
  }
  if (!make || !room) return NULL;
  memset(room, 0, 0x40);
  room[O_ON] = 1;
  room[O_ID] = id;
  room[O_SUBID] = game_seasons ? 0 : 1;
  room[O_Y] = (place & 0xf0) + 8;
  room[O_X] = (uint8_t)((place << 4 & 0xf0) + 8);
  return room;
}

bool portal_looks(GB *gb, const uint8_t *o, uint8_t *id, uint8_t *subid) {
  if (!her_place(gb) || o[O_ID] != (game_seasons ? WISE_MAN : MUSTACHE_MAN)) return false;
  *id = game_seasons ? DIN : NAYRU;
  *subid = game_seasons ? FACING_DOWN : 0;
  return true;
}

// Her own animation, from the game's tables (interactionSetAnimation and _interactionNextAnimationFrame): the object's
// number is that of the man, whose pictures the game would go on with.
static void breathe(GB *gb, uint8_t *o) {
  static uint32_t at;
  static int left;
  uint8_t id = game_seasons ? DIN : NAYRU;
  uint32_t bank = GV(0x16, 0x14) * 0x4000u;
#define WORD(a) (gb->rom[a] | gb->rom[(a) + 1] << 8)
#define IN_BANK(p) (bank + ((uint32_t)(p) & 0x3fff))
  o[0x20] = 0x7f;                       // the game's own counter stands still
  if (!(o[0x1a] & 0x80)) return;        // not set up yet
  uint32_t list = IN_BANK(WORD(IN_BANK(interactionAnimationTable_bank16 + id * 2)) + FACING_DOWN * 2);
  if (drawn_from != gb->rom) { drawn_from = gb->rom; at = 0; }
  if (at && --left > 0) return;
  if (!at) at = IN_BANK(WORD(list));
  if (gb->rom[at] == 0xff) at = at + 1 - 0x100 + gb->rom[at + 1];       // back to where it repeats
  left = gb->rom[at];
  uint32_t frame = IN_BANK(WORD(IN_BANK(interactionAnimationFrameTable_bank16 + id * 2)) + gb->rom[at + 1]);
  o[0x1e] = gb->rom[frame];
  o[0x1f] = (uint8_t)((gb->rom[frame + 1] & 0x3f) | 0x40);
  at += 3;
}

// By wActiveLanguage: English, French, German, Italian, Spanish. A line holds 16 letters.
static const char *const texts[2][5] = {
  {"I am Nayru, the\nOracle of Ages.\nWould you like\nto travel to\nHolodrum?\n   \3Yes  \3No",
   "Je suis Nayru,\nl'Oracle des\nÂges. Veux-tu\nvoyager vers\nHolodrum ?\n   \3Oui  \3Non",
   "Ich bin Nayru,\ndas Orakel der\nZeit. Möchtest\ndu nach Holodrum\nreisen?\n   \3Ja   \3Nein",
   "Sono Nayru,\nl'Oracolo dei\nTempi. Vuoi\nviaggiare verso\nHolodrum?\n   \3Sì   \3No",
   "Soy Nayru, el\nOráculo de los\nTiempos.\n¿Quieres viajar\na Holodrum?\n   \3Sí   \3No"},
  {"I am Din,\nthe Oracle of\nSeasons.\nWould you\nlike to\ntravel to\nLabrynna?\n   \3Yes  \3No",
   "Je suis Din,\nl'Oracle des\nSaisons. Veux-tu\nvoyager vers\nLabrynna ?\n   \3Oui  \3Non",
   "Ich bin Din, das\nOrakel der\nJahreszeiten.\nMöchtest du nach\nLabrynna reisen?\n   \3Ja   \3Nein",
   "Sono Din,\nl'Oracolo delle\nStagioni. Vuoi\nviaggiare verso\nLabrynna?\n   \3Sì   \3No",
   "Soy Din, el\nOráculo de las\nEstaciones.\n¿Quieres viajar\na Labrynna?\n   \3Sí   \3No"}};

// What the harp asks in Seasons and the rod in Ages.
static const char *const item_texts[2][5] = {
  {"Would you like\nto travel to\nHolodrum?\n   \3Yes  \3No",
   "Veux-tu voyager\nvers Holodrum ?\n   \3Oui  \3Non",
   "Möchtest du nach\nHolodrum reisen?\n   \3Ja   \3Nein",
   "Vuoi viaggiare\nverso Holodrum?\n   \3Sì   \3No",
   "¿Quieres viajar\na Holodrum?\n   \3Sí   \3No"},
  {"Would you like\nto travel to\nLabrynna?\n   \3Yes  \3No",
   "Veux-tu voyager\nvers Labrynna ?\n   \3Oui  \3Non",
   "Möchtest du nach\nLabrynna reisen?\n   \3Ja   \3Nein",
   "Vuoi viaggiare\nverso Labrynna?\n   \3Sì   \3No",
   "¿Quieres viajar\na Labrynna?\n   \3Sí   \3No"}};

static const char *in_language(GB *gb, const char *const t[2][5]) { return t[game_seasons ? 1 : 0][W8(wActiveLanguage) < 5 ? W8(wActiveLanguage) : 0]; }

uint16_t portal_ask(GB *gb) {
  texts_put(gb, ITEM_TEXT, in_language(gb, item_texts));
  return ITEM_TEXT;
}

static void stand(GB *gb, uint8_t place, bool parked) {
  uint8_t *o = traveller(gb, place, parked && !(W8(wScrollMode) & 0x0e));
  if (!o) return;
  breathe(gb, o);
  if (!parked) return;
  if (!W8(wTextIsActive)) texts_put(gb, TEXT, in_language(gb, texts));
  o[O_TEXT] = TEXT & 0xff;
  o[O_TEXT + 1] = TEXT >> 8;
  gb->wram[0][(wRoomCollisions & 0xfff) + place] = SOLID;
}

bool portal_frame(GB *gb) {
  if (!loadout_file_running(gb)) { asked = false; return false; }
  bool parked = threads_parked(gb);
  uint8_t place = her_place(gb);
  if (place) stand(gb, place, parked);
  if (!parked) return false;
  if (W8(wTextIsActive)) { asked |= W8(wTextIndexH) == (TEXT >> 8) + 4; return false; }
  if (!asked) return false;
  asked = false;
  return W8(wSelectedTextOption) == 0;
}

void portal_leave(GB *gb) { coop_sound(gb, SND_WARP_START); }

bool portal_arrive(GB *gb) {
  if (!(gb->wram[0][(wGlobalFlags & 0xfff) + INTRO_DONE / 8] >> (INTRO_DONE & 7) & 1)) return false;
  uint8_t *w = &gb->wram[0][wWarpDestGroup & 0xfff];    // group, room, transition, position, transition 2
  w[0] = (uint8_t)(0x80 | (game_seasons ? 3 : 2));
  w[1] = game_seasons ? 0x91 : 0xee;
  w[2] = 0;
  w[3] = (uint8_t)(BESIDE + (gPlayer > 1 ? gPlayer - 1 : 0));          // side by side, for those who come together
  w[4] = 1;
  asked = false;
  rescue_point(gb);                     // and not where he was last in this world, however long ago
  return true;
}
