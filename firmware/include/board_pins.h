/* SPDX-License-Identifier: MIT */
#ifndef RADIOMIC_BOARD_PINS_H
#define RADIOMIC_BOARD_PINS_H
#define BOARD_HSE_HZ 8000000u
#define BOARD_AUDIO_MCLK_HZ 12288000u
 
#define PIN_PTT_PORT 'A'
#define PIN_PTT_BIT 0u                  
#define PIN_CALL_PORT 'A'
#define PIN_CALL_BIT 1u                 
#define PIN_VOL_UP_PORT 'A'
#define PIN_VOL_UP_BIT 2u               
#define PIN_VOL_DN_PORT 'A'
#define PIN_VOL_DN_BIT 15u              
#define PIN_SPEAKER_POWER_PORT 'A'
#define PIN_SPEAKER_POWER_BIT 7u        
#define PIN_OSC_OFF_PORT 'B'
#define PIN_OSC_OFF_BIT 1u              
#define PIN_JACK_PORT 'B'
#define PIN_JACK_BIT 10u                
#define PIN_CODEC_CORE_EN_PORT 'B'
#define PIN_CODEC_CORE_EN_BIT 5u        
#define PIN_I2C_SCL_BIT 8u              
#define PIN_I2C_SDA_BIT 9u              
#define PIN_I2S_WS_BIT 12u              
#define PIN_I2S_CK_BIT 13u              
#define PIN_I2S_CAPTURE_BIT 14u         
#define PIN_I2S_PLAYBACK_BIT 15u        
#define PIN_USB_DM_BIT 11u              
#define PIN_USB_DP_BIT 12u              
#define PIN_VBUS_BIT 9u                 
#endif
