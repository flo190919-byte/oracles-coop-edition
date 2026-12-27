#pragma once
// In a co-op run a scene that one player has seen is over for the others, too: the Maku Tree and her voice at the dungeons, Nayru and Ambi,
// the pirates, the end of Moblin's Keep, the witches. Only what belongs to such scenes is told, bit by bit from two lists (story.c). Trades,
// the animal friends, purchases and secrets are marked in the same bytes of the save and stay each player's own.
#include "net/net.h"
#include <stdbool.h>
#include <stdint.h>

struct GB;
enum { E_STORY = 0x1c };

void story_clear(void);                 // a game begins
void story_event(const uint8_t e[NET_EVENT_BYTES], int from);
// After each frame of the active game. shared: all play in the same worlds.
void story_frame(struct GB *gb, bool shared);
