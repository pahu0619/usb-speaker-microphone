/* SPDX-License-Identifier: MIT */
#ifndef RADIOMIC_APP_CONFIG_H
#define RADIOMIC_APP_CONFIG_H
#define RADIOMIC_MIC_GAIN_DB 28u
#define RADIOMIC_BUTTON_DEBOUNCE_MS 8u
 
_Static_assert(RADIOMIC_MIC_GAIN_DB<=36 && RADIOMIC_MIC_GAIN_DB%2==0,"Invalid microphone gain");
#endif
