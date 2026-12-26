#include "game/title.h"
#include "rt/fibers.h"
#include "game/game.h"
#include "hooks/hooks.h"
#include "hw/render.h"
#include <stdlib.h>

enum { STAGE = 0x2e6, STEP = 0x2e7, TITLE = 3, SHOWN_FOR = 60, FRAMES_MAX = 1500 };    // after 60 frames "press start" blinks off

static uint8_t held;
static uint8_t input(void *ctx, uint64_t frame) { (void)ctx; (void)frame; return held; }

bool title_picture(const uint8_t *rom, const uint8_t *cycles, size_t size, uint8_t rgb[TITLE_BYTES]) {
  if (size < 0x8000 || rom[0x104] != 0xce || rom[0x105] != 0xed) return false;          // no cartridge: it would never get anywhere
  GB *gb = calloc(1, sizeof *gb);
  GBSample *shown = calloc(1, sizeof *shown);
  bool done = false;
  if (gb && shown) {
    gb_init(gb);
    if (gb_load_rom(gb, rom, size)) {
      gb->cyctab = cycles;
      gb_reset(gb);
      gb->input_at = input;
      hooks_activate(gb);
      gb_set_display(gb, shown);
      for (int f = 0, since = 0; f < FRAMES_MAX && !gb->hung && !done; f++) {
        bool there = gb->wram[0][STAGE] == TITLE && gb->wram[0][STEP] == 1;
        since = there ? since + 1 : 0;
        held = !there && f / 6 % 2 == 0 ? JOY_START : 0;                // past the logos and the opening
        gb_run_frame(gb);
        done = since == SHOWN_FOR;
      }
      if (done) framebuffer_to_rgb(shown->framebuffer, rgb);
      gb_set_display(NULL, NULL);
    }
    free(gb->samples);
  }
  free(shown);
  if (gb) fibers_free(gb);
  free(gb);
  return done;
}
