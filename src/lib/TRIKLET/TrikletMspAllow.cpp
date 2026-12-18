#if defined(USE_TRIKLET) || defined(UNIT_TEST)

#include "TrikletMspAllow.h"

static const uint8_t kHeaderBytes = 8;
static const uint8_t kCrcBytes = 1;

static const uint16_t kAllowed[] = {
    1,
    2,
    3,
    64,
    0x2100,
    0x2102,
    0x3007,
};

bool trikletMspAllowed(const uint8_t *frame, uint8_t len)
{
    if (len < kHeaderBytes + kCrcBytes || frame[0] != '$' || frame[1] != 'X' || frame[2] != '<')
    {
        return false;
    }

    const uint16_t size = (uint16_t)(frame[6] | (frame[7] << 8));
    if (len != kHeaderBytes + size + kCrcBytes)
    {
        return false;
    }

    const uint16_t command = (uint16_t)(frame[4] | (frame[5] << 8));
    for (uint16_t allowed : kAllowed)
    {
        if (command == allowed)
        {
            return true;
        }
    }
    return false;
}

#endif
