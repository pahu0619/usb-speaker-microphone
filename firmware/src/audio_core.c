/* SPDX-License-Identifier: MIT */
#include "audio_core.h"
#include <string.h>

void audio_ring_clear(audio_ring_t *r) {
  memset(r, 0, sizeof(*r));
}

void audio_ring_push(audio_ring_t *r, const int16_t *pcm, size_t n) {
  for (size_t i = 0; i < n; ++i) {
    if ((uint32_t)(r->write_pos - r->read_pos) == AUDIO_RING_FRAMES) {
      ++r->overruns;
      ++r->read_pos;  
    }
    r->samples[r->write_pos++ % AUDIO_RING_FRAMES] = pcm[i];
  }
}

void audio_ring_pop(audio_ring_t *r, int16_t *pcm, size_t n) {
  for (size_t i = 0; i < n; ++i) {
    if (r->read_pos == r->write_pos) {
      ++r->underruns;
      pcm[i] = 0;
    } else {
      pcm[i] = r->samples[r->read_pos++ % AUDIO_RING_FRAMES];
    }
  }
}

int16_t audio_downmix(int16_t l, int16_t r) {
  return (int16_t)(((int32_t)l + (int32_t)r) / 2);
}

static bool active(const audio_state_t *s) {
  return s->configured && !s->suspended && s->codec_ready && !s->fault;
}

bool audio_mic_allowed(const audio_state_t *s) {
  return active(s) && s->ptt_raw && s->ptt_qualified;
}

bool audio_speaker_allowed(const audio_state_t *s) {
  return active(s) && !s->jack_inserted && !s->output_muted;
}

void audio_gate_capture(const audio_state_t *s, int16_t *pcm, size_t n) {
  if (!audio_mic_allowed(s)) memset(pcm, 0, n * sizeof(*pcm));
}

uint32_t audio_feedback_update(audio_feedback_t *f, uint32_t count,
                               uint32_t elapsed) {
  if (!f->initialized) {
    f->initialized = true;
    f->previous_count = count;
    f->feedback_10_14 = 48u << 14;
    return f->feedback_10_14;
  }
  if (elapsed == 0) return f->feedback_10_14;
  uint32_t delta = count - f->previous_count;  
  f->previous_count = count;
   
  if (elapsed > 1024 || delta < 47u * elapsed || delta > 49u * elapsed) {
    f->frame_sum = f->sof_sum = 0;
    return f->feedback_10_14;
  }
  f->frame_sum += delta;
  f->sof_sum += elapsed;
  if (f->sof_sum >= 128) {
    f->feedback_10_14 = (uint32_t)(((uint64_t)f->frame_sum << 14) / f->sof_sum);
    f->frame_sum = f->sof_sum = 0;
  }
  return f->feedback_10_14;
}

uint16_t audio_capture_packet_frames(audio_packet_clock_t *c, uint32_t rate) {
  if (rate < (47u << 14) || rate > (49u << 14)) rate = 48u << 14;
  c->fraction += rate;
  uint16_t frames = (uint16_t)(c->fraction >> 14);
  c->fraction &= (1u << 14) - 1u;
  return frames;
}
