/* SPDX-License-Identifier: MIT */
#include "buttons.h"
#include "app_config.h"

bool button_update(button_filter_t *b, bool pressed, uint32_t now) {
  if (b->candidate != pressed) {
    b->candidate = pressed;
    b->since = now;
  }
  if ((uint32_t)(now - b->since) >= RADIOMIC_BUTTON_DEBOUNCE_MS) b->stable = b->candidate;
  return b->stable;
}
