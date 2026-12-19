/* SPDX-License-Identifier: MIT */
#ifndef RADIOMIC_STREAM_ENGINE_H
#define RADIOMIC_STREAM_ENGINE_H
#include "audio_core.h"
#include "usb_controls.h"
typedef struct {
  audio_ring_t playback;
  uint32_t malformed_packets;
  uint16_t gain_q15;
  bool primed;
} stream_engine_t;
 
uint16_t stream_volume_gain(int16_t db256);
void stream_engine_reset(stream_engine_t *e);
 
bool stream_engine_receive(stream_engine_t *e, const uint8_t *packet, size_t bytes);

void stream_engine_playback(stream_engine_t *e, const audio_state_t *s,
                            const usb_controls_t *c, int16_t *stereo, size_t frames);

void stream_engine_capture(const audio_state_t *s, const usb_controls_t *c,
                           const int16_t *stereo, int16_t *mono, size_t frames);
#endif
