#if defined(USE_TRIKLET) || defined(UNIT_TEST)

#include "TrikletMark.h"

#if !defined(TRIKLET_VERSION_MAJOR)
#define TRIKLET_VERSION_MAJOR 0
#endif
#if !defined(TRIKLET_VERSION_MINOR)
#define TRIKLET_VERSION_MINOR 0
#endif
#if !defined(TRIKLET_VERSION_PATCH)
#define TRIKLET_VERSION_PATCH 0
#endif

extern const volatile uint8_t kTrikletHardwareMark[] = {
    'T',
    'K',
    'H',
    'W',
    kTrikletHardwareTag,
    TRIKLET_VERSION_MAJOR,
    TRIKLET_VERSION_MINOR,
    TRIKLET_VERSION_PATCH,
};

uint32_t trikletHardwareVer()
{
    return trikletHardwareMark(kTrikletHardwareMark[5], kTrikletHardwareMark[6], kTrikletHardwareMark[7]);
}

#endif
