#pragma once
// Link's rings without the way to Vasu: those nobody has looked at yet can be appraised, for what he asks, and the box can be filled and one ring put on.
#include <stdbool.h>
#include <stdint.h>

struct GB;
enum { RING_NONE = 0xff, RING_BOX = 5, RING_PRICE = 20, RING_BACK = 30, RINGS_ALL = 64 };
typedef struct {
  bool ready;                   // Link is where it can be done
  int slots;                    // 0: no box yet
  uint8_t box[RING_BOX], worn;  // RING_NONE: empty, or none on
  uint64_t owned;
  int waiting, rupees;          // not appraised yet
} Rings;
Rings rings_look(struct GB *gb);
// One of those that wait: *ring is which, *twice that he had it already, and got money for it. False: none, or too poor.
bool rings_appraise(struct GB *gb, int *ring, bool *twice);
// Into the box, or out of it when it is there. False: the box is full, or there is none.
bool rings_pack(struct GB *gb, int ring);
void rings_wear(struct GB *gb, int slot);       // the one in that slot, or off when it is on
