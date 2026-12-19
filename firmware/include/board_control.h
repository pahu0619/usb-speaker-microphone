/* SPDX-License-Identifier: MIT */
#ifndef RADIOMIC_BOARD_CONTROL_H
#define RADIOMIC_BOARD_CONTROL_H
#include "audio_core.h"
#include "nau88l24.h"
 
bool board_clock_init(void);
void board_gpio_init(void);
uint32_t board_millis(void);
void board_delay_us(uint32_t us);
void board_delay_ms(uint32_t ms);
void board_read_inputs(audio_state_t *state, bool *central, bool *up, bool *down);
void board_codec_core_enable(bool on);
void board_oscillator_enable(bool on);
void board_speaker_enable(bool on);
void board_audio_power_off(void);

bool board_codec_bus_init(void);
 
uint8_t board_codec_bus_failure(void);
const nau88l24_bus_t *board_codec_bus(void);
#endif
