/* SPDX-License-Identifier: MIT */
#include "stm32f4xx.h"
#include <stdint.h>
extern volatile uint32_t radiomic_boot_status;

static __attribute__((noreturn)) void audio_fail_stop(void) {
  __disable_irq();
  RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN|RCC_AHB1ENR_GPIOBEN;
  (void)RCC->AHB1ENR;
   
  GPIOA->BSRR=1u<<(7+16);
  GPIOB->BSRR=(1u<<1)|(1u<<(5+16));
  GPIOA->MODER=(GPIOA->MODER&~(3u<<14))|(1u<<14);
  GPIOB->MODER=(GPIOB->MODER&~((3u<<2)|(3u<<10)))|(1u<<2)|(1u<<10);
  radiomic_boot_status=7;
  __DSB();
  for(;;)__WFI();
}

void NMI_Handler(void){audio_fail_stop();}

void HardFault_Handler(void){audio_fail_stop();}

void MemManage_Handler(void){audio_fail_stop();}

void BusFault_Handler(void){audio_fail_stop();}

void UsageFault_Handler(void){audio_fail_stop();}
