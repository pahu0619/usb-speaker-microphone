#include "audio_diagnostics.h"
/* SPDX-License-Identifier: MIT */
#include "board_control.h"
#include "board_i2s.h"
#include "audio_manager.h"
#include "buttons.h"
#include "button_actions.h"
#include "stream_usb.h"
#include "usb_device.h"
#include "tusb.h"
#include "stm32f4xx.h"
#include "build_profile.h"
static audio_state_t hardware;
static button_filter_t central_filter,up_filter,down_filter,ptt_filter;
static button_actions_t actions;
static uint32_t button_generation=UINT32_MAX;
 
volatile uint32_t radiomic_boot_status;

void OTG_FS_IRQHandler(void) { tud_int_handler(0); }

static void usb_pins(void) {
  for(unsigned p=11;p<=12;++p) {
    GPIOA->MODER=(GPIOA->MODER & ~(3u<<(2*p))) | 2u<<(2*p);
    GPIOA->AFR[1]=(GPIOA->AFR[1] & ~(15u<<((p-8)*4))) | 10u<<((p-8)*4);
    GPIOA->OTYPER &= ~(1u<<p);
    GPIOA->PUPDR &= ~(3u<<(2*p));
    GPIOA->OSPEEDR |= 3u<<(2*p);
  }
  RCC->AHB2ENR |= RCC_AHB2ENR_OTGFSEN;
  (void)RCC->AHB2ENR;
  NVIC_SetPriority(OTG_FS_IRQn,3);
}

int main(void) {
  board_gpio_init(); board_audio_power_off();
  if(!board_clock_init()) {
    radiomic_boot_status=1;  
    for(;;) __WFI();
  }
  usb_pins();
  uint32_t uid[3];
  for(unsigned i=0;i<3;++i) uid[i]=((const volatile uint32_t *)UID_BASE)[i];
  radiomic_usb_init_serial(uid);
  tusb_rhport_init_t init={.role=TUSB_ROLE_DEVICE,.speed=TUSB_SPEED_FULL};
  if(!tud_rhport_init(0,&init)) {
    radiomic_boot_status=2;
    for(;;) __WFI();
  }
  radiomic_boot_status=RADIOMIC_BOOT_STAGE;
  uint32_t previous=UINT32_MAX;
  for(;;) {
    tud_task();
    radiomic_usb_task();
    uint32_t now=board_millis();
    if(now!=previous) {
      previous=now;
      bool central,up,down;
      board_read_inputs(&hardware,&central,&up,&down);
      hardware.ptt_qualified=button_update(&ptt_filter,hardware.ptt_raw,now);
      bool u=button_update(&up_filter,up,now), d=button_update(&down_filter,down,now);
      bool c=button_update(&central_filter,central,now);
      const radiomic_usb_state_t *link=radiomic_usb_state();
      if(button_generation!=link->generation || !link->configured || link->suspended) {
        button_actions_reset(&actions); button_generation=link->generation;
        radiomic_usb_button_report(0);
      } else button_actions_update(&actions,u,d,c,now);
    }
    radiomic_usb_ptt(hardware.ptt_raw, !hardware.fault && hardware.ptt_qualified);
    button_actions_service(&actions,board_millis(),radiomic_usb_button_ready, radiomic_usb_button_report);
    const radiomic_usb_state_t *usb=radiomic_usb_state();
    hardware.configured=usb->configured; hardware.suspended=usb->suspended;
    stream_usb_service(&hardware);

    if(hardware.codec_ready) board_i2s_service(&hardware);
    audio_manager_service(&hardware,now,RADIOMIC_AUDIO_ENABLED!=0);
    if(hardware.codec_ready) board_i2s_service(&hardware);
    radiomic_boot_status=hardware.fault?5:RADIOMIC_BOOT_STAGE;
    audio_diagnostics.gpio_a_odr=(uint16_t)GPIOA->ODR;
    audio_diagnostics.gpio_a_idr=(uint16_t)GPIOA->IDR;
    audio_diagnostics.gpio_b_idr=(uint16_t)GPIOB->IDR;
    audio_diagnostics.tx_ndtr=(uint16_t)DMA1_Stream4->NDTR;
    audio_diagnostics.rx_ndtr=(uint16_t)DMA1_Stream3->NDTR;
    radiomic_usb_diagnostics((uint8_t)radiomic_boot_status,&hardware);

    if(usb->suspended)__WFI();
  }
}
