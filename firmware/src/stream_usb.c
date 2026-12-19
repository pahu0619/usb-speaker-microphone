/* SPDX-License-Identifier: MIT */
#include "stream_usb.h"
#include "stream_engine.h"
#include "usb_device.h"
#include "tusb.h"
#include <string.h>
static stream_engine_t engine;
static uint32_t generation;
static bool mic_was_allowed;
static bool discard_capture = true;
 
void stream_usb_restart(void) {
  generation=radiomic_usb_state()->generation;
  stream_engine_reset(&engine);
  tud_audio_clear_ep_in_ff();tud_audio_clear_ep_out_ff();
  tud_audio_n_set_ep_in_fifo_threshold(0,96);
  mic_was_allowed=false;discard_capture=true;
}

static audio_state_t merge(const audio_state_t *hw) {
  const radiomic_usb_state_t *usb = radiomic_usb_state();
  audio_state_t result = *hw;
  result.configured = usb->configured;
  result.suspended = usb->suspended;
  return result;
}

void stream_usb_service(const audio_state_t *hw) {
  const radiomic_usb_state_t *usb = radiomic_usb_state();
  audio_state_t s = merge(hw);
  if (generation != usb->generation) {
    stream_usb_restart();
  }
  bool allowed = audio_mic_allowed(&s) && usb->controls.capture_active && !usb->controls.capture_mute;
  if (mic_was_allowed && !allowed) tud_audio_clear_ep_in_ff();
  if (!allowed || !mic_was_allowed) discard_capture=true;
  mic_was_allowed = allowed;
  if (!s.configured || s.suspended || !usb->controls.playback_active) return;
  uint8_t packet[196];
   
  for (unsigned i = 0; i < 8 && tud_audio_available() >= 4; ++i) {
    uint16_t n = tud_audio_available();
    if (n > sizeof(packet)) n = sizeof(packet);
    n -= n % 4;
    uint16_t got = tud_audio_read(packet, n);
    if (!stream_engine_receive(&engine, packet, got)) break;
  }
}

void stream_usb_render(const audio_state_t *hw, int16_t *out, size_t n) {
  audio_state_t s = merge(hw);
  stream_engine_playback(&engine, &s, &radiomic_usb_state()->controls, out, n);
}

bool stream_usb_capture(const audio_state_t *hw, const int16_t *in, size_t n) {
  if (!n || n > 49) return false;
  stream_usb_service(hw);
  audio_state_t s = merge(hw);
  const usb_controls_t *controls = &radiomic_usb_state()->controls;
  if (!s.configured || s.suspended || !controls->capture_active) return false;
  int16_t mono[49];
  stream_engine_capture(&s, controls, in, mono, n);

  if (discard_capture) memset(mono,0,n*sizeof(*mono));

  bool written=tud_audio_write(mono, (uint16_t)(n * 2)) == n * 2;
  if(written && audio_mic_allowed(&s) && !controls->capture_mute) discard_capture=false;
  return written;
}
