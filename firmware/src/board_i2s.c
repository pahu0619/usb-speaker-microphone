/* SPDX-License-Identifier: MIT */
#include "board_i2s.h"
#include "board_control.h"
#include "stream_usb.h"
#include "i2s_timing.h"
#include "stm32f4xx.h"
#include <stdatomic.h>
#include <string.h>
enum { HALF_FRAMES=48, HALF_WORDS=96, DMA_WORDS=192 };
static int16_t rx[DMA_WORDS],tx[DMA_WORDS];
static atomic_uint rx_epoch,tx_epoch;
static atomic_bool failed;
static uint32_t rx_seen,tx_seen,last_progress;
static atomic_bool running;

static void fail(void) {
  atomic_store(&failed,true);
  GPIOA->BSRR=1u<<(7+16);  
}

static bool disable(DMA_Stream_TypeDef *stream) {
  stream->CR &= ~DMA_SxCR_EN;
  for(unsigned i=0;i<10000;++i) if(!(stream->CR & DMA_SxCR_EN)) return true;
  fail(); return false;
}

void board_i2s_stop(void) {
  SPI2->CR2=0; I2S2ext->CR2=0;
  SPI2->I2SCFGR &= ~SPI_I2SCFGR_I2SE;
  I2S2ext->I2SCFGR &= ~SPI_I2SCFGR_I2SE;
  disable(DMA1_Stream3); disable(DMA1_Stream4);
  NVIC_DisableIRQ(DMA1_Stream3_IRQn); NVIC_DisableIRQ(DMA1_Stream4_IRQn);
  NVIC_DisableIRQ(SPI2_IRQn); running=false;
}

static void af(unsigned pin,unsigned alternate) {
  GPIOB->MODER=(GPIOB->MODER & ~(3u<<(2*pin))) | 2u<<(2*pin);
  GPIOB->PUPDR &= ~(3u<<(2*pin));
  GPIOB->OTYPER &= ~(1u<<pin);
  unsigned shift=(pin%8)*4;
  GPIOB->AFR[pin/8]=(GPIOB->AFR[pin/8] & ~(15u<<shift)) | alternate<<shift;
}

bool board_i2s_start(void) {
  RCC->AHB1ENR |= RCC_AHB1ENR_DMA1EN|RCC_AHB1ENR_GPIOBEN;
  RCC->APB1ENR |= RCC_APB1ENR_SPI2EN;
  (void)RCC->APB1ENR;
  board_i2s_stop();

  if((DMA1_Stream3->CR|DMA1_Stream4->CR)&DMA_SxCR_EN) return false;
  atomic_store(&failed,false);
  af(12,5); af(13,5); af(14,6); af(15,5);
  memset(rx,0,sizeof(rx)); memset(tx,0,sizeof(tx));
  atomic_store(&rx_epoch,0); atomic_store(&tx_epoch,0);
  rx_seen=tx_seen=0; last_progress=board_millis();
  RCC->APB1RSTR |= RCC_APB1RSTR_SPI2RST;
  RCC->APB1RSTR &= ~RCC_APB1RSTR_SPI2RST;
  SPI2->I2SCFGR=SPI_I2SCFGR_I2SMOD|SPI_I2SCFGR_CHLEN;  
  I2S2ext->I2SCFGR=SPI_I2SCFGR_I2SMOD|SPI_I2SCFGR_I2SCFG_0|SPI_I2SCFGR_CHLEN;
  uint32_t common=DMA_SxCR_MINC|DMA_SxCR_CIRC|DMA_SxCR_PSIZE_0|DMA_SxCR_MSIZE_0|
    DMA_SxCR_PL_1|DMA_SxCR_HTIE|DMA_SxCR_TCIE|DMA_SxCR_TEIE|DMA_SxCR_DMEIE;
  DMA1_Stream3->CR=common|(3u<<DMA_SxCR_CHSEL_Pos);
  DMA1_Stream3->PAR=(uint32_t)&I2S2ext->DR;
  DMA1_Stream3->M0AR=(uint32_t)rx; DMA1_Stream3->NDTR=DMA_WORDS; DMA1_Stream3->FCR=0;
  DMA1_Stream4->CR=common|DMA_SxCR_DIR_0;
  DMA1_Stream4->PAR=(uint32_t)&SPI2->DR;
  DMA1_Stream4->M0AR=(uint32_t)tx; DMA1_Stream4->NDTR=DMA_WORDS; DMA1_Stream4->FCR=0;
  DMA1->LIFCR=0x0f400000u; DMA1->HIFCR=0x0000003du;
  NVIC_ClearPendingIRQ(DMA1_Stream3_IRQn); NVIC_ClearPendingIRQ(DMA1_Stream4_IRQn);
  NVIC_ClearPendingIRQ(SPI2_IRQn);
  NVIC_SetPriority(DMA1_Stream3_IRQn,2); NVIC_SetPriority(DMA1_Stream4_IRQn,2);
  NVIC_SetPriority(SPI2_IRQn,2);
  NVIC_EnableIRQ(DMA1_Stream3_IRQn); NVIC_EnableIRQ(DMA1_Stream4_IRQn); NVIC_EnableIRQ(SPI2_IRQn);
  DMA1_Stream3->CR |= DMA_SxCR_EN; DMA1_Stream4->CR |= DMA_SxCR_EN;
  I2S2ext->CR2=SPI_CR2_RXDMAEN|SPI_CR2_ERRIE;
  SPI2->CR2=SPI_CR2_TXDMAEN|SPI_CR2_ERRIE;

  uint32_t irq=__get_PRIMASK(); __disable_irq();
  uint32_t start=DWT->CYCCNT;
  bool synced=true;
  while(GPIOB->IDR&(1u<<12)) {
    if((uint32_t)(DWT->CYCCNT-start)>=48000u){synced=false;break;}
  }
  while(synced && !(GPIOB->IDR&(1u<<12))) {
    if((uint32_t)(DWT->CYCCNT-start)>=48000u){synced=false;break;}
  }
  if(synced) {
    I2S2ext->I2SCFGR |= SPI_I2SCFGR_I2SE;
    SPI2->I2SCFGR |= SPI_I2SCFGR_I2SE;
    running=true;
  }
  __set_PRIMASK(irq);
  if(!synced || atomic_load(&failed)){fail();board_i2s_stop();return false;}
  return true;
}

