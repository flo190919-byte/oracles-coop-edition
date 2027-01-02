#pragma once
// One health bar for all who stand in a boss's room. Everybody's game runs its own fight; what is shared is how much of
// the boss is left. Each tells the others how much he has taken off it, as a part of the whole, and that is less the more
// of them there are: it is as if the boss had 1.75 times its health for two, and 2.5 times for three. When nothing is left
// it dies in everybody's game, so everybody gets what it leaves behind.
#include "game/coop.h"

struct GB;
enum { E_BOSS = 0x17 };
typedef struct { bool shown; float left; int players; char what[24]; } BossBar;         // left: 1 at the beginning
extern BossBar gBossBar;
// The same for a fight that is not shared, or that somebody fights alone. room: anything that differs from room to room; on: Link is playing. Smog of
// Ages has none.
extern BossBar gOwnBossBar;
void boss_parts_hold(struct GB *gb);          // every frame of a game: what must not die of a boss does not
void own_boss_bar_frame(struct GB *gb, uint32_t room, bool on);
void coop_boss_event(const uint8_t e[NET_EVENT_BYTES], int from);
// After each frame of the active game. on: the players have it switched on.
void coop_boss_frame(struct GB *gb, const PlayerState *local, bool on);
void coop_boss_clear(void);
float coop_boss_scale(int players);
bool coop_boss_in_room(struct GB *gb);  // or a mini-boss, shared or not
