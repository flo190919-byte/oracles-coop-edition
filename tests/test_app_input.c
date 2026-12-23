// Controllers coming and going, and what is held when the device changes (app.c), with SDL's own virtual controllers.
#define SDL_MAIN_HANDLED
#define main app_main
#include "../src/platform/app.c"
#undef main
#include "unit.h"

static void pump(void) {
  SDL_Event ev;
  for (int i = 0; i < 5; i++) { SDL_UpdateJoysticks(); while (poll_event(&ev)) {} SDL_Delay(2); }
}
static SDL_Joystick *joy;
static SDL_JoystickID plug(void) {
  SDL_VirtualJoystickDesc d;
  SDL_INIT_INTERFACE(&d);
  d.type = SDL_JOYSTICK_TYPE_GAMEPAD;
  d.naxes = SDL_GAMEPAD_AXIS_COUNT;
  d.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
  d.name = "test pad";
  return SDL_AttachVirtualJoystick(&d);
}
static void key(SDL_Scancode k, bool down) {
  SDL_Event ev = {.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP};
  ev.key.scancode = k;
  ev.key.down = down;
  SDL_PushEvent(&ev);
  pump();
}
static bool walks(Action a) { return dirs_of(held_actions()) == 1u << a; }
static bool stands(void) { return !dirs_of(held_actions()); }

static void a_controller_is_found_at_the_start_and_after_a_break(void) {
  SDL_JoystickID id = plug();
  ASSERT(id != 0);
  pads_open(false);
  joy = SDL_GetJoystickFromID(id);
  ASSERT(joy != NULL);
  SDL_SetJoystickVirtualButton(joy, SDL_GAMEPAD_BUTTON_DPAD_LEFT, true);
  pump();
  ASSERT(walks(ACT_LEFT));
  SDL_DetachVirtualJoystick(id);
  pump();
  ASSERT(stands());                     // pulled out while it was held
  id = plug();
  pump();                               // the event alone
  joy = SDL_GetJoystickFromID(id);
  ASSERT(joy != NULL);
  SDL_SetJoystickVirtualButton(joy, SDL_GAMEPAD_BUTTON_DPAD_UP, true);
  pump();
  ASSERT(walks(ACT_UP));
  SDL_SetJoystickVirtualButton(joy, SDL_GAMEPAD_BUTTON_DPAD_UP, false);
  pump();
  ASSERT(stands());
}

static void the_stick_has_a_dead_zone(void) {
  SDL_SetJoystickVirtualAxis(joy, SDL_GAMEPAD_AXIS_LEFTX, 9000);
  pump();
  ASSERT(stands());
  SDL_SetJoystickVirtualAxis(joy, SDL_GAMEPAD_AXIS_LEFTX, 30000);
  pump();
  ASSERT(walks(ACT_RIGHT));
  SDL_SetJoystickVirtualAxis(joy, SDL_GAMEPAD_AXIS_LEFTX, 3000);
  pump();
  ASSERT(stands());
}

static void the_device_used_last_leads(void) {
  SDL_SetJoystickVirtualAxis(joy, SDL_GAMEPAD_AXIS_LEFTX, 30000);
  pump();
  key(SDL_SCANCODE_LEFT, true);
  ASSERT(walks(ACT_LEFT));
  SDL_SetJoystickVirtualAxis(joy, SDL_GAMEPAD_AXIS_LEFTX, 0);
  pump();
  SDL_SetJoystickVirtualAxis(joy, SDL_GAMEPAD_AXIS_LEFTX, 30000);
  pump();
  ASSERT(walks(ACT_RIGHT));
  SDL_SetJoystickVirtualAxis(joy, SDL_GAMEPAD_AXIS_LEFTX, 0);
  key(SDL_SCANCODE_LEFT, false);
  ASSERT(stands());
}

static void nothing_stays_held(void) {
  key(SDL_SCANCODE_LEFT, true);
  ASSERT(walks(ACT_LEFT));
  held_check();                         // no keyboard holds it: its release was missed
  ASSERT(stands());
  key(SDL_SCANCODE_LEFT, true);
  SDL_Event ev = {.type = SDL_EVENT_WINDOW_FOCUS_LOST};
  SDL_PushEvent(&ev);
  pump();
  ASSERT(stands());
  key(SDL_SCANCODE_LEFT, false);
}

int main(void) {
  SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
  SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "dummy");
  ASSERT(SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD));
  settings_default(&settings);
  RUN(a_controller_is_found_at_the_start_and_after_a_break);
  RUN(the_stick_has_a_dead_zone);
  RUN(the_device_used_last_leads);
  RUN(nothing_stays_held);
  SDL_Quit();
  return 0;
}
