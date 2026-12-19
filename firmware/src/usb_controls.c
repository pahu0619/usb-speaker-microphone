/* SPDX-License-Identifier: MIT */
#include "usb_controls.h"
#include "usb_layout.h"

static bool entity(uint16_t index) {
  return (index & 255) == USB_ITF_CONTROL &&
         ((index >> 8) == USB_FU_PLAYBACK || (index >> 8) == USB_FU_CAPTURE);
}

bool usb_audio_set_entity(usb_controls_t *s, uint8_t req, uint16_t v,
                          uint16_t idx, const uint8_t *p, uint16_t n) {
  if (!s || !p || req != 1 || !entity(idx) || (v & 255) != 0) return false;
  uint8_t unit = (uint8_t)(idx >> 8), selector = (uint8_t)(v >> 8);
  if (selector == 1 && n == 1 && p[0] <= 1) {
    if (unit == USB_FU_PLAYBACK) s->playback_mute = p[0] != 0;
    else s->capture_mute = p[0] != 0;
    return true;
  }
  if (selector == 2 && unit == USB_FU_PLAYBACK && n == 2) {
    int16_t db = (int16_t)((uint16_t)p[0] | (uint16_t)p[1] << 8);
    if (db < -60 * 256 || db > 0) return false;
    s->playback_volume_db256 = db;
    return true;
  }
  return false;
}

bool usb_audio_get_entity(const usb_controls_t *s, uint8_t req, uint16_t v,
                          uint16_t idx, uint8_t *p, uint16_t *n) {
  if (!s || !p || !n || !entity(idx) || (v & 255) != 0) return false;
  uint8_t unit = (uint8_t)(idx >> 8), selector = (uint8_t)(v >> 8);
  if (selector == 1 && req == 0x81 && *n == 1) {
    p[0] = unit == USB_FU_PLAYBACK ? s->playback_mute : s->capture_mute;
    return true;
  }
  if (selector != 2 || unit != USB_FU_PLAYBACK || *n != 2) return false;
  int16_t result;
  switch (req) {
    case 0x81: result = s->playback_volume_db256; break;
    case 0x82: result = -60 * 256; break;
    case 0x83: result = 0; break;
    case 0x84: result = 1; break;
    default: return false;
  }
  p[0] = (uint8_t)result; p[1] = (uint8_t)((uint16_t)result >> 8);
  return true;
}

static bool frequency(uint16_t v, uint16_t idx) {
  return v == 0x0100 && (idx == USB_EP_PLAYBACK || idx == USB_EP_CAPTURE);
}

bool usb_audio_set_frequency(uint8_t req, uint16_t v, uint16_t idx,
                             const uint8_t *p, uint16_t n) {
  return p && req == 1 && frequency(v, idx) && n == 3 &&
         p[0] == 0x80 && p[1] == 0xbb && p[2] == 0;
}

bool usb_audio_get_frequency(uint8_t req, uint16_t v, uint16_t idx,
                             uint8_t *p, uint16_t *n) {
  if (!p || !n || !frequency(v, idx) || *n != 3 || req < 0x81 || req > 0x84) return false;
   
  p[0] = req == 0x84 ? 0 : 0x80;
  p[1] = req == 0x84 ? 0 : 0xbb;
  p[2] = 0;
  return true;
}

bool usb_audio_set_alternate(usb_controls_t *s, uint16_t itf, uint16_t alt) {
  if (!s || alt > 1) return false;
  if (itf == USB_ITF_PLAYBACK) s->playback_active = alt != 0;
  else if (itf == USB_ITF_CAPTURE) s->capture_active = alt != 0;
  else return itf == USB_ITF_CONTROL && alt == 0;
  return true;
}
