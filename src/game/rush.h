#pragma once
// The boss rush: a run (RANDO_RUSH) in which nothing is mixed and nobody walks anywhere. Link begins with little and stands before one boss of the two
// games after the other, in four acts from the first dungeon's to Ganon. After each he chooses one of three things that stand on podiums: with others everybody has three of his own.
// What a boss cannot be beaten without is lent for the fight. Runs begun with 1.2.0 (without RANDO_CROSS) go on as they were.
// Its clock is that of a race (race.h).
#include "game/coop.h"

struct GB;
enum { E_RUSH = 0x1a, RUSH_FIGHTS = 19 };
void rush_load(const char *dir);        // after rando_start; dir with a slash at the end
bool rush_on(void);
int rush_at(void);                      // which fight, from 0; RUSH_FIGHTS when all are through
const char *rush_name(int fight);
bool rush_in_seasons(int fight);
// After each frame of the active game.
void rush_frame(struct GB *gb);
bool rush_wants_trip(void);             // true once: the next fight is in the other world
void rush_net(uint32_t with);           // as race_net
void rush_event(const uint8_t e[NET_EVENT_BYTES], int from);
const char *rush_message(bool german);

// Link died, and with him the run: alone at once, with others when the last of them has fallen too, or when their one bar of life is empty.
bool rush_lost(struct GB *gb);          // it is over, and what is to be seen of it was shown
bool rush_lost_in(const char *dir);     // that run ended so; dir as in rush_load
bool rush_safe(void);                    // the boss of now lies there, or it is time to choose: nobody dies any more
bool rush_through(void);                // true once: the others won the last fight without him
bool rush_lasts(void);
void rush_give_up(struct GB *gb);
void rush_pause(void);                  // the game is left: with the health he has
bool rush_chooses(void);                // it is one with podiums
bool rush_has(bool seasons, uint8_t item);      // a thing of that game was chosen, which the other one does not know (cross_items.h)
int rush_tunic(void);                   // the one he wears: 0 none, 1 blue, 2 red, as the object palettes
int rush_taken_damage(int eighths);     // the blue tunic
uint8_t rush_dealt_damage(uint8_t item, uint8_t damage);        // the red one, and better bombs; damage as an item has it, below zero
uint8_t rush_joy(uint8_t joy);          // before a podium A takes what is on it
// picture: pictures.h, of that game, by the treasure object or (in_hand) as the bag shows it; or a ring (else -1); or a tunic: 1 blue, 2 red
typedef struct { int y, x, picture, level, ring, tunic; bool seasons, in_hand, near; } PodiumLook;
bool rush_podiums(struct GB *gb, PodiumLook out[3]);
typedef struct { char title[48], name[48], line[120], hint[24], status[64]; } RushBoard;             // status: with others, who has chosen
bool rush_board(bool german, RushBoard *out);   // what is to be read meanwhile
void rush_build(bool german, char *out, size_t size);           // what he has got together
