#pragma once
// The end of the game the other way round: whoever goes about as Shadow Link, Veran, Onox or Twinrova meets Link, the hero, where the last
// enemy of the game would stand (Veran's last form, General Onox, Ganon). The game's own object stays: it is what weapons hit, what keeps the health and,
// once it is beaten, what goes on with the story. Only what it does and how it looks is ours.
#include <stdbool.h>
#include <stdint.h>

struct GB;
// updateEnemies, for the object in the page D, in place of the game's own update of it. False: nothing done, it is an enemy like any other.
bool rival_enemy(struct GB *gb);
void rival_clear(void);                 // another game, another state

typedef enum { RIVAL_SHADOW, RIVAL_SWORD, RIVAL_BOW, RIVAL_ARROW, RIVAL_BOMB, RIVAL_BLAZING } RivalThing;       // blazing: a bomb about to go off
enum { RIVAL_THINGS = 8 };
typedef struct {
  bool on, link, flashes;               // link: he himself is to be seen
  int y, x;                             // his place in the room, in the air already taken off
  uint8_t frame;                        // of Link's pictures
  int things;
  struct { uint8_t what, turn; bool behind; int16_t y, x; } thing[RIVAL_THINGS];        // turn: eighths, 0 up, clockwise
} RivalLook;
// How he looked at the end of the frame before the last, which is the one on the screen. Call it once after each frame of the active game.
const RivalLook *rival_look(struct GB *gb);
