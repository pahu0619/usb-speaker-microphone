/* SPDX-License-Identifier: MIT */
#ifndef RADIOMIC_BUTTONS_H
#define RADIOMIC_BUTTONS_H
#include <stdbool.h>
#include <stdint.h>
typedef struct {
  bool candidate, stable;
  uint32_t since;
} button_filter_t;
bool button_update(button_filter_t *b, bool pressed, uint32_t now_ms);

enum { HID_PLAY_PAUSE = 0x00cd, HID_VOLUME_UP = 0x00e9,
       HID_VOLUME_DOWN = 0x00ea };
#endif
