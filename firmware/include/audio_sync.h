/* SPDX-License-Identifier: MIT */
#ifndef RADIOMIC_AUDIO_SYNC_H
#define RADIOMIC_AUDIO_SYNC_H
#include <stdbool.h>
#include <stdint.h>
 
void audio_sync_service(bool enabled);
uint32_t audio_sync_sample_count(void);
#endif
