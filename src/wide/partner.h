#pragma once
// Draws another player's Link (game/coop.h) into a finished picture of the game, from the ROM's
// own Link graphics, in the tunic of his player, with what he is using. With several, whoever stands
// further down the screen comes last.
#include "core/gb.h"
#include "net/net.h"
#include "game/rival.h"

// pic: the RGB24 picture show_game built, pic_w wide with the game's 160 columns in the middle.
// y, x: his position in 1/256 pixels. rom: the active game's. palette: his tunic's
// (coop_palette).
// Our own Link as somebody else (game/heroes.h), in the place where the game would have drawn him: behind what stands before him.
void hero_draw(const GBSample *s, bool seasons, const uint8_t *rom, size_t rom_size, int hero, uint8_t *pic, int pic_w);
void partner_draw(const GBSample *s, bool seasons, const uint8_t *rom, size_t rom_size, const PlayerState *local,
                  const PlayerState *remote, int palette, int y, int x, uint8_t *pic, int pic_w);
// The hero as the last enemy (game/rival.h), with what he fights with.
void rival_draw(const GBSample *s, bool seasons, const uint8_t *rom, size_t rom_size, const RivalLook *look, uint8_t *pic, int pic_w);
// Our own Link as the game has him, for what is drawn behind him: reads him, and says whether he is at this place of the room.
void own_link_read(bool seasons, const uint8_t *rom, size_t rom_size, const PlayerState *local);
bool own_link_at(const PlayerState *local, int y, int x);
// A player's ping at room pixels y, x, ms after it came: rings that run outward in his colour, and an arrow over the place.
void ping_draw(const GBSample *s, bool seasons, int palette, int y, int x, int ms, uint8_t *pic, int pic_w);
