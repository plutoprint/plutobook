#ifndef PLUTOGFX_WOFF_H
#define PLUTOGFX_WOFF_H

#include "plutogfx.h"

uint8_t* plutogfx_woff_decode(const uint8_t* data, uint32_t length, int index, uint32_t* sfnt_length);

#endif // PLUTOGFX_WOFF_H
