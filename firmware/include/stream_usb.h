/* SPDX-License-Identifier: MIT */
#ifndef RADIOMIC_STREAM_USB_H
#define RADIOMIC_STREAM_USB_H
#include "audio_core.h"

void stream_usb_service(const audio_state_t *hardware);
void stream_usb_restart(void);  
void stream_usb_render(const audio_state_t *hardware, int16_t *stereo, size_t frames);
bool stream_usb_capture(const audio_state_t *hardware, const int16_t *stereo, size_t frames);
#endif
