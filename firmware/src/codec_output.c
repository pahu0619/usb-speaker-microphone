#include "audio_diagnostics.h"
/* SPDX-License-Identifier: MIT */
#include "codec_output.h"
#include <string.h>

static bool due(uint32_t now,uint32_t deadline) { return (int32_t)(now-deadline)>=0; }

static bool write_reg(codec_output_t *s,uint16_t reg,uint16_t value) {
  if(nau88l24_write(s->bus,reg,value)) return true;
  codec_output_abort(s); return false;
}

void codec_output_abort(codec_output_t *s) {
  s->fault=true; s->ready=false; s->busy=false;
  if(s->speaker_power)s->speaker_power(s->context,false);
}

void codec_output_init(codec_output_t *s,const nau88l24_bus_t *bus,
                        void (*power)(void *,bool),void *context) {
  memset(s,0,sizeof(*s)); s->bus=bus; s->speaker_power=power; s->context=context;
  s->attenuation=30;
  if(!bus || !power) {s->fault=true;return;}
  power(context,false);
}

void codec_output_request(codec_output_t *s,codec_output_kind_t target,uint32_t now) {
  if(s->fault || target>CODEC_OUTPUT_EARPHONE || target==s->target) return;
  s->target=target; s->ready=false; s->busy=true;
  s->step=0; s->drc_step=0; s->deadline=now;
  audio_diagnostics.route_failure=0;
   
  s->speaker_power(s->context,false);
}

