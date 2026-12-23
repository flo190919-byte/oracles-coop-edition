#pragma once
// Up to three players over UDP: one hosts, the others join with the lobby code. Each runs a whole game
// of their own and sends what the others need to draw its Link, 30 times a second. Who joins talks to
// the host only, and the host passes things on. Everything here is non-blocking and runs on the game
// thread, except net_resolve.
#include "net/lobby.h"
#include <stddef.h>

#define NET_PLAYERS 3
#define NET_NAME 8                // letters of a player's name

// Link, or the animal or minecart he rides, as the game's own animation tables name his picture.
typedef struct {
  uint8_t id, frame;            // special object id, and the picture loaded for it (w1Link.var32)
  uint8_t oam_flags;
  uint8_t y, x;                 // room coordinates, pixels
  int8_t z;                     // 0 on the ground, negative in the air
  bool visible;
} PlayerSprite;

// One 8x16 sprite of what he is using (sword, bomb, boomerang, seeds, their explosions): its place in
// the room, and its pixels, since the other game may not have those tiles loaded.
typedef struct {
  int16_t y, x;                 // room pixels, top-left
  uint8_t attr;                 // as in OAM: palette, flips, priority; bit 3: behind Link
  uint8_t tile[32];
} ItemSprite;
#define NET_ITEM_SPRITES 16

// MAP_LAND: map_room counts; MAP_SECOND: on the map of the past, or of Subrosia; MAP_DUNGEON: map_spot and the floor count.
enum { MAP_LAND = 1, MAP_SECOND = 2, MAP_DUNGEON = 4, MAP_FLOOR = 8 };

typedef struct {
  bool in_game;                 // a room is on screen; the rest means nothing without it
  bool solid;                   // standing on the ground in normal play: can be bumped into
  bool riding;                  // `mount` is under Link
  bool seasons;                 // the world: Ages or Seasons
  bool ready;                   // in the hub, and has what it takes to begin
  bool crossing;                // between two rooms: the new one is set already, y and x may still be the old one's
  uint8_t group, room, direction;
  uint8_t dungeon;              // 0xff outside
  // where he is on the map screens: MAP_ bits with the floor from MAP_FLOOR on, the room on the map of the land (that
  // of the way in when he is inside), and the place on the dungeon's map
  uint8_t map, map_room, map_spot;
  uint32_t run;                 // the randomizer run he plays (game/rando.h), 0: none
  uint8_t name[NET_NAME];       // the player's, in the game's letters; all 0 when there is none yet
  uint8_t hero;                 // who he goes about as (game/heroes.h)
  uint8_t triggers;             // the floor buttons and such he holds down here (wActiveTriggers)
  PlayerSprite link, mount;
  int items;
  ItemSprite item[NET_ITEM_SPRITES];
} PlayerState;

typedef enum { NET_OFF, NET_HOSTING, NET_JOINING, NET_CONNECTED, NET_FAILED } NetStatus;

// What the routers between this computer and the internet do with its UDP packets, found out by asking two STUN servers from
// the same socket. NAT_CONE: the same port towards everybody, so two such computers can reach each other when both send first.
// NAT_SYMMETRIC: another port for each address, which the other side can only guess.
typedef enum { NAT_UNKNOWN, NAT_NONE, NAT_CONE, NAT_SYMMETRIC, NAT_BLOCKED } NatKind;
typedef struct { uint32_t ip; uint16_t port; } NetAddress;

typedef struct {
  NetStatus status;
  int player;                   // 1 the host, 2 and up who joined; 0 when off (or not told yet)
  int players;                  // host: how many can play, itself included
  bool there[NET_PLAYERS + 1];  // by number: the players connected now, not this one
  uint32_t lan_ip, public_ip;   // this computer's; 0 when unknown
  uint16_t port;                // the host's port
  uint16_t local_port, public_port;     // this computer's, here and as the internet sees it
  int port_step;                // NAT_SYMMETRIC: from the port for one address to the port for the next
  NatKind nat;
  int ping_ms[NET_PLAYERS + 1]; // by number, to those connected to this computer; -1 until measured
  char error[400];              // why it failed, or was refused
} NetInfo;

// port 0: 7777, or the next free one when another host on this computer has it. players: 2 to
// NET_PLAYERS, the host included.
bool net_host(uint16_t port, uint64_t seed, int players);
// id: this player's own, the same every time: whoever comes back gets his number again.
bool net_join(uint32_t ip, uint16_t port, uint64_t seed, uint32_t id);
// Host: more or fewer may play; those over the limit are sent away.
void net_set_players(int players);
// Host: whose number is whose, by id (0: nobody's yet), to be kept between two evenings. Players who are
// here with another number than theirs are asked to come in again.
void net_set_ids(const uint32_t ids[NET_PLAYERS + 1]);
const uint32_t *net_ids(void);
void net_close(void);
// Receives, answers and sends; call it at least every frame. now: milliseconds, steady.
void net_tick(uint64_t now);
void net_set_local(const PlayerState *s);
// Another player's newest state, and whose; true once for each that arrives.
bool net_take_remote(PlayerState *out, int *player);
const NetInfo *net_info(void);

// Events go to all the others, arrive once each and in order: they are sent again until the other side
// has them, across a short break in the connection too. What the bytes mean is up to game/coop_world.c
// and, from first byte 0x10 on, game/rando.c and the app. Sending is false when nobody is there or too
// many are on the way; taking is false when there is none. from: whose it is.
#define NET_EVENT_BYTES 20
bool net_send_event(const uint8_t e[NET_EVENT_BYTES]);
bool net_take_event(uint8_t e[NET_EVENT_BYTES], int *from);
bool net_peek_event(uint8_t e[NET_EVENT_BYTES]);        // the one net_take_event would take

// Our address as the internet sees it, asked of STUN servers from the game's own socket, and asked again now and then so the
// routers keep the port. net_resolve blocks (call it on a thread of its own); the answers go to net_ask_public.
bool net_resolve(const char *name, uint32_t *ip);
#define NET_STUNS 2
void net_ask_public(const NetAddress servers[], int n);
bool net_private(uint32_t ip);          // not an address of the internet: at home, or shared by a provider's customers

// Hole punching: routers let in what answers something that went out, so both sides send to each other at once. How each learns
// the other's address is platform/meeting.h. step: the other's port_step, when his port has to be guessed.
// Host: towards someone who wants in, for a while. nonce: his net_nonce, 0 when unknown.
void net_punch(NetAddress to, int step, uint32_t nonce);
// Joiner: the host may be here too.
void net_also(NetAddress at, int step);
uint32_t net_nonce(void);
void net_give_up(const char *why);      // joiner: no use going on

// The packets' bytes, apart from the sockets so a test can feed them anything.
#define NET_STATE_BYTES 38        // and NET_ITEM_BYTES for each item sprite
#define NET_ITEM_BYTES 37
#define NET_STATE_MAX (NET_STATE_BYTES + NET_ITEM_SPRITES * NET_ITEM_BYTES)
size_t net_pack_state(const PlayerState *s, uint8_t out[NET_STATE_MAX]);
bool net_unpack_state(const uint8_t *in, size_t size, PlayerState *s);
