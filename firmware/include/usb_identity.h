/* SPDX-License-Identifier: MIT */
#ifndef RADIOMIC_USB_IDENTITY_H
#define RADIOMIC_USB_IDENTITY_H
#include "build_profile.h"
#if !defined(RADIOMIC_USB_VID) || !defined(RADIOMIC_USB_PID)
#error "Specify USB VID and PID"
#endif
#if RADIOMIC_USB_VID == 0 || RADIOMIC_USB_VID > 0xffff || RADIOMIC_USB_PID > 0xffff
#error "Invalid USB identity"
#endif
#if RADIOMIC_USB_VID == 0x1209 && RADIOMIC_USB_PID == 0x0001
#error "Specify the assigned product identity"
#endif
#define RADIOMIC_USB_MANUFACTURER "Nanisore Engineer"
#define RADIOMIC_USB_PRODUCT "RadioMic 1.0.0-beta"
#endif
