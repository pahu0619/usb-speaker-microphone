/* SPDX-License-Identifier: MIT */
#include "button_actions.h"
#include <string.h>

void button_actions_reset(button_actions_t *s) { memset(s,0,sizeof(*s)); }

static void enqueue(button_actions_t *s,uint8_t mask,uint16_t ms) {
  uint8_t next=(uint8_t)((s->write+1)&15);
  if(next==s->read) {

    ++s->overflows; s->read=s->write=0; s->armed=false;
    s->pending=false; s->active=false; s->delivered=false; s->releasing=true;
    return;
  }
  s->masks[s->write]=mask; s->durations[s->write]=ms; s->write=next;
}

void button_actions_update(button_actions_t *s,bool up,bool down,bool center,uint32_t now) {
  bool input[3]={up,down,center};
  if(!s->armed) {
    if(!up && !down && !center) {
      s->armed=true;
      for(unsigned i=0;i<3;++i)s->previous[i]=false;
    }
    return;
  }

  if(s->pending && !s->previous[2] &&
     (uint32_t)(now-s->released_at)>=BUTTON_SINGLE_MS) {
    enqueue(s,4,BUTTON_PULSE_MS); s->pending=false;
  }
  for(unsigned i=0;i<3;++i) {
    if(input[i] && !s->previous[i]) {
      s->pressed_at[i]=now;
      if(i<2)s->long_side[i]=false;
    }
    if(i<2 && input[i] && !s->long_side[i] &&
       (uint32_t)(now-s->pressed_at[i])>=BUTTON_SKIP_MS) {
      enqueue(s,i==0?8:16,BUTTON_PULSE_MS); s->long_side[i]=true;
    }
    if(!input[i] && s->previous[i]) {
      uint32_t held=now-s->pressed_at[i];
      if(i<2) {
        if(!s->long_side[i]) enqueue(s,held>=BUTTON_SKIP_MS?(i==0?8:16):(i==0?1:2),BUTTON_PULSE_MS);
      } else if(held>=BUTTON_REDIAL_MS) {
        s->pending=false; enqueue(s,32,BUTTON_PULSE_MS);
      } else if(s->pending) {
        s->pending=false; enqueue(s,4,BUTTON_HOST_HOLD_MS);
      } else { s->pending=true; s->released_at=now; }
    }
    s->previous[i]=input[i];
  }
}

void button_actions_service(button_actions_t *s,uint32_t now,
                           bool (*ready)(void),void (*report)(uint8_t)) {

  if(!ready())return;
  if(s->releasing) { report(0); s->releasing=false; return; }
  if(s->active) {
    if(!s->delivered) { s->delivered=true; s->sent_at=now; return; }
    if((uint32_t)(now-s->sent_at)<s->durations[s->read])return;
    report(0); s->active=s->delivered=false;
    s->read=(uint8_t)((s->read+1)&15);
    return;
  }
  if(s->read!=s->write) {
    report(s->masks[s->read]); s->active=true; s->delivered=false;
  }
}
