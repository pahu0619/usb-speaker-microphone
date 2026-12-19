/* SPDX-License-Identifier: MIT */
#ifndef RADIOMIC_CLOCK_SYNC_H
#define RADIOMIC_CLOCK_SYNC_H
#include "audio_core.h"
typedef struct {
  audio_feedback_t feedback;
  uint16_t last_sof;
  uint32_t smoothed;
  bool initialized;
} clock_sync_t;
void clock_sync_reset(clock_sync_t *s);
 
uint32_t clock_sync_observe(clock_sync_t *s,uint16_t sof,uint32_t frames);
#endif
