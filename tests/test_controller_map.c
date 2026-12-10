// Pure calibration regressions: no SDL global mappings and no game files.
#include "../runtime/controller_map.h"
#include "../runtime/menu_confirm.h"
#include <assert.h>
volatile uint64_t g_present_count;
int main(void) {
  Config legacy = config_defaults();
  legacy.face_buttons = FACE_LABEL;
  legacy.menu_confirm = MENU_CONFIRM_SOUTH;
  config_store_loaded(&legacy);
  config_runtime_init(&legacy);
  ControllerMap m, parsed;
  SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
  assert(SDL_Init(SDL_INIT_GAMEPAD));
  SDL_VirtualJoystickDesc desc;
  SDL_INIT_INTERFACE(&desc);
  desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
  desc.nbuttons = 16;
  desc.naxes = 6;
  desc.button_mask = 0xffff;
  desc.axis_mask = 0x3f;
  desc.name = "Unified input regression";
  SDL_JoystickID id = SDL_AttachVirtualJoystick(&desc);
  assert(id);
  SDL_Gamepad *pad = SDL_OpenGamepad(id);
  assert(pad);
  SDL_Joystick *joy = SDL_GetGamepadJoystick(pad);
  char guid[33];
  SDL_GUIDToString(SDL_GetJoystickGUID(joy), guid, sizeof guid);
  char *native_mapping = SDL_GetGamepadMapping(pad);
  assert(native_mapping);
  SDL_SetJoystickVirtualAxis(joy, 4, -32768);
  SDL_SetJoystickVirtualAxis(joy, 5, -32768);
  SDL_UpdateJoysticks();
  controller_map_identity(&m, guid);
  assert(controller_map_bind(&m, CM_A, CM_B + 1));
  assert(m.source[CM_A] == CM_B + 1 && m.source[CM_B] == CM_A + 1);
  assert(controller_map_bind(&m, CM_X, CM_Y + 1));
  assert(!controller_map_bind(&m, CM_RY, CM_ZL + 1));
  assert(!controller_map_bind(&m, CM_ZL, CM_RY + 1));
  char text[256];
  controller_map_format(&m, text, sizeof text);
  assert(controller_map_parse(text, &parsed) && !memcmp(&parsed, &m, sizeof m));
  char bad[256];
  snprintf(bad, sizeof bad,
           "%s|1,1,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20", guid);
  assert(!controller_map_parse(bad, &parsed));
  assert(!controller_map_parse("", &parsed));
  assert(!controller_map_parse("bad|1,2", &parsed));
  controller_map_format(&m, legacy.controller_map,
                        sizeof legacy.controller_map);
  config_store_loaded(&legacy);
  config_runtime_init(&legacy);
  controller_sample(pad);
  assert(host_controller_map_active() &&
         menu_confirm_policy_now() == MENU_CONFIRM_ORIGINAL);
  int raw[CM_COUNT] = {0}, out[CM_COUNT];
  for (unsigned bits = 0; bits < 65536; bits++) {
    for (int i = 0; i < 16; i++)
      raw[i] = (bits >> i & 1) ? 32767 : 0;
    controller_map_apply(&m, raw, out);
    for (int i = 0; i < 16; i++)
      assert(out[i] == raw[m.source[i] - 1]);
    // Exercise the actual game action translator and host menu policy, with
    // conflicting legacy settings.
    uint64_t active = 0;
    if (out[CM_A])
      active |= (1ull << ACT_MENU_CONFIRM) | (1ull << ACT_TOWN_INTERACT);
    if (out[CM_B])
      active |= (1ull << ACT_MENU_CANCEL) | (1ull << ACT_TOWN_CANCEL);
    uint32_t menu = act_view(ACT_VIEW_MB2, 0, active, false),
             town = act_view(ACT_VIEW_TOWN, 0, active, false);
    int confirm, cancel;
    menu_confirm_buttons(menu_confirm_policy_now(), 1, 0, out[CM_A] != 0,
                         out[CM_B] != 0, &confirm, &cancel);
    assert(confirm == ((menu & 0x2000u) != 0) &&
           cancel == ((menu & 0x4000u) != 0));
    assert((menu & 0x6000u) == (town & 0x6000u));
  }
  memset(raw, 0, sizeof raw);
  raw[CM_ZL] = 32767;
  controller_map_apply(&m, raw, out);
  assert(out[CM_RY] == 0 && out[CM_LY] == 0);
  assert(controller_map_bind(&m, CM_RY, -(CM_LY + 1)));
  memset(raw, 0, sizeof raw);
  raw[CM_LY] = -32768;
  controller_map_apply(&m, raw, out);
  assert(out[CM_RY] == 32767);
  // Real SDL virtual device through the production sampler and all its
  // consumers.
  assert(SDL_SetJoystickVirtualButton(joy, 0, true));
  SDL_UpdateJoysticks();
  controller_sample(pad);
  assert(SDL_GetGamepadButton(
      pad, SDL_GAMEPAD_BUTTON_SOUTH)); // Native SDL remains unchanged.
  assert(controller_button(pad, SDL_GAMEPAD_BUTTON_EAST)); // Calibrated game A.
  assert(!controller_button(pad, SDL_GAMEPAD_BUTTON_SOUTH));
  assert(host_controller_dialog_control(CM_B) == 1 &&
         host_controller_dialog_control(CM_A) == 0);
  host_controller_capture(true);
  controller_sample(pad);
  assert(!controller_button(pad, SDL_GAMEPAD_BUTTON_EAST));
  host_controller_capture(false);
  controller_sample(pad);
  assert(!controller_button(pad, SDL_GAMEPAD_BUTTON_EAST));
  SDL_SetJoystickVirtualButton(joy, 0, false);
  SDL_UpdateJoysticks();
  controller_sample(pad);
  SDL_SetJoystickVirtualButton(joy, 0, true);
  SDL_UpdateJoysticks();
  controller_sample(pad);
  assert(controller_button(pad, SDL_GAMEPAD_BUTTON_EAST));
  SDL_SetJoystickVirtualButton(joy, 0, false);
  SDL_SetJoystickVirtualAxis(joy, 4, 32767);
  SDL_UpdateJoysticks();
  controller_sample(pad);
  assert(controller_axis(pad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER) > 8000);
  assert(controller_axis(pad, SDL_GAMEPAD_AXIS_LEFTY) == 0 &&
         controller_axis(pad, SDL_GAMEPAD_AXIS_RIGHTY) == 0);
  char *after_mapping = SDL_GetGamepadMapping(pad);
  assert(!strcmp(native_mapping, after_mapping));
  SDL_free(native_mapping);
  SDL_free(after_mapping);
  SDL_CloseGamepad(pad);
  SDL_DetachVirtualJoystick(id);
  controller_sample(NULL);
  assert(!host_controller_map_active());
  SDL_Quit();
  puts("PASS: production SDL sampler, shared game/menu/dialog controls, "
       "capture-release fence, typed axes and persistence format");
}
