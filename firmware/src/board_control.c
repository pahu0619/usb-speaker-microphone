#include "audio_diagnostics.h"
/* SPDX-License-Identifier: MIT */
#include "board_control.h"
#include "board_pins.h"
#include "stm32f4xx.h"
static volatile uint32_t ticks;
static bool clock_ready;

static bool wait_mask(volatile uint32_t *reg, uint32_t mask, uint32_t value) {
  for (uint32_t attempts=0; attempts<2000000; ++attempts)
    if ((*reg & mask) == value) return true;
  return false;
}

bool board_clock_init(void) {

  clock_ready = false;
  RCC->CR |= RCC_CR_HSION;
  if (!wait_mask(&RCC->CR,RCC_CR_HSIRDY,RCC_CR_HSIRDY)) return false;
  RCC->CFGR &= ~RCC_CFGR_SW;
  if (!wait_mask(&RCC->CFGR,RCC_CFGR_SWS,0)) return false;
  RCC->CR &= ~RCC_CR_PLLON;
  if (!wait_mask(&RCC->CR,RCC_CR_PLLRDY,0)) return false;
  RCC->APB1ENR |= RCC_APB1ENR_PWREN;
  (void)RCC->APB1ENR;
  PWR->CR = (PWR->CR & ~PWR_CR_VOS) | PWR_CR_VOS;
  RCC->CR |= RCC_CR_HSEON;
  if (!wait_mask(&RCC->CR,RCC_CR_HSERDY,RCC_CR_HSERDY)) return false;
  FLASH->ACR = FLASH_ACR_LATENCY_3WS | FLASH_ACR_ICEN | FLASH_ACR_DCEN | FLASH_ACR_PRFTEN;
  if (!wait_mask(&FLASH->ACR,FLASH_ACR_LATENCY,FLASH_ACR_LATENCY_3WS)) return false;
  RCC->PLLCFGR = 8u | (192u<<6) | RCC_PLLCFGR_PLLSRC_HSE | (4u<<24);
  RCC->CFGR = (RCC->CFGR & ~(RCC_CFGR_HPRE|RCC_CFGR_PPRE1|RCC_CFGR_PPRE2)) | RCC_CFGR_PPRE1_DIV2;
  RCC->CR |= RCC_CR_PLLON;
  if (!wait_mask(&RCC->CR,RCC_CR_PLLRDY,RCC_CR_PLLRDY)) return false;
  if (!wait_mask(&PWR->CSR,PWR_CSR_VOSRDY,PWR_CSR_VOSRDY)) return false;
  RCC->CFGR = (RCC->CFGR & ~RCC_CFGR_SW) | RCC_CFGR_SW_PLL;
  if (!wait_mask(&RCC->CFGR,RCC_CFGR_SWS,RCC_CFGR_SWS_PLL)) return false;
  SystemCoreClock=96000000;
  RCC->CR |= RCC_CR_CSSON;  
  CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
  DWT->CYCCNT=0; DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
  if (SysTick_Config(96000)) return false;
  clock_ready = true;
  return true;
}

void SysTick_Handler(void) { ++ticks; }

uint32_t board_millis(void) { return ticks; }

void board_delay_us(uint32_t us) {
  if (!clock_ready) return;
   
  while (us) {
    uint32_t slice = us > 1000 ? 1000 : us;
    uint32_t start=DWT->CYCCNT;
    while ((uint32_t)(DWT->CYCCNT-start) < slice*96u) {}
    us -= slice;
  }
}

void board_delay_ms(uint32_t ms) { while(ms--) board_delay_us(1000); }

static void mode(GPIO_TypeDef *gpio, unsigned bit, unsigned value) {
  gpio->MODER=(gpio->MODER & ~(3u<<(bit*2))) | value<<(bit*2);
}

static void output(GPIO_TypeDef *gpio, unsigned bit, bool high) {
  gpio->BSRR = 1u<<(bit+(high ? 0 : 16));
}

void board_gpio_init(void) {
  RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN | RCC_AHB1ENR_GPIOBEN;
  (void)RCC->AHB1ENR;
   
  output(GPIOA,PIN_SPEAKER_POWER_BIT,false);
  output(GPIOB,PIN_OSC_OFF_BIT,true);
  output(GPIOB,PIN_CODEC_CORE_EN_BIT,false);
  GPIOA->OTYPER &= ~(1u<<PIN_SPEAKER_POWER_BIT);
  GPIOB->OTYPER &= ~((1u<<PIN_OSC_OFF_BIT)|(1u<<PIN_CODEC_CORE_EN_BIT));
  mode(GPIOA,PIN_SPEAKER_POWER_BIT,1);
  mode(GPIOB,PIN_OSC_OFF_BIT,1);
  mode(GPIOB,PIN_CODEC_CORE_EN_BIT,1);
  const unsigned inputs[]={PIN_PTT_BIT,PIN_CALL_BIT,PIN_VOL_UP_BIT,PIN_VOL_DN_BIT,PIN_VBUS_BIT};
  for(unsigned i=0;i<sizeof(inputs)/sizeof(inputs[0]);++i) {
    mode(GPIOA,inputs[i],0);
    GPIOA->PUPDR &= ~(3u<<(2*inputs[i]));  
  }
  mode(GPIOB,PIN_JACK_BIT,0);
  GPIOB->PUPDR &= ~(3u<<(2*PIN_JACK_BIT));
}

