/* SPDX-License-Identifier: MIT */
#include "i2s_timing.h"

uint32_t i2s_frame_position(uint32_t epoch,uint32_t remaining) {
  uint32_t position=(192u-remaining)%192u/2u;
  uint32_t base=(epoch/2u)*96u;
  if((epoch&1u) && position<48u) base+=96u;
  return base+position;
}
