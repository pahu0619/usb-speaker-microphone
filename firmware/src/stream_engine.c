#include "audio_diagnostics.h"
/* SPDX-License-Identifier: MIT */
#include "stream_engine.h"
#include <string.h>
 
static const uint16_t volume_q15[61] = {
  33, 37, 41, 46, 52, 58, 65, 73, 82, 92, 104, 116, 130, 146, 164, 184, 207, 232, 260, 292, 328, 368, 413, 463, 519, 583, 654, 734, 823, 924, 1036, 1163, 1305, 1464, 1642, 1843, 2068, 2320, 2603, 2920, 3277, 3677, 4125, 4629, 5193, 5827, 6538, 7336, 8231, 9235, 10362, 11627, 13045, 14637, 16423, 18427, 20675, 23198, 26029, 29205, 32768
};

uint16_t stream_volume_gain(int16_t db256) {
  if(db256 < -60*256 || db256 > 0)return 0;
  unsigned position=(unsigned)(db256+60*256);
  unsigned index=position/256, fraction=position%256;
  if(index>=60)return volume_q15[60];
  return (uint16_t)(volume_q15[index]+
    ((uint32_t)(volume_q15[index+1]-volume_q15[index])*fraction+128u)/256u);
}

void stream_engine_reset(stream_engine_t *e) { memset(e, 0, sizeof(*e)); }

bool stream_engine_receive(stream_engine_t *e, const uint8_t *p, size_t n) {
  if (!p || n > 196 || n % 4) { ++e->malformed_packets; return false; }
  for (size_t i = 0; i < n; i += 4) {
    int16_t l = (int16_t)((uint16_t)p[i] | (uint16_t)p[i+1] << 8);
    int16_t r = (int16_t)((uint16_t)p[i+2] | (uint16_t)p[i+3] << 8);
    int16_t mono = audio_downmix(l, r);
    ++audio_diagnostics.received_frames;
    if(mono) ++audio_diagnostics.nonzero_frames;
    uint16_t peak=(uint16_t)(mono<0?-(int32_t)mono:mono);
    if(peak>audio_diagnostics.received_peak)audio_diagnostics.received_peak=peak;
    audio_ring_push(&e->playback, &mono, 1);
  }
  return true;
}

void stream_engine_playback(stream_engine_t *e, const audio_state_t *s,
                            const usb_controls_t *c, int16_t *out, size_t n) {
  bool active = s->configured && !s->suspended && s->codec_ready && !s->fault &&
                !s->output_muted && c->playback_active;
   
  uint16_t target = 0;
  if (active && !c->playback_mute && c->playback_volume_db256 >= -60*256 &&
      c->playback_volume_db256 <= 0)
    target = stream_volume_gain(c->playback_volume_db256);
  audio_diagnostics.volume_db256=c->playback_volume_db256;
  audio_diagnostics.stream_flags=(uint8_t)((c->playback_active?1:0)|(c->playback_mute?2:0)|(active?4:0));
  if (!e->primed && (uint32_t)(e->playback.write_pos - e->playback.read_pos) >= 96)
    e->primed = true;
  for (size_t i = 0; i < n; ++i) {
    int16_t sample = 0;
    if (e->primed) audio_ring_pop(&e->playback, &sample, 1);
    if (!active || c->playback_mute) e->gain_q15 = 0;
    else if (e->gain_q15 < target) {
      uint32_t next = e->gain_q15 + 256u;
      e->gain_q15 = next > target ? target : (uint16_t)next;
    } else if (e->gain_q15 > target) {
      e->gain_q15 = e->gain_q15 - target > 256 ? e->gain_q15 - 256 : target;
    }
    int16_t mono = (int16_t)((int32_t)sample * e->gain_q15 / 32768);
    out[2*i] = out[2*i+1] = mono;
    ++audio_diagnostics.rendered_frames;
    uint16_t peak=(uint16_t)(mono<0?-(int32_t)mono:mono);
    if(peak>audio_diagnostics.rendered_peak)audio_diagnostics.rendered_peak=peak;
  }
  audio_diagnostics.gain=e->gain_q15;
  audio_diagnostics.underruns=e->playback.underruns;
  if (e->primed)audio_diagnostics.stream_flags|=8;
  if (e->playback.read_pos == e->playback.write_pos) e->primed = false;
}

void stream_engine_capture(const audio_state_t *s, const usb_controls_t *c,
                           const int16_t *in, int16_t *out, size_t n) {
  if (!c->capture_active || c->capture_mute || !audio_mic_allowed(s)) {
    memset(out, 0, n * sizeof(*out));
    return;
  }
  for (size_t i = 0; i < n; ++i) out[i] = in[2*i];
}
