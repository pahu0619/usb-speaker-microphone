/* SPDX-License-Identifier: MIT */
#ifndef RADIOMIC_AUDIO_MANAGER_H
#define RADIOMIC_AUDIO_MANAGER_H
#include "audio_core.h"

void audio_manager_service(audio_state_t *hardware,uint32_t now,bool enabled);
#endif