bool codec_output_service(codec_output_t *s,uint32_t now) {
  if(s->fault) return false;
  if(!s->busy) {
    if(s->ready && s->applied==CODEC_OUTPUT_EARPHONE && due(now,s->deadline)) {
      uint16_t status;
      if(!nau88l24_read(s->bus,0x81,&status)) {
        audio_diagnostics.route_failure=1;codec_output_abort(s);return false;
      }
      if(status&0x8000) {
        audio_diagnostics.route_failure=2;codec_output_abort(s);return false;
      }
      if(!(status&0x0008)) {
        audio_diagnostics.route_failure=6;codec_output_abort(s);return false;
      }
      s->deadline=now+10;
    }
    return true;
  }
  if(!due(now,s->deadline)) return true;
  audio_diagnostics.output_step=s->step;
  switch(s->step) {
     
    case 0: if(!write_reg(s,0x6d,0)) return false; break;
    case 1: if(!write_reg(s,0x6e,0)) return false; break;
    case 2:
      if(s->hp_on && s->attenuation<30) {
        ++s->attenuation;
        if(!write_reg(s,0x7b,(uint16_t)(0x1e00|s->attenuation))) return false;
        s->deadline=now+10; return true;
      }
      if(!write_reg(s,0x6b,0xc001)) return false;
      break;
    case 3: if(!write_reg(s,0x7f,0x300c)) return false; break;  
    case 4:
      if(!write_reg(s,0x80,s->pump_on?0x3020:0x3000)) return false;
      break;
    case 5:
      if(!write_reg(s,0x7f,0x3000)) return false;
      s->hp_on=false; break;
    case 6: if(!write_reg(s,0x6b,0)) return false; break;
    case 7:
      if(!write_reg(s,0x80,0x3000)) return false;
      s->pump_on=false;
      break;
    case 8: {

      static const uint8_t drc_regs[6]={0x45,0x02,0x46,0x47,0x48,0x45};
      static const uint16_t drc_values[6]={0x1486,0x50b1,0x0f12,0x01d7,0x3457,0x9880};
      uint8_t count=s->target==CODEC_OUTPUT_SPEAKER?6:2;
      if(s->drc_step<count) {
        uint8_t i=s->drc_step++;
         
        uint16_t value=(i==1 && s->target!=CODEC_OUTPUT_SPEAKER)?0x50b0:drc_values[i];
        if(!write_reg(s,drc_regs[i],value))return false;
        return true;
      }
      if(s->drc_step==count) {
        uint16_t control;
        if(!nau88l24_read(s->bus,0x45,&control)) {
          audio_diagnostics.route_failure=1;codec_output_abort(s);return false;
        }
        uint16_t expected=s->target==CODEC_OUTPUT_SPEAKER?0x9880:0x1486;
        if((control&0xbf9f)!=(expected&0xbf9f)) {
          audio_diagnostics.route_failure=8;codec_output_abort(s);return false;
        }
        ++s->drc_step;return true;
      }
      if(s->drc_step==count+1) {
        uint16_t clock;
        if(!nau88l24_read(s->bus,0x02,&clock)) {
          audio_diagnostics.route_failure=1;codec_output_abort(s);return false;
        }
        uint16_t expected=s->target==CODEC_OUTPUT_SPEAKER?0x50b1:0x50b0;
        if(clock!=expected) {
          audio_diagnostics.route_failure=8;codec_output_abort(s);return false;
        }
        ++s->drc_step;return true;
      }

      if(!write_reg(s,0x50,s->target==CODEC_OUTPUT_EARPHONE?0x2005:0))return false;
      if(s->target==CODEC_OUTPUT_NONE) {
        s->applied=CODEC_OUTPUT_NONE;s->busy=false;return true;
      }
      break;
    }
    default:
      if(s->target==CODEC_OUTPUT_SPEAKER) {
        switch(s->step) {
           
          case 9: if(!write_reg(s,0x6e,13))return false;break;
          case 10:
            s->speaker_power(s->context,true);s->deadline=now+10;break;
          case 11:if(!write_reg(s,0x6d,0x0080))return false;break;
          default:
            s->applied=CODEC_OUTPUT_SPEAKER;s->ready=true;s->busy=false;return true;
        }
      } else {
        switch(s->step) {
          case 9:
            if(!write_reg(s,0x80,0x3020))return false;
            s->pump_on=true;s->pump_deadline=now+100;s->deadline=now+10;break;
          case 10: {
            uint16_t classg;
            if(!nau88l24_read(s->bus,0x50,&classg)) {
              audio_diagnostics.route_failure=1;codec_output_abort(s);return false;
            }
            if((classg&0xff37)!=0x2005) {
              audio_diagnostics.route_failure=7;codec_output_abort(s);return false;
            }
            break;
          }
          case 11: {
            uint16_t control;
            if(!nau88l24_read(s->bus,0x80,&control)) {
              audio_diagnostics.route_failure=1;codec_output_abort(s);return false;
            }
            if((control&0x3320)!=0x3020) {
              audio_diagnostics.route_failure=4;codec_output_abort(s);return false;
            }
            break;
          }

          case 12:if(!write_reg(s,0x6b,0xc001))return false;break;
          case 13:
            s->attenuation=30;if(!write_reg(s,0x7b,0x1e1e))return false;break;
          case 14:if(!write_reg(s,0x68,0x8000))return false;break;
          case 15:if(!write_reg(s,0x7f,0x300c))return false;break;
          case 16:if(!write_reg(s,0x7f,0x300f))return false;s->hp_on=true;break;
          case 17: {
            uint16_t status;
            if(!nau88l24_read(s->bus,0x81,&status)) {
              audio_diagnostics.route_failure=1;codec_output_abort(s);return false;
            }
            if(status&0x8000) {
              audio_diagnostics.route_failure=2;codec_output_abort(s);return false;
            }

            if(!(status&0x0008)) {
              if(due(now,s->pump_deadline)) {
                audio_diagnostics.route_failure=3;codec_output_abort(s);return false;
              }
              s->deadline=now+1;return true;
            }
            break;
          }
          case 18:if(!write_reg(s,0x80,0x0020))return false;break;
          case 19:if(!write_reg(s,0x6b,1))return false;break;
          case 20: {
            uint16_t status;
            if(!nau88l24_read(s->bus,0x81,&status)) {
              audio_diagnostics.route_failure=1;codec_output_abort(s);return false;
            }
            if(status&0x8000) {
              audio_diagnostics.route_failure=2;codec_output_abort(s);return false;
            }
            if(!(status&8)) {
              audio_diagnostics.route_failure=6;codec_output_abort(s);return false;
            }
            break;
          }
          case 21:
             
            if(s->attenuation>0) {
              --s->attenuation;
              if(!write_reg(s,0x7b,(uint16_t)(0x1e00|s->attenuation)))return false;
              s->deadline=now+10;return true;
            }
            s->applied=CODEC_OUTPUT_EARPHONE;s->ready=true;s->busy=false;
            s->deadline=now+10;return true;
          default:codec_output_abort(s);return false;
        }
      }
      break;
  }
  ++s->step;
  return true;
}

