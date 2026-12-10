#include "controller_map.h"
#include "config.h"
#include "log.h"

// One snapshot feeds gameplay, actions, menu navigation and binding capture.
static SDL_SpinLock controller_state_lock;
static int controller_raw_values[CM_COUNT], controller_values[CM_COUNT],
    controller_sources[CM_COUNT];
static char controller_guid[33];
static SDL_AtomicInt controller_calibrated, controller_recording;
static const SDL_GamepadButton controller_sdl_buttons[16] = {
    SDL_GAMEPAD_BUTTON_EAST,          SDL_GAMEPAD_BUTTON_SOUTH,
    SDL_GAMEPAD_BUTTON_NORTH,         SDL_GAMEPAD_BUTTON_WEST,
    SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER,
    SDL_GAMEPAD_BUTTON_INVALID,       SDL_GAMEPAD_BUTTON_INVALID,
    SDL_GAMEPAD_BUTTON_START,         SDL_GAMEPAD_BUTTON_BACK,
    SDL_GAMEPAD_BUTTON_DPAD_UP,       SDL_GAMEPAD_BUTTON_DPAD_DOWN,
    SDL_GAMEPAD_BUTTON_DPAD_LEFT,     SDL_GAMEPAD_BUTTON_DPAD_RIGHT,
    SDL_GAMEPAD_BUTTON_LEFT_STICK,    SDL_GAMEPAD_BUTTON_RIGHT_STICK};
bool host_controller_map_active(void) {
  return SDL_GetAtomicInt(&controller_calibrated) != 0;
}
void host_controller_capture(bool capture) {
  SDL_SetAtomicInt(&controller_recording, capture);
}
void host_controller_raw(int values[CM_COUNT], char guid[33]) {
  SDL_LockSpinlock(&controller_state_lock);
  memcpy(values, controller_raw_values, sizeof controller_raw_values);
  memcpy(guid, controller_guid, 33);
  SDL_UnlockSpinlock(&controller_state_lock);
}
int host_controller_dialog_control(int raw_control) {
  if (!host_controller_map_active())
    return -1;
  int result = -2;
  SDL_LockSpinlock(&controller_state_lock);
  if (controller_sources[CM_A] == raw_control + 1)
    result = 1;
  else if (controller_sources[CM_B] == raw_control + 1)
    result = 0;
  SDL_UnlockSpinlock(&controller_state_lock);
  return result;
}
bool controller_button(SDL_Gamepad *p, SDL_GamepadButton button) {
  (void)p;
  for (int i = 0; i < 16; i++)
    if (controller_sdl_buttons[i] == button) {
      SDL_LockSpinlock(&controller_state_lock);
      bool held = controller_values[i] > 8000;
      SDL_UnlockSpinlock(&controller_state_lock);
      return held;
    }
  return false;
}
Sint16 controller_axis(SDL_Gamepad *p, SDL_GamepadAxis axis) {
  (void)p;
  int index;
  switch (axis) {
  case SDL_GAMEPAD_AXIS_LEFTX:
    index = CM_LX;
    break;
  case SDL_GAMEPAD_AXIS_LEFTY:
    index = CM_LY;
    break;
  case SDL_GAMEPAD_AXIS_RIGHTX:
    index = CM_RX;
    break;
  case SDL_GAMEPAD_AXIS_RIGHTY:
    index = CM_RY;
    break;
  case SDL_GAMEPAD_AXIS_LEFT_TRIGGER:
    index = CM_ZL;
    break;
  case SDL_GAMEPAD_AXIS_RIGHT_TRIGGER:
    index = CM_ZR;
    break;
  default:
    return 0;
  }
  SDL_LockSpinlock(&controller_state_lock);
  int value = controller_values[index];
  SDL_UnlockSpinlock(&controller_state_lock);
  return (Sint16)value;
}
void controller_sample(SDL_Gamepad *pad) {
  static char previous_profile[256];
  static SDL_Gamepad *previous_pad;
  static bool wait_neutral;
  char profile[256], guid[33] = "";
  int raw[CM_COUNT] = {0}, output[CM_COUNT] = {0};
  config_live_controller_map(profile, sizeof profile);
  if (pad) {
    SDL_GUIDToString(SDL_GetJoystickGUID(SDL_GetGamepadJoystick(pad)), guid,
                     sizeof guid);
    for (int i = 0; i < 16; i++)
      if (controller_sdl_buttons[i] != SDL_GAMEPAD_BUTTON_INVALID)
        raw[i] =
            SDL_GetGamepadButton(pad, controller_sdl_buttons[i]) ? 32767 : 0;
    raw[CM_ZL] = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER);
    raw[CM_ZR] = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER);
    for (int i = 0; i < 4; i++)
      raw[CM_LX + i] = SDL_GetGamepadAxis(pad, (SDL_GamepadAxis)i);
  }
  ControllerMap mapping;
  bool calibrated =
      controller_map_parse(profile, &mapping) && !strcmp(mapping.guid, guid);
  if (!calibrated)
    controller_map_identity(&mapping, guid);
  if (previous_pad != pad || strcmp(previous_profile, profile)) {
    wait_neutral = true;
    previous_pad = pad;
    SDL_strlcpy(previous_profile, profile, sizeof previous_profile);
    if (pad) {
      rt_log("[controller] unified calibration %s, device %s, profile %s\n",
             calibrated ? "active" : "off", guid, profile);
      char *native = SDL_GetGamepadMapping(pad);
      rt_log("[controller] native SDL mapping (unchanged): %s\n",
             native ? native : "none");
      SDL_free(native);
    }
  }
  bool recording = SDL_GetAtomicInt(&controller_recording) != 0, neutral = true;
  for (int i = 0; i < CM_COUNT; i++)
    if (abs(raw[i]) > (i < CM_LX ? 8000 : 12000))
      neutral = false;
  if (recording)
    wait_neutral = true;
  else if (neutral)
    wait_neutral = false;
  if (!recording && !wait_neutral)
    controller_map_apply(&mapping, raw, output);
  SDL_LockSpinlock(&controller_state_lock);
  memcpy(controller_raw_values, raw, sizeof raw);
  memcpy(controller_values, output, sizeof output);
  memcpy(controller_sources, mapping.source, sizeof controller_sources);
  memcpy(controller_guid, guid, sizeof guid);
  SDL_UnlockSpinlock(&controller_state_lock);
  SDL_SetAtomicInt(&controller_calibrated, calibrated);
}
