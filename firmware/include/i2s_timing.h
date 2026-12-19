/* SPDX-License-Identifier: MIT */
#ifndef RADIOMIC_I2S_TIMING_H
#define RADIOMIC_I2S_TIMING_H
#include <stdint.h>

uint32_t i2s_frame_position(uint32_t completed_halves,uint32_t remaining_halfwords);
#endif
