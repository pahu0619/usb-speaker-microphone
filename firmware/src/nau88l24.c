#include "audio_diagnostics.h"
/* SPDX-License-Identifier: MIT */
#include "nau88l24.h"
uint8_t nau_diag_operation,nau_diag_register;

void nau_diag_clear(void){nau_diag_operation=0;nau_diag_register=0;}

static void failed(uint8_t op,uint16_t reg){if(!nau_diag_operation){nau_diag_operation=op;nau_diag_register=(uint8_t)reg;}}

bool nau88l24_write(const nau88l24_bus_t *b, uint16_t reg, uint16_t v) {
  const uint8_t p[] = {(uint8_t)(reg >> 8), (uint8_t)reg,
                       (uint8_t)(v >> 8), (uint8_t)v};
  bool ok=b && b->write && b->write(b->context, NAU88L24_ADDRESS_7BIT, p, sizeof(p));
  if(ok)audio_diagnostics_register(reg,v);
  else failed(2,reg);
  return ok;
}

bool nau88l24_read(const nau88l24_bus_t *b, uint16_t reg, uint16_t *v) {
  const uint8_t p[] = {(uint8_t)(reg >> 8), (uint8_t)reg};
  uint8_t rx[2];
  if (!b || !v || !b->write_read ||
      !b->write_read(b->context, NAU88L24_ADDRESS_7BIT, p, 2, rx, 2)) {
    failed(1,reg);
    if(reg==0x81)++audio_diagnostics.status_read_failures;
    return false;
  }
  *v = (uint16_t)((uint16_t)rx[0] << 8 | rx[1]);
  audio_diagnostics_register(reg,*v);
  return true;
}

static bool update(const nau88l24_bus_t *b, uint16_t r, uint16_t mask, uint16_t value) {
  uint16_t old;
  return nau88l24_read(b, r, &old) &&
         nau88l24_write(b, r, (uint16_t)((old & ~mask) | (value & mask)));
}

bool nau88l24_prepare_bias(const nau88l24_bus_t *b) {
  if (!b || !b->delay_ms) return false;
  if (!nau88l24_write(b, 0, 0) || !nau88l24_write(b, 0, 0) ||
      !update(b, 0x1a, 0x0040, 0x0040) ||
      !update(b, 0x66, 0x0070, 0x0060)) return false;
  b->delay_ms(b->context, 2);
  return update(b, 0x76, 0x1000, 0x1000) &&
         update(b, 0x76, 0x2000, 0x2000);
}

bool nau88l24_configure_clock(const nau88l24_bus_t *b) {
   
  return update(b, 0x09, 0x8000, 0) &&
         update(b, 0x03, 0xa0ff, 0x0040) &&
         update(b, 0x1c, 0x00ff, 0x0002) &&

         update(b, 0x1d, 0x300f, 0x200a);
}

bool nau88l24_identify(const nau88l24_bus_t *b,uint16_t *id) {
  return id && nau88l24_read(b,0x58,id) && (*id & 0xff00) == 0x1a00;
}

bool nau88l24_mic_mute(const nau88l24_bus_t *b,bool muted) {

  return update(b,0x67,0x4040,muted ? 0x4040 : 0x0040);
}

bool nau88l24_prepare_mic(const nau88l24_bus_t *b,uint8_t gain_db) {
  if (!b || !b->delay_ms || gain_db>36 || gain_db%2) return false;
  if (!nau88l24_mic_mute(b,true) ||

      !update(b,0x74,0x5547,0x0506) ||
       
      !update(b,0x77,0x00ff,0x0002) ||
      !update(b,0x78,0x03ff,gain_db/2) ||
       
      !update(b,0x24,0x00e3,0x0002)) return false;
  b->delay_ms(b->context,10);
  return true;
}

bool nau88l24_start_paths(const nau88l24_bus_t *b,uint8_t gain) {
  uint16_t id;
  if(gain>36 || gain%2 || !nau88l24_identify(b,&id) ||
     !nau88l24_prepare_bias(b) || !nau88l24_configure_clock(b) ||
     !nau88l24_prepare_mic(b,gain)) return false;

  if(!update(b,0x7f,0x3000,0x3000) || !update(b,0x78,0x3c00,0x3000) ||
     !update(b,0x76,0x0800,0x0800)) return false;
  b->delay_ms(b->context,1);
  if(!update(b,0x76,0x0800,0) || !update(b,0x78,0x3c00,0)) return false;
  b->delay_ms(b->context,10);
  if(!update(b,0x72,0x00e0,0x0040) || !update(b,0x72,0x0020,0x0020) ||
     !nau88l24_write(b,0x02,0x50b0) ||  
     !nau88l24_write(b,0x25,0x0001) ||  
     !nau88l24_write(b,0x73,0x1128) ||  
     !nau88l24_write(b,0x80,0x3000) ||  
     !nau88l24_write(b,0x6a,0x0028) ||  
     !nau88l24_write(b,0x76,0x304f) ||  
     !nau88l24_write(b,0x6b,0) || !nau88l24_write(b,0x6d,0) || !nau88l24_write(b,0x6e,0) ||
     !nau88l24_write(b,0x01,0x0011) ||  
     !nau88l24_mic_mute(b,false)) return false;
  return true;
}
