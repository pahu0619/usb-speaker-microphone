/* SPDX-License-Identifier: MIT */
#ifndef RADIOMIC_BOARD_I2S_H
#define RADIOMIC_BOARD_I2S_H
#include "audio_core.h"

bool board_i2s_start(void);
void board_i2s_stop(void);
bool board_i2s_service(audio_state_t *hardware);
uint32_t board_i2s_frames(void);
#endif
