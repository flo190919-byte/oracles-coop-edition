#include "game/coop_share.h"
#include "game/coop_world.h"
#include "game/game.h"
#include "game/loadout.h"
#include <stdio.h>
#include <string.h>
#include <time.h>

// E_PING: world, group, room, y, x, dungeon, map, map_room, map_spot.
// E_GIFT: to whom, what, how many rupees (2 bytes, low first) or which ring, and the gift's number (2 bytes): after a broken connection the same
// one can come twice.
enum { GIVE_RUPEES, GIVE_RING, RUPEES_BACK, RING_BACK };
enum { SND_GETITEM = 0x4c, SND_RUPEE = 0x61, SND_DING = 0xc8, T_RING = 0x2d, EVERY_MS = 700, PRESENTS = 64, SEEN = 32, RUPEES_MAX = 999, RINGS = 64, BOX = 5, NO_RING = 0xff };

Ping gPing[NET_PLAYERS + 1];
static bool fresh[NET_PLAYERS + 1];     // came, and is neither dated nor heard yet
static int told;
static struct { uint8_t from, what; uint16_t n; } presents[PRESENTS];
static int waiting;
static uint32_t seen[SEEN];              // the last gifts that came: from whom, and their numbers
static int seen_at;
static char message[96];

static const char *const ring_names[2][RINGS] = {
  {"Friendship Ring", "Power Ring L-1", "Power Ring L-2", "Power Ring L-3", "Armor Ring L-1", "Armor Ring L-2", "Armor Ring L-3", "Red Ring", "Blue Ring", "Green Ring", "Cursed Ring", "Expert's Ring", "Blast Ring", "Rang Ring L-1", "GBA Time Ring", "Maple's Ring", "Steadfast Ring", "Pegasus Ring", "Toss Ring", "Heart Ring L-1", "Heart Ring L-2", "Swimmer's Ring", "Charge Ring", "Light Ring L-1", "Light Ring L-2", "Bomber's Ring", "Green Luck Ring", "Blue Luck Ring", "Gold Luck Ring", "Red Luck Ring", "Green Holy Ring", "Blue Holy Ring", "Red Holy Ring", "Snowshoe Ring", "Roc's Ring", "Quicksand Ring", "Red Joy Ring", "Blue Joy Ring", "Gold Joy Ring", "Green Joy Ring", "Discovery Ring", "Rang Ring L-2", "Octo Ring", "Moblin Ring", "Like Like Ring", "Subrosian Ring", "First Gen Ring", "Spin Ring", "Bombproof Ring", "Energy Ring", "Dbl. Edged Ring", "GBA Nature Ring", "Slayer's Ring", "Rupee Ring", "Victory Ring", "Sign Ring", "100th Ring", "Whisp Ring", "Gasha Ring", "Peace Ring", "Zora Ring", "Fist Ring", "Whimsical Ring", "Protection Ring"},
  {"Freundesring", "Kraftring L-1", "Kraftring L-2", "Kraftring L-3", "Rüstring L-1", "Rüstring L-2", "Rüstring L-3", "Roter Ring", "Blauer Ring", "Grüner Ring", "Dämonenring", "Meister-Ring", "Dyna-Ring", "Buma-Ring L-1", "GBA-Zeitring", "Martha-Ring", "Widerstandsring", "Pegasus-Ring", "Katapult-Ring", "Herzring L-1", "Herzring L-2", "Aqua-Ring", "Sturmring", "Blitzring L-1", "Blitzring L-2", "Bombom-Ring", "Divis-Ring Grün", "Divis-Ring Blau", "Divis-Ring Gold", "Divis-Ring Rot", "Immun-Ring Grün", "Immun-Ring Blau", "Immun-Ring Rot", "Eisschuh-Ring", "Greifenring", "Treibsand-Ring", "Faktor-Ring Rot", "Faktor-Ring Bl.", "Faktor-Ring Gd.", "Faktor-Ring Gr.", "Gärtner-Ring", "Buma-Ring L-2", "Okto-Ring", "Moblin-Ring", "Raubschlm.-Ring", "Subrosia-Ring", "8-Bit-Ring", "Wirbelring", "Panzerring", "Energie-Ring", "Duoklingen-Ring", "GBA-Natur-Ring", "Courage-Ring", "Rubinring", "Siegesring", "Schilder-Ring", "100er-Ring", "Feenring", "Gasha-Ring", "Friedens-Ring", "Zora-Ring", "Schlag-Ring", "Irr-Ring", "Mono-Ring"}};

