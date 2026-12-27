#pragma once
// What the players' worlds share while they are connected (game/coop.h): things found once (chests,
// keys, heart pieces, new items), doors and puzzles of the dungeons, and the switches and floor
// buttons of the dungeon or room they are in together. Enemies, story (but see game/story.h), essences and trade items stay each
// player's own. An event goes out when something changes here and is applied there only if it has
// not happened there yet, so doubled or crossed events change nothing.
#include "net/net.h"

struct GB;

// Forgets what was seen so far: after a save state is loaded or another world is entered, the
// differences are not things the player did.
void coop_world_reset(void);
// Also drops the events waiting for this player's other world (the connection was closed).
void coop_world_clear(void);
// What another player did, as it comes in: kept until Link is in that world and at rest.
void coop_world_event(const uint8_t e[NET_EVENT_BYTES], int from);
// After each frame of the active game. Takes and sends events (net/net.h).
void coop_world_frame(struct GB *gb, const PlayerState *local);
// The wActiveTriggers bits that are this player's doing, for the others' games.
uint8_t coop_own_triggers(struct GB *gb);
// A line for the player about what just came in ("Found: Small key"), or NULL.
const char *coop_world_message(void);

// giveTreasure's effect on the file of the active game, without a picture, sound or text. dungeon: whose
// key or map it is.
void coop_world_give(struct GB *gb, uint8_t treasure, uint8_t param, uint8_t dungeon);
// Marks the one-time item of a room as taken.
void coop_world_mark(struct GB *gb, uint8_t group, uint8_t room);
bool coop_world_marked(struct GB *gb, uint8_t group, uint8_t room);
// Changes a tile of the room on screen.
void coop_world_set_tile(struct GB *gb, uint8_t pos, uint8_t tile);
// The same as something our own Link did, so the others in the room get it, too.
void coop_world_open_tile(struct GB *gb, uint8_t pos, uint8_t tile);
