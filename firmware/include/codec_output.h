/* SPDX-License-Identifier: MIT */
#ifndef RADIOMIC_CODEC_OUTPUT_H
#define RADIOMIC_CODEC_OUTPUT_H
#include "nau88l24.h"
typedef enum { CODEC_OUTPUT_NONE, CODEC_OUTPUT_SPEAKER, CODEC_OUTPUT_EARPHONE } codec_output_kind_t;
typedef struct {
  const nau88l24_bus_t *bus;
  void *context;
  void (*speaker_power)(void *context,bool on);
  codec_output_kind_t target,applied;
  uint32_t deadline,pump_deadline;
  uint8_t step,attenuation,drc_step;
  bool ready,fault,hp_on,pump_on,busy;
} codec_output_t;

void codec_output_init(codec_output_t *s,const nau88l24_bus_t *bus,
                        void (*power)(void *,bool),void *context);
void codec_output_request(codec_output_t *s,codec_output_kind_t target,uint32_t now);
bool codec_output_service(codec_output_t *s,uint32_t now);
void codec_output_abort(codec_output_t *s);
#endif
