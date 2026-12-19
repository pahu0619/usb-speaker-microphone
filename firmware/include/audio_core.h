/* SPDX-License-Identifier: MIT */
#ifndef RADIOMIC_AUDIO_CORE_H
#define RADIOMIC_AUDIO_CORE_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { AUDIO_RATE = 48000, AUDIO_RING_FRAMES = 1024 };
typedef struct {
  int16_t samples[AUDIO_RING_FRAMES];
  uint32_t read_pos, write_pos, underruns, overruns;
} audio_ring_t;
typedef struct {
  bool configured, suspended, codec_ready, fault;
  bool ptt_raw, ptt_qualified, jack_inserted;
  bool output_muted;  
  uint8_t fault_code;  
  uint16_t codec_id;
} audio_state_t;

void audio_ring_clear(audio_ring_t *ring);
void audio_ring_push(audio_ring_t *ring, const int16_t *samples, size_t count);
void audio_ring_pop(audio_ring_t *ring, int16_t *samples, size_t count);
int16_t audio_downmix(int16_t left, int16_t right);
bool audio_mic_allowed(const audio_state_t *state);
bool audio_speaker_allowed(const audio_state_t *state);

void audio_gate_capture(const audio_state_t *state, int16_t *pcm, size_t count);
typedef struct {
  uint32_t previous_count, frame_sum, sof_sum, feedback_10_14;
  bool initialized;
} audio_feedback_t;

uint32_t audio_feedback_update(audio_feedback_t *fb, uint32_t cumulative_frames,
                               uint32_t elapsed_sofs);

typedef struct { uint32_t fraction; } audio_packet_clock_t;
uint16_t audio_capture_packet_frames(audio_packet_clock_t *clock,
                                     uint32_t feedback_10_14);
#endif