const char *coop_ring_name(int ring, bool german) { return ring_names[german][ring & (RINGS - 1)]; }

const char *coop_share_message(void) {
  static char out[sizeof message];
  if (!message[0]) return NULL;
  memcpy(out, message, sizeof out);
  message[0] = 0;
  return out;
}

int coop_share_pinged(void) { int p = told; told = 0; return p; }

void coop_share_clear(void) {
  memset(gPing, 0, sizeof gPing);
  memset(fresh, 0, sizeof fresh);
  waiting = told = 0;
}

bool coop_ping(const PlayerState *local, uint64_t now) {
  Ping *mine = &gPing[gPlayer];
  if (!gPlayer || !local->in_game || local->crossing || !coop_anyone() || (mine->since && now - mine->since < EVERY_MS)) return false;
  uint8_t e[NET_EVENT_BYTES] = {E_PING, local->seasons, local->group, local->room, local->link.y, local->link.x, local->dungeon, local->map, local->map_room, local->map_spot};
  if (!net_send_event(e)) return false;
  coop_share_event(e, gPlayer);
  return true;
}

void coop_share_event(const uint8_t e[NET_EVENT_BYTES], int from) {
  if (from < 1 || from > NET_PLAYERS) return;
  if (e[0] == E_PING) {
    gPing[from] = (Ping){.y = e[4], .x = e[5], .at = {.in_game = true, .seasons = e[1] & 1, .group = e[2], .room = e[3], .dungeon = e[6], .map = e[7], .map_room = e[8], .map_spot = e[9]}};
    fresh[from] = true;
  } else if (e[0] == E_GIFT && e[1] == gPlayer && e[2] <= RING_BACK && waiting < PRESENTS) {
    uint32_t which = 0x80000000u | (uint32_t)from << 16 | e[5] | (uint32_t)e[6] << 8;
    for (int i = 0; i < SEEN; i++) if (seen[i] == which) return;
    seen[seen_at++ % SEEN] = which;
    presents[waiting].from = (uint8_t)from;
    presents[waiting].what = e[2];
    presents[waiting++].n = (uint16_t)(e[3] | e[4] << 8);
  }
}

int coop_rupees(GB *gb) {
  uint8_t lo = mem_rd(gb, wNumRupees), hi = mem_rd(gb, (uint16_t)(wNumRupees + 1));
  return (lo & 15) + (lo >> 4) * 10 + (hi & 15) * 100;
}
void coop_set_rupees(GB *gb, int n) {
  mem_wr(gb, wNumRupees, (uint8_t)(n / 10 % 10 << 4 | n % 10));
  mem_wr(gb, (uint16_t)(wNumRupees + 1), (uint8_t)(n / 100));
  W8(wStatusBarNeedsRefresh) = 0xff;
}
static uint8_t *ring_byte(GB *gb, int ring) { return &gb->wram[0][(wRingsObtained & 0xfff) + ring / 8]; }

static bool send(int to, int what, int n) {
  static uint16_t number;
  if (!number) number = (uint16_t)(time(NULL) * 41 | 1);        // not the ones from before a restart
  uint8_t e[NET_EVENT_BYTES] = {E_GIFT, (uint8_t)to, (uint8_t)what, (uint8_t)n, (uint8_t)(n >> 8), (uint8_t)number, (uint8_t)(number >> 8)};
  if (!net_send_event(e)) return false;
  number += 2;
  return true;
}

bool coop_purse(GB *gb, int *money, uint64_t *rings) {
  *money = 0;
  *rings = 0;
  if (!gb || !threads_parked(gb) || !loadout_can_take(gb)) return false;
  *money = coop_rupees(gb);
  for (int i = 0; i < 8; i++) *rings |= (uint64_t)*ring_byte(gb, i * 8) << i * 8;
  return true;
}

