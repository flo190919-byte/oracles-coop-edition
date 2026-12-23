#pragma once
// Interactions that look like something else. While one gets its picture and first animation (interactionInitGraphics) it
// passes for another object; everything else it does stays its own.
struct GB;
void looks_begin(struct GB *gb);        // at the start of interactionLoadGraphics, for the object D
void looks_end(struct GB *gb);          // when its animation is set
