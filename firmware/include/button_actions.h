/* SPDX-License-Identifier: MIT */
#ifndef BUTTON_ACTIONS_H
#define BUTTON_ACTIONS_H
#include <stdbool.h>
#include <stdint.h>
enum { BUTTON_SINGLE_MS=350, BUTTON_SKIP_MS=1000, BUTTON_REDIAL_MS=3000,
       BUTTON_PULSE_MS=40, BUTTON_HOST_HOLD_MS=2000 };
typedef struct {
  bool armed, previous[3], long_side[2], pending, active, delivered, releasing;
  uint32_t pressed_at[3], released_at, sent_at;
  uint8_t masks[16], read, write;
  uint16_t durations[16];
  uint32_t overflows;
} button_actions_t;
void button_actions_reset(button_actions_t *s);
void button_actions_update(button_actions_t *s, bool up, bool down, bool center, uint32_t now);
void button_actions_service(button_actions_t *s,uint32_t now,
                           bool (*ready)(void),void (*report)(uint8_t));
#endif
