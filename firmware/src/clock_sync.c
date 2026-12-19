/* SPDX-License-Identifier: MIT */
#include "clock_sync.h"
#include <string.h>

void clock_sync_reset(clock_sync_t *s) {memset(s,0,sizeof(*s));s->smoothed=48u<<14;}

uint32_t clock_sync_observe(clock_sync_t *s,uint16_t sof,uint32_t frames) {
  sof &= 2047;
  if(!s->initialized) {
    s->initialized=true;s->last_sof=sof;
    audio_feedback_update(&s->feedback,frames,0);return s->smoothed;
  }
  uint16_t elapsed=(uint16_t)((sof-s->last_sof)&2047);
  if(!elapsed)return s->smoothed;
  if(elapsed>1024) {
    clock_sync_reset(s);return clock_sync_observe(s,sof,frames);
  }
  s->last_sof=sof;
  uint32_t value=audio_feedback_update(&s->feedback,frames,elapsed);
   
  s->smoothed=(uint32_t)(((uint64_t)s->smoothed*7+value+4)/8);
  return s->smoothed;
}
