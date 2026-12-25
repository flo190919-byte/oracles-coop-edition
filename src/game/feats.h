#pragma once
// Achievements of our own, for all games on this computer (feats.txt), and the tunics that some of them open (heroes.h).
#include "game/coop.h"

struct GB;
typedef enum {
  FEAT_FIRST_FIND, FEAT_HUNDRED, FEAT_ALL_CHECKS, FEAT_VERAN, FEAT_ONOX, FEAT_GANON, FEAT_REVERSE, FEAT_NO_SWORD, FEAT_NO_DEATH, FEAT_HERO, FEAT_HEARTS, FEAT_MULTI,
  FEAT_RACE, FEAT_DAILY, FEAT_RUSH, FEAT_RUSH_CLEAN, FEAT_BOSS_CLEAN, FEAT_TRIO_CLEAN, FEAT_CHAOS, FEAT_RINGS, FEAT_TRADES, FEAT_TRAVEL, FEATS
} Feat;
typedef struct { const char *name[2], *what[2]; int hero; } FeatText;           // German, English; hero: whom it opens, 0: nobody
extern const FeatText feat_texts[FEATS];

void feats_load(const char *path);
bool feat_done(int feat);
int feats_count(void);
void feat_reach(int feat);
int feat_news(void);                    // one that was reached just now, -1: none
// After each frame of the active game. end: what stats_frame has said.
void feats_frame(struct GB *gb, int end);