void DMA1_Stream3_IRQHandler(void) {
  uint32_t f=DMA1->LISR;
  DMA1->LIFCR=0x0f400000u;
  if(f&(DMA_LISR_TEIF3|DMA_LISR_DMEIF3|DMA_LISR_FEIF3)) fail();
  if((f&(DMA_LISR_HTIF3|DMA_LISR_TCIF3))==(DMA_LISR_HTIF3|DMA_LISR_TCIF3)) fail();
  if(f&DMA_LISR_HTIF3) atomic_fetch_add(&rx_epoch,1);
  if(f&DMA_LISR_TCIF3) atomic_fetch_add(&rx_epoch,1);
}

void DMA1_Stream4_IRQHandler(void) {
  uint32_t f=DMA1->HISR;
  DMA1->HIFCR=0x0000003du;
  if(f&(DMA_HISR_TEIF4|DMA_HISR_DMEIF4|DMA_HISR_FEIF4)) fail();
  if((f&(DMA_HISR_HTIF4|DMA_HISR_TCIF4))==(DMA_HISR_HTIF4|DMA_HISR_TCIF4)) fail();
  if(f&DMA_HISR_HTIF4) atomic_fetch_add(&tx_epoch,1);
  if(f&DMA_HISR_TCIF4) atomic_fetch_add(&tx_epoch,1);
}

void SPI2_IRQHandler(void) {
  if((SPI2->SR&(SPI_SR_UDR|SPI_SR_FRE)) || (I2S2ext->SR&(SPI_SR_OVR|SPI_SR_FRE))) {
    fail(); SPI2->CR2 &= ~SPI_CR2_ERRIE; I2S2ext->CR2 &= ~SPI_CR2_ERRIE;
  }
}

uint32_t board_i2s_frames(void) {
  if(!running) return 0;
  uint32_t irq=__get_PRIMASK(); __disable_irq();
  unsigned epoch=atomic_load(&rx_epoch);
  uint32_t result=i2s_frame_position(epoch,DMA1_Stream3->NDTR);
  __set_PRIMASK(irq);
  return result;
}

bool board_i2s_service(audio_state_t *hw) {
  if(!running) return false;
  unsigned re=atomic_load(&rx_epoch),te=atomic_load(&tx_epoch);
  if(re-rx_seen>1 || te-tx_seen>1) fail();
  if(atomic_load(&failed)) {
    hw->fault=true; hw->fault_code=3; hw->codec_ready=false; board_i2s_stop(); return false;
  }
  if(re!=rx_seen) {
    unsigned half=(re-1)&1;
    int16_t block[HALF_WORDS];
    memcpy(block,&rx[half*HALF_WORDS],sizeof(block));
    if(atomic_load(&rx_epoch)!=re) {
      fail(); hw->fault=true; hw->fault_code=3; hw->codec_ready=false; board_i2s_stop(); return false;
    }
    stream_usb_capture(hw,block,HALF_FRAMES);
    rx_seen=re; last_progress=board_millis();
    if(atomic_load(&rx_epoch)!=re) fail();
  }
  if(te!=tx_seen) {
    unsigned half=(te-1)&1;
    stream_usb_render(hw,&tx[half*HALF_WORDS],HALF_FRAMES);
    tx_seen=te;
    if(atomic_load(&tx_epoch)!=te) fail();
  }
  if((uint32_t)(board_millis()-last_progress)>5) fail();
  if(atomic_load(&failed)) {
    hw->fault=true; hw->codec_ready=false;
    hw->fault_code=3;
    board_i2s_stop(); return false;
  }
  return true;
}