void board_read_inputs(audio_state_t *s,bool *central,bool *up,bool *down) {
  uint32_t a=GPIOA->IDR,b=GPIOB->IDR;
  s->ptt_raw=!(a & (1u<<PIN_PTT_BIT));
  s->jack_inserted=!!(b & (1u<<PIN_JACK_BIT));
  *central=!(a & (1u<<PIN_CALL_BIT)); *up=!(a & (1u<<PIN_VOL_UP_BIT));
  *down=!(a & (1u<<PIN_VOL_DN_BIT));
}

void board_codec_core_enable(bool on) { output(GPIOB,PIN_CODEC_CORE_EN_BIT,on); }

void board_oscillator_enable(bool on) { output(GPIOB,PIN_OSC_OFF_BIT,!on); }

void board_speaker_enable(bool on) {
   
  if (GPIOB->IDR & (1u<<PIN_JACK_BIT)) on=false;
  output(GPIOA,PIN_SPEAKER_POWER_BIT,on);
  audio_diagnostics.speaker_request=(uint8_t)on;
}

void board_audio_power_off(void) {
  board_speaker_enable(false); board_oscillator_enable(false);
  board_codec_core_enable(false);
}

static uint8_t bus_failure;
static bool bus_clock_timeout;

uint8_t board_codec_bus_failure(void){return bus_failure;}

static bool phase(bool ok,uint8_t step){
  if(!ok && !bus_failure)bus_failure=(uint8_t)(step|(bus_clock_timeout?128u:0));
  return ok;
}

static void sda(bool high) { output(GPIOB,PIN_I2C_SDA_BIT,high); }

static bool scl(bool high) {
  output(GPIOB,PIN_I2C_SCL_BIT,high);
  if (high) {
    uint32_t start=DWT->CYCCNT;
    while (!(GPIOB->IDR & (1u<<PIN_I2C_SCL_BIT)))
      if ((uint32_t)(DWT->CYCCNT-start) >= 48000) {bus_clock_timeout=true;return false;}  
  }
  board_delay_us(5); return true;
}

static bool sda_high(void) { return !!(GPIOB->IDR & (1u<<PIN_I2C_SDA_BIT)); }

static bool stop(void) {
  scl(false); sda(false); board_delay_us(5);
  bool ok=scl(true); sda(true); board_delay_us(5);
  return ok && sda_high();
}

static bool start(void) {
  sda(true); if(!scl(true) || !sda_high()) return false;
  sda(false); board_delay_us(5); return scl(false);
}

static bool send(uint8_t value) {
  for(unsigned bit=0;bit<8;++bit) {
    sda(!!(value&0x80)); board_delay_us(1);
    if(!scl(true)) return false;
    scl(false); value<<=1;
  }
  sda(true); board_delay_us(1);
  if(!scl(true)) return false;
  bool ack=!sda_high(); scl(false); return ack;
}

static bool receive(uint8_t *value,bool ack) {
  uint8_t result=0; sda(true);
  for(unsigned bit=0;bit<8;++bit) {
    if(!scl(true)) return false;
    result=(uint8_t)((result<<1)|(sda_high()?1:0)); scl(false);
  }
  sda(!ack); board_delay_us(1);
  if(!scl(true)) return false;
  scl(false); sda(true); *value=result; return true;
}

static bool bus_write(void *ctx,uint8_t addr,const uint8_t *p,size_t n) {
  (void)ctx;
  if(!clock_ready || !p || !n || n>8 || addr>127) return false;
  bus_failure=0;bus_clock_timeout=false;
  bool ok=phase(start(),1) && phase(send((uint8_t)(addr<<1)),2);
  for(size_t i=0;ok && i<n;++i) ok=phase(send(p[i]),(uint8_t)(3+i));
  bool stopped=phase(stop(),9); return ok && stopped;
}

static bool bus_read(void *ctx,uint8_t addr,const uint8_t *tx,size_t n,uint8_t *rx,size_t count) {
  (void)ctx;
  if(!clock_ready || !tx || !rx || !n || n>8 || !count || count>8 || addr>127) return false;
  bus_failure=0;bus_clock_timeout=false;
  bool ok=phase(start(),1) && phase(send((uint8_t)(addr<<1)),2);
  for(size_t i=0;ok && i<n;++i) ok=phase(send(tx[i]),(uint8_t)(3+i));
  if(ok) ok=phase(start(),5) && phase(send((uint8_t)((addr<<1)|1)),6);
  for(size_t i=0;ok && i<count;++i) ok=phase(receive(&rx[i],i+1<count),(uint8_t)(7+i));
  bool stopped=phase(stop(),9); return ok && stopped;
}

static void bus_delay(void *ctx,uint32_t ms) { (void)ctx; board_delay_ms(ms); }
static const nau88l24_bus_t bus={NULL,bus_write,bus_read,bus_delay};

const nau88l24_bus_t *board_codec_bus(void) { return &bus; }

bool board_codec_bus_init(void) {
  bus_failure=0;bus_clock_timeout=false;
  if(!clock_ready) return false;
  const unsigned pins[]={PIN_I2C_SCL_BIT,PIN_I2C_SDA_BIT};
  for(unsigned i=0;i<2;++i) {
    unsigned bit=pins[i];
    output(GPIOB,bit,true); GPIOB->OTYPER |= 1u<<bit;
    GPIOB->PUPDR &= ~(3u<<(2*bit)); mode(GPIOB,bit,1);
  }
  if(!scl(true)) return false;
  sda(true);
  for(unsigned i=0; i<9 && !sda_high(); ++i) { scl(false); if(!scl(true)) return false; }
  return stop();
}
