#include "game/looks.h"
#include "game/game.h"
#include "game/portal.h"
#include "game/rando.h"
#include <stddef.h>

static struct { uint8_t *o, id, subid; } now;

static uint8_t *object(GB *gb) { return &gb->wram[1][(D & 15) << 8 | 0x40]; }

void looks_begin(GB *gb) {
  now.o = NULL;
  if ((D & 0xf0) != 0xd0) return;       // not in widescreen's copy
  uint8_t *o = object(gb), id, subid;
  if (!rando_looks(gb, o, &id, &subid) && !portal_looks(gb, o, &id, &subid)) return;
  now.o = o;
  now.id = o[1];
  now.subid = o[2];
  o[1] = id;
  o[2] = subid;
}

void looks_end(GB *gb) {
  if (!now.o || (D & 0xf0) != 0xd0 || now.o != object(gb)) return;
  now.o[1] = now.id;
  now.o[2] = now.subid;
  now.o[0x20] = 0x7f;                   // the frame it shows stays: the next would come from the object's own list
  now.o = NULL;
}