bool coop_pay(GB *gb, int amount) {
  int have;
  uint64_t rings;
  if (!coop_purse(gb, &have, &rings) || have < amount) return false;
  coop_set_rupees(gb, have - amount);
  return true;
}
bool coop_give_rupees(GB *gb, int to, int amount) {
  int have;
  uint64_t rings;
  if (amount < 1 || !coop_purse(gb, &have, &rings) || have < amount || !gRemote[to].there || !gRemote[to].now.in_game || !send(to, GIVE_RUPEES, amount)) return false;
  coop_set_rupees(gb, have - amount);
  return true;
}

bool coop_give_ring(GB *gb, int to, int ring) {
  int have;
  uint64_t rings;
  if (ring < 0 || ring >= RINGS || !coop_purse(gb, &have, &rings) || !(rings >> ring & 1) || !gRemote[to].there || !gRemote[to].now.in_game || !send(to, GIVE_RING, ring)) return false;
  *ring_byte(gb, ring) &= (uint8_t)~(1u << ring % 8);
  for (int i = 0; i < BOX; i++) if (mem_rd(gb, (uint16_t)(wRingBoxContents + i)) == ring) mem_wr(gb, (uint16_t)(wRingBoxContents + i), NO_RING);
  if (W8(wActiveRing) == ring) W8(wActiveRing) = NO_RING;
  return true;
}

// Into Link's hands. What he has no room for, or has already, goes back to the giver. False: not now.
static bool take(GB *gb, int from, int what, int n) {
  bool de = W8(wActiveLanguage) == 2;
  const char *who = coop_name(from, de);
  if (what == GIVE_RUPEES || what == RUPEES_BACK) {
    int have = coop_rupees(gb), got = n < RUPEES_MAX - have ? n : RUPEES_MAX - have;
    if (what == GIVE_RUPEES && got < n && !send(from, RUPEES_BACK, n - got)) return false;
    coop_set_rupees(gb, have + got);
    if (got) coop_sound(gb, SND_RUPEE);
    if (what == RUPEES_BACK) snprintf(message, sizeof message, de ? "%s kann nicht so viel tragen: %d Rubine zurück" : "%s can't carry that much: %d rupees back", who, n);
    else snprintf(message, sizeof message, de ? "%s schenkt dir %d Rubine%s" : "%s gives you %d rupees%s", who, n, got < n ? de ? ", dein Beutel ist voll" : ", your wallet is full" : "");
    return true;
  }
  n &= RINGS - 1;
  uint8_t *at = ring_byte(gb, n), bit = (uint8_t)(1u << n % 8);
  if (what == GIVE_RING && *at & bit) {
    if (!send(from, RING_BACK, n)) return false;
    snprintf(message, sizeof message, de ? "%s wollte dir den %s schenken, den hast du schon" : "%s offered the %s, which you have already", who, coop_ring_name(n, de));
    return true;
  }
  *at |= bit;
  mem_wr(gb, (uint16_t)(wObtainedTreasureFlags + T_RING / 8), (uint8_t)(mem_rd(gb, (uint16_t)(wObtainedTreasureFlags + T_RING / 8)) | 1u << T_RING % 8));
  coop_sound(gb, SND_GETITEM);
  snprintf(message, sizeof message, what == RING_BACK ? de ? "%s hat den Ring schon: %s zurück" : "%s has that ring already: %s back" : de ? "%s schenkt dir: %s" : "%s gives you: %s", who, coop_ring_name(n, de));
  return true;
}

void coop_share_frame(GB *gb, uint64_t now) {
  for (int p = 1; p <= NET_PLAYERS; p++) {
    if (!fresh[p]) continue;
    fresh[p] = false;
    gPing[p].since = now ? now : 1;
    if (loadout_file_running(gb)) coop_sound(gb, SND_DING);
    if (p != gPlayer) told = p;
  }
  if (!waiting || message[0] || !threads_parked(gb) || !loadout_can_give(gb)) return;
  if (!take(gb, presents[0].from, presents[0].what, presents[0].n)) return;
  fprintf(stderr, "multiplayer: %s\n", message);
  memmove(presents, presents + 1, (size_t)--waiting * sizeof presents[0]);
}
