#pragma once
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

void unsharp_rgba(uint8_t *, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, float);

#ifdef __cplusplus
}
#endif