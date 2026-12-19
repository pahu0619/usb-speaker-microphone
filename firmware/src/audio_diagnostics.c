/* SPDX-License-Identifier: MIT */
#include "audio_diagnostics.h"
#include "audio_sync.h"
audio_diagnostics_t audio_diagnostics;

static void u16(uint8_t *p,uint16_t v) {p[0]=(uint8_t)v;p[1]=(uint8_t)(v>>8);}

static void u32(uint8_t *p,uint32_t v) {u16(p,(uint16_t)v);u16(p+2,(uint16_t)(v>>16));}

void audio_diagnostics_register(uint16_t reg,uint16_t value) {
  const uint16_t addresses[]={0x6d,0x6e,0x73,0x80,0x81,0x02,0x1d,0x50};
  for(unsigned i=0;i<8;++i) if(reg==addresses[i]) audio_diagnostics.registers[i]=value;
}

uint16_t audio_startup_readback[26];
uint32_t audio_startup_read_failures=0xffffffffu;

bool audio_diagnostics_capture(const nau88l24_bus_t *bus) {
  const uint16_t addresses[26]={0x58,0x01,0x02,0x03,0x09,0x1a,0x1c,0x1d,
    0x25,0x66,0x67,0x68,0x6a,0x6b,0x6d,0x6e,0x72,0x73,0x74,0x76,
    0x77,0x78,0x7b,0x7f,0x80,0x81};
  audio_startup_read_failures=0;
  for(unsigned i=0;i<26;++i) {
    uint16_t value=0;
    if(!nau88l24_read(bus,addresses[i],&value))audio_startup_read_failures|=1u<<i;
    audio_startup_readback[i]=value;
  }
  return audio_startup_read_failures==0;
}

void audio_diagnostics_pack(uint8_t *p,size_t n) {
  if(!p || n<56) return;
  audio_diagnostics_t *d=&audio_diagnostics;
  u32(p,d->received_frames);u32(p+4,d->nonzero_frames);
  u16(p+8,d->received_peak);u16(p+10,d->rendered_peak);
  u32(p+12,d->rendered_frames);u32(p+16,d->underruns);
  u16(p+20,d->gpio_a_odr);u16(p+22,d->gpio_a_idr);u16(p+24,d->gpio_b_idr);
  u16(p+26,d->tx_ndtr);u16(p+28,d->rx_ndtr);
  u16(p+30,(uint16_t)d->volume_db256);u16(p+32,d->gain);
  p[34]=d->stream_flags;p[35]=d->speaker_request;
  for(unsigned i=0;i<5;++i)u16(p+36+2*i,d->registers[i]);
  p[46]=d->route_failure;p[47]=d->output_step;
  u16(p+48,d->registers[5]);u16(p+50,d->registers[6]);
  u16(p+52,d->status_read_failures);u16(p+54,(uint16_t)audio_sync_sample_count());  
}
