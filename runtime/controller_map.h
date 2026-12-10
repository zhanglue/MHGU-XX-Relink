// One device-input calibration layer. Outputs use the game's A/B/X/Y semantics.
#pragma once
#include <SDL3/SDL.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef __cplusplus
extern "C" {
#endif
enum {
  CM_A,
  CM_B,
  CM_X,
  CM_Y,
  CM_L,
  CM_R,
  CM_ZL,
  CM_ZR,
  CM_START,
  CM_SELECT,
  CM_UP,
  CM_DOWN,
  CM_LEFT,
  CM_RIGHT,
  CM_L3,
  CM_R3,
  CM_LX,
  CM_LY,
  CM_RX,
  CM_RY,
  CM_COUNT
};
typedef struct {
  char guid[33];
  int source[CM_COUNT];
} ControllerMap;
static inline void controller_map_identity(ControllerMap *m, const char *guid) {
  memset(m, 0, sizeof *m);
  snprintf(m->guid, sizeof m->guid, "%s", guid);
  for (int i = 0; i < CM_COUNT; i++)
    m->source[i] = i + 1;
}
static inline bool controller_map_source_valid(int target, int source) {
  if (target < 0 || target >= CM_COUNT || source == 0 || source < -CM_COUNT ||
      source > CM_COUNT)
    return false;
  int index = abs(source) - 1;
  if (target >= CM_LX)
    return index >= CM_LX;
  if (source < 0 || index >= CM_LX)
    return false;
  if (target == CM_ZL || target == CM_ZR)
    return index == CM_ZL || index == CM_ZR;
  return index != CM_ZL && index != CM_ZR;
}
static inline bool controller_map_parse(const char *text, ControllerMap *m) {
  if (strlen(text) < 34 || text[32] != '|')
    return false;
  ControllerMap next;
  memset(&next, 0, sizeof next);
  memcpy(next.guid, text, 32);
  for (int i = 0; i < 32; i++)
    if (!((text[i] >= '0' && text[i] <= '9') ||
          (text[i] >= 'a' && text[i] <= 'f')))
      return false;
  const char *p = text + 33;
  for (int i = 0; i < CM_COUNT; i++) {
    char *end;
    long value = strtol(p, &end, 10);
    if (end == p || value < -CM_COUNT || value > CM_COUNT ||
        !controller_map_source_valid(i, (int)value))
      return false;
    next.source[i] = (int)value;
    if (i + 1 < CM_COUNT) {
      if (*end != ',')
        return false;
      p = end + 1;
    } else if (*end)
      return false;
    for (int j = 0; j < i; j++)
      if (abs(next.source[j]) == abs(next.source[i]))
        return false;
  }
  *m = next;
  return true;
}
static inline void controller_map_format(const ControllerMap *m, char *out,
                                         int size) {
  int used = snprintf(out, size, "%s|", m->guid);
  for (int i = 0; i < CM_COUNT && used < size; i++)
    used +=
        snprintf(out + used, size - used, "%s%d", i ? "," : "", m->source[i]);
}
static inline bool controller_map_bind(ControllerMap *m, int target,
                                       int source) {
  if (!controller_map_source_valid(target, source))
    return false;
  int old = m->source[target];
  for (int i = 0; i < CM_COUNT; i++)
    if (i != target && abs(m->source[i]) == abs(source)) {
      if (!controller_map_source_valid(i, old))
        return false;
      m->source[i] = old;
    }
  m->source[target] = source;
  return true;
}
static inline void controller_map_apply(const ControllerMap *m,
                                        const int raw[CM_COUNT],
                                        int out[CM_COUNT]) {
  for (int i = 0; i < CM_COUNT; i++) {
    int source = m->source[i], value = raw[abs(source) - 1];
    if (source < 0)
      value = -value;
    if (i == CM_ZL || i == CM_ZR)
      out[i] = value < 0 ? 0 : value > 32767 ? 32767 : value;
    else
      out[i] = i < CM_LX ? (value > 8000 ? 32767 : 0)
                         : (value < -32767  ? -32767
                            : value > 32767 ? 32767
                                            : value);
  }
}
// Sampling and readers shared by gameplay, actions, menus, capture and Android
// dialogs.
void controller_sample(SDL_Gamepad *pad);
bool controller_button(SDL_Gamepad *pad, SDL_GamepadButton button);
Sint16 controller_axis(SDL_Gamepad *pad, SDL_GamepadAxis axis);
// Host publishes raw SDL values, calibration maps them exactly once, every
// consumer reads the output.
bool host_controller_map_active(void);
void host_controller_capture(bool capture);
void host_controller_raw(int values[CM_COUNT], char guid[33]);
int host_controller_dialog_control(int raw_control);
#ifdef __cplusplus
}
#endif
