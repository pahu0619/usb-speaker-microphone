#include "audio_diagnostics.h"
/* SPDX-License-Identifier: MIT */
#include "audio_manager.h"
#include "audio_sync.h"
#include "board_control.h"
#include "board_i2s.h"
#include "codec_output.h"
#include "usb_device.h"
#include "app_config.h"
#include "stream_usb.h"
static codec_output_t output;
static bool started;
static uint8_t identify_attempts;
static uint32_t identify_deadline;
static bool unplug_waiting;
static uint32_t unplug_since;
static uint32_t generation;
static bool retry_waiting, healthy;
static uint8_t retry_level;
static uint32_t retry_deadline, healthy_since;

static bool recoverable(const audio_state_t *hw) {
  if(hw->fault_code==2)
    return audio_diagnostics.route_failure==1 || audio_diagnostics.route_failure==6 ||
           (audio_diagnostics.route_failure==0 && nau_diag_operation!=0);
  return hw->fault_code==3 || hw->fault_code==4 || hw->fault_code==11 ||
         hw->fault_code==12 || hw->fault_code==14 || hw->fault_code==15;
}

static void speaker(void *ctx,bool on) {(void)ctx;board_speaker_enable(on);}

static void stop(audio_state_t *hw) {
  board_speaker_enable(false);
  if(started)board_i2s_stop();
  board_audio_power_off();
  started=false;identify_attempts=0;hw->codec_ready=false;hw->output_muted=true;
  audio_sync_service(false);
}

void audio_manager_service(audio_state_t *hw,uint32_t now,bool enabled) {
  const radiomic_usb_state_t *usb=radiomic_usb_state();
  bool needed=enabled && usb->configured && !usb->suspended &&
              (usb->controls.playback_active || usb->controls.capture_active);
  if(hw->fault) {
    stop(hw);
    healthy=false;
    if(recoverable(hw)) {
      if(!needed) {retry_waiting=false;return;}
      if(!retry_waiting) {
        static const uint16_t waits[]={250,500,1000,5000};
        retry_deadline=now+waits[retry_level];
        if(retry_level<3)++retry_level;
        retry_waiting=true;
        audio_diagnostics.last_fault=hw->fault_code;
        audio_diagnostics.last_route=audio_diagnostics.route_failure;
        audio_diagnostics.last_bus=board_codec_bus_failure();
        audio_diagnostics.recovery_phase=1;
        return;
      }
      if((int32_t)(now-retry_deadline)<0)return;
      retry_waiting=false;hw->fault=false;hw->fault_code=0;
      ++audio_diagnostics.recovery_attempts;
      audio_diagnostics.recovery_phase=2;
      return;  
    }
    retry_waiting=false;
    audio_diagnostics.recovery_phase=3;  
    bool timeout_only=enabled && usb->configured && !usb->suspended &&
      hw->fault_code==2 && audio_diagnostics.route_failure==3 && !hw->jack_inserted;
    if(!timeout_only){unplug_waiting=false;return;}
    if(!unplug_waiting){unplug_waiting=true;unplug_since=now;return;}
    if((uint32_t)(now-unplug_since)<200)return;
    hw->fault=false;hw->fault_code=0;unplug_waiting=false;
     
    return;
  }
  unplug_waiting=false;
  retry_waiting=false;
  if(!needed){stop(hw);healthy=false;return;}
  if(!started) {
    if(identify_attempts && (int32_t)(now-identify_deadline)<0)return;
    hw->output_muted=true;
    board_speaker_enable(false);
    board_codec_core_enable(true);board_delay_ms(2);
    board_oscillator_enable(true);board_delay_ms(2);
    uint16_t identity=0;
    nau_diag_clear();
    bool bus_ok=board_codec_bus_init();
    bool identified=bus_ok && nau88l24_identify(board_codec_bus(),&identity);
    hw->codec_id=identity;

    ++identify_attempts;
    if(bus_ok && !identified && nau_diag_operation==1 &&
       board_codec_bus_failure()==2 && identify_attempts<3) {
      identify_deadline=now+20;
      return;
    }
    bool paths_ok=identified && nau88l24_start_paths(board_codec_bus(),RADIOMIC_MIC_GAIN_DB);
    if(!paths_ok) {

      hw->fault=true;
      hw->fault_code=!bus_ok?11:(!identified?(nau_diag_operation?12:13):(nau_diag_operation==1?14:(nau_diag_operation==2?15:16)));
      audio_diagnostics.route_failure=nau_diag_register;
      audio_diagnostics.output_step=board_codec_bus_failure();
      stop(hw);return;
    }
    if(!audio_diagnostics_capture(board_codec_bus())) {
      hw->fault=true;hw->fault_code=4;stop(hw);return;
    }
    codec_output_init(&output,board_codec_bus(),speaker,NULL);

    stream_usb_restart();
    if(!board_i2s_start()) {hw->fault=true;hw->fault_code=3;stop(hw);return;}
    started=true;identify_attempts=0;hw->codec_ready=true;
    generation=usb->generation;audio_sync_service(false);
  }
  if(generation!=usb->generation) {
    generation=usb->generation;audio_sync_service(false);
  }
  codec_output_kind_t target=CODEC_OUTPUT_NONE;
  if(usb->controls.playback_active && !usb->controls.playback_mute)
    target=hw->jack_inserted?CODEC_OUTPUT_EARPHONE:CODEC_OUTPUT_SPEAKER;
  codec_output_request(&output,target,now);
  hw->output_muted=!output.ready;
  if(output.ready) {
    if(!healthy){healthy=true;healthy_since=now;}
    if((uint32_t)(now-healthy_since)>=5000) {
      retry_level=0;
      if(audio_diagnostics.recovery_phase==2)++audio_diagnostics.recovery_successes;
      audio_diagnostics.recovery_phase=0;
    }
  } else healthy=false;
  if(!codec_output_service(&output,now)) {hw->fault=true;hw->fault_code=2;stop(hw);return;}
  hw->output_muted=!output.ready;
  audio_sync_service(usb->controls.playback_active && hw->codec_ready);
}
