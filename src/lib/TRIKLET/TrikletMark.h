#pragma once

#include <stdint.h>

static const uint8_t kTrikletHardwareTag = 'T';
inline uint32_t trikletHardwareMark(uint8_t major, uint8_t minor, uint8_t patch)
{
    return (uint32_t)kTrikletHardwareTag << 24 | (uint32_t)major << 16 | (uint32_t)minor << 8 | patch;
}

uint32_t trikletHardwareVer();
