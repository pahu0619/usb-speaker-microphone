/* SPDX-License-Identifier: MIT */
#include "audio_sync.h"
#include "clock_sync.h"
#include "board_i2s.h"
#include "usb_device.h"
#include <stdatomic.h>
#include "tusb.h"
static atomic_uint sequence,sampled_sof,sampled_frames;
static clock_sync_t clock_state;
static unsigned consumed;
static bool was_enabled;

void tud_audio_feedback_interval_isr(uint8_t function,uint32_t sof,uint8_t interval_shift) {
  (void)interval_shift;

  if(function || (sof&127u))return;
  atomic_fetch_add(&sequence,1);
  atomic_store(&sampled_sof,sof);
  atomic_store(&sampled_frames,board_i2s_frames());
  atomic_fetch_add(&sequence,1);
}

void audio_sync_service(bool enabled) {
  if(!enabled) {
    if(was_enabled)tud_sof_cb_enable(false);
    was_enabled=false;return;
  }
  if(!was_enabled) {
    clock_sync_reset(&clock_state);consumed=atomic_load(&sequence);was_enabled=true;
    radiomic_usb_feedback(48u<<14);

    tud_sof_cb_enable(true);return;
  }
  unsigned before,after,sof=0,frames=0;
   
  for(unsigned attempt=0;attempt<3;++attempt) {
    before=atomic_load(&sequence);
    if(before==consumed || (before&1))return;
    sof=atomic_load(&sampled_sof);frames=atomic_load(&sampled_frames);
    after=atomic_load(&sequence);
    if(before==after) {
      consumed=after;
      radiomic_usb_feedback(clock_sync_observe(&clock_state,(uint16_t)sof,frames));
      return;
    }
  }
}

uint32_t audio_sync_sample_count(void){return atomic_load(&sequence)/2u;}
