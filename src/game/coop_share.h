#pragma once
// What the players send each other on purpose: a ping that shows the others where to look, and rupees or a ring as a present.
#include "game/coop.h"

struct GB;
enum { E_PING = 0x14, E_GIFT = 0x15, PING_ROOM_MS = 3000, PING_MAP_MS = 12000 };

typedef struct {
  uint64_t since;               // when it came (milliseconds); 0: none
  uint8_t y, x;                 // in the room
  PlayerState at;               // where Link was: the world, the room and the place on the map screens; the rest is empty
} Ping;
extern Ping gPing[NET_PLAYERS + 1];             // by player, our own too

// Pings where our Link stands. False when he is nowhere to be shown, or the last one was just now.
bool coop_ping(const PlayerState *local, uint64_t now);
void coop_share_event(const uint8_t e[NET_EVENT_BYTES], int from);
// After each frame of the active game: sounds, and presents that arrived.
void coop_share_frame(struct GB *gb, uint64_t now);
void coop_share_clear(void);            // the connection was closed
// A line for the player, or NULL; and who has just pinged, 0: nobody.
const char *coop_share_message(void);
int coop_share_pinged(void);

// What our Link has to give: rupees, and a bit for each appraised ring. False while nothing can be given.
bool coop_purse(struct GB *gb, int *rupees, uint64_t *rings);
int coop_rupees(struct GB *gb);            // what is in his wallet, and to change it; between two frames only
void coop_set_rupees(struct GB *gb, int n);
bool coop_pay(struct GB *gb, int amount);              // takes them out of the purse; false when there are fewer, or it can't be done now
bool coop_give_rupees(struct GB *gb, int to, int amount);
bool coop_give_ring(struct GB *gb, int to, int ring);
const char *coop_ring_name(int ring, bool german);
