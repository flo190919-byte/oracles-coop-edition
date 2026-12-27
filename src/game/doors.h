#pragma once
// Some doors of the dungeons are locked on one side only: on the other there is a shutter, or nothing. Who comes from there, after a mini-boss or
// by a way the original does not have, stands in the locked door in the next room. The game walls him in there. So whoever came through such a
// door can always walk back out, and open it with a key from inside its frame.
struct GB;
void doors_frame(struct GB *gb);        // after each frame of the active game
