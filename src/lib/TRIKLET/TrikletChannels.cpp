#if defined(USE_TRIKLET) || defined(UNIT_TEST)

#include "TrikletChannels.h"

#include "crsf_protocol.h"

uint8_t trikletCopyChannels(const uint32_t *channels, uint8_t max, uint16_t *us)
{
    uint8_t count = 0;
    while (count < max && channels[count] != CRSF_CHANNEL_VALUE_UNSET)
    {
        us[count] = CRSF_to_US(channels[count]);
        count++;
    }
    return count;
}

bool trikletChannelsFresh(uint32_t now, uint32_t lastValidPacket)
{
    return (int32_t)(now - lastValidPacket) < (int32_t)kTrikletChannelsStaleMs;
}

#endif
