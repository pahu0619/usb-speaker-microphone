/* SPDX-License-Identifier: MIT */
#ifndef RADIOMIC_NAU88L24_H
#define RADIOMIC_NAU88L24_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
enum { NAU88L24_ADDRESS_7BIT = 0x1a };
typedef struct {
  void *context;
  bool (*write)(void *context, uint8_t address, const uint8_t *bytes, size_t n);
   
  bool (*write_read)(void *context, uint8_t address, const uint8_t *tx,
                     size_t tx_n, uint8_t *rx, size_t rx_n);
  void (*delay_ms)(void *context, uint32_t ms);
} nau88l24_bus_t;
extern uint8_t nau_diag_operation, nau_diag_register;
void nau_diag_clear(void);
bool nau88l24_write(const nau88l24_bus_t *bus, uint16_t reg, uint16_t value);
bool nau88l24_read(const nau88l24_bus_t *bus, uint16_t reg, uint16_t *value);

bool nau88l24_prepare_bias(const nau88l24_bus_t *bus);

bool nau88l24_configure_clock(const nau88l24_bus_t *bus);
 
bool nau88l24_identify(const nau88l24_bus_t *bus, uint16_t *id);

bool nau88l24_prepare_mic(const nau88l24_bus_t *bus, uint8_t gain_db);
bool nau88l24_mic_mute(const nau88l24_bus_t *bus, bool muted);

bool nau88l24_start_paths(const nau88l24_bus_t *bus,uint8_t microphone_gain_db);
#endif
