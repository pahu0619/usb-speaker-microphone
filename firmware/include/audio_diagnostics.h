/* SPDX-License-Identifier: MIT */
#ifndef RADIOMIC_AUDIO_DIAGNOSTICS_H
#define RADIOMIC_AUDIO_DIAGNOSTICS_H
#include <stdint.h>
#include <stddef.h>
#include "nau88l24.h"
bool audio_diagnostics_capture(const nau88l24_bus_t *bus);
extern uint16_t audio_startup_readback[26];
extern uint32_t audio_startup_read_failures;
typedef struct {
  uint32_t received_frames, nonzero_frames, rendered_frames, underruns;
  uint16_t received_peak, rendered_peak;
  uint16_t gpio_a_odr, gpio_a_idr, gpio_b_idr, tx_ndtr, rx_ndtr;
  int16_t volume_db256;
  uint16_t gain, registers[8], status_read_failures, sequence;
  uint8_t stream_flags, speaker_request, output_step, route_failure;
  uint32_t recovery_attempts, recovery_successes;
  uint8_t last_fault,last_route,last_bus,recovery_phase;
} audio_diagnostics_t;
extern audio_diagnostics_t audio_diagnostics;
void audio_diagnostics_pack(uint8_t *out, size_t n);
void audio_diagnostics_register(uint16_t reg, uint16_t value);
#endif
