/* SPDX-License-Identifier: MIT */
#ifndef RADIOMIC_USB_DEVICE_H
#define RADIOMIC_USB_DEVICE_H
#include "usb_controls.h"
#include "audio_core.h"
typedef struct {
  usb_controls_t controls;
  bool configured, suspended;
  uint32_t generation, hid_overflows;
} radiomic_usb_state_t;
 
const radiomic_usb_state_t *radiomic_usb_state(void);
void radiomic_usb_init_serial(const uint32_t uid[3]);  
void radiomic_usb_buttons(bool volume_up, bool volume_down, bool central);
void radiomic_usb_task(void);
void radiomic_usb_ptt(bool raw_pressed, bool qualified);  
bool radiomic_usb_button_ready(void);
void radiomic_usb_button_report(uint8_t mask);
bool radiomic_usb_feedback(uint32_t feedback_10_14);
void radiomic_usb_diagnostics(uint8_t boot_stage,const audio_state_t *hardware);
#endif
