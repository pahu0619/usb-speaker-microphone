/* SPDX-License-Identifier: MIT */
#ifndef RADIOMIC_USB_CONTROLS_H
#define RADIOMIC_USB_CONTROLS_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
typedef struct {
  bool playback_mute, capture_mute;
  int16_t playback_volume_db256;  
  bool playback_active, capture_active;
} usb_controls_t;

bool usb_audio_set_entity(usb_controls_t *s, uint8_t request, uint16_t value,
                          uint16_t index, const uint8_t *data, uint16_t length);
bool usb_audio_get_entity(const usb_controls_t *s, uint8_t request, uint16_t value,
                          uint16_t index, uint8_t *data, uint16_t *length);
bool usb_audio_set_frequency(uint8_t request, uint16_t value, uint16_t index,
                             const uint8_t *data, uint16_t length);
bool usb_audio_get_frequency(uint8_t request, uint16_t value, uint16_t index,
                             uint8_t *data, uint16_t *length);
bool usb_audio_set_alternate(usb_controls_t *s, uint16_t interface, uint16_t alt);
#endif
