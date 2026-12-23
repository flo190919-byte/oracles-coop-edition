#pragma once
// The other players' Links, in the active game: what is sent about ours, where theirs are, and the
// soft push between them. They are no objects of the game, so nothing in it can hit them and they
// can hit nothing: no sword, bomb or item of one player reaches another.
#include "net/net.h"

struct GB;

typedef struct {
  bool there;                   // connected
  PlayerState now, before;      // the last two states that arrived
  uint64_t arrived;             // when `now` did (milliseconds)
  uint64_t entered;             // when the first one from this room did, with its own coordinates
} RemotePlayer;
extern RemotePlayer gRemote[NET_PLAYERS + 1];   // by player number; ours stays empty
extern int gPlayer;             // ours: 1 hosts, 2 and 3 joined; 0 alone

bool coop_anyone(void);         // someone is connected
void coop_read_local(struct GB *gb, PlayerState *out);
void coop_remote_arrived(int player, const PlayerState *s, uint64_t now);
// Both are in the same room of the same world.
bool coop_together(const PlayerState *local, int player);
bool coop_together_any(const PlayerState *local);
// He is to be seen in our room: his place in it is known, and neither of us is still on the way in.
bool coop_shown(const PlayerState *local, int player, uint64_t now);
// Where that player's Link is, in 1/256 pixels: 30 states a second drawn at 60 frames, one state behind.
void coop_remote_position(int player, uint64_t now, int *y, int *x);
// Between two frames, with threads parked: moves our Link a little out of the others. Each player's own
// game moves only its own Link, so all give way. Walls, holes, water and room edges stop it.
void coop_push(struct GB *gb, const PlayerState *local, uint64_t now);
// Link could stand there, on firm ground; or could be carried over it, water and holes too.
bool coop_can_stand(struct GB *gb, int y, int x);
bool coop_can_pass(struct GB *gb, int y, int x);
void coop_sound(struct GB *gb, uint8_t sound);
// The object palette of a player's tunic: 0 the green one, 2 the same in red, 1 in blue, in both games.
int coop_palette(int player);
// What a player is called: the name he typed in the lobby, or that in his save file, else "Spieler 2". Up to NET_NAME letters, UTF-8.
const char *coop_name(int player, bool german);
const char *coop_known_name(int player);                        // "" when it is not known
void coop_set_name(int player, const char *name);               // "" or NULL: none
// Our own Link wears his colour, too.
void coop_dress(struct GB *gb);
