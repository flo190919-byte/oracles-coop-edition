#pragma once
// How the pages are dressed: antique gold frames with notched corners, wood, parchment and stone, made of whole pixels as the games'
// own boxes are. An element takes a look by `.userData = gui_look(...)` beside its backgroundColor, which is the ground's colour;
// gui_end then draws the look where the plain rectangle would have been. Everything is drawn by src/gui/look.c, nothing is a picture.
#include "gui/gui.h"

typedef enum {
  LOOK_GROUND,          // behind a whole page: leaves, darker to the edges
  LOOK_PANEL,           // a page: the double gold frame, an ornament in each corner
  LOOK_WOOD,            // a board let into the page
  LOOK_PAPER,           // a sheet of parchment
  LOOK_PLAQUE,          // a tab or a button: a stone with a gold edge
  LOOK_MARK,            // the tab that is open: the same as a bookmark, a tip under it
  LOOK_BAR,             // the frame of a progress bar, a gem at each end
  LOOK_FILL,            // what is in it
  LOOK_CURSOR,          // the pointer beside what is chosen; lit: golden, else green, for a golden ground
} GuiLookKind;
typedef struct { GuiLookKind kind; UiColor edge; bool lit; } GuiLook;

// Lives until the frame is drawn. edge: the frame's metal; lit: chosen, the edge shines and is twice as wide.
void *gui_look(GuiLookKind kind, UiColor edge, bool lit);
void gui_look_begin(void);
void gui_look_draw(Clay_BoundingBox b, Clay_Color c, const GuiLook *look);
// A pixel of the ornaments, in render pixels.
int gui_look_pixel(void);
// A plain rectangle with corners in steps; ring: only its edge, so many pixels wide.
void gui_look_steps(Clay_BoundingBox b, Clay_Color c, float radius, int ring);

extern const UiColor GOLD, GOLD_DARK, GOLD_LIGHT, CREAM, INK, BARK, OAK, PAPER, FOREST;
