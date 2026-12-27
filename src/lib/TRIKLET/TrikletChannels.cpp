#if defined(USE_TRIKLET) || defined(UNIT_TEST)

#include "TrikletChannels.h"

#include <stdio.h>

#include "OTA.h"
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

uint8_t trikletCarriedAux(bool fullRes, uint8_t switchMode)
{
    if (!fullRes)
    {
        return 8;
    }
    switch (switchMode)
    {
    case smHybridOr16ch:
        return 12;
    case sm12ch:
        return 8;
    default:
        return 4;
    }
}

void trikletChannelOptions(char *out, size_t cap, uint8_t carried, uint8_t shown)
{
    const uint8_t last = shown > carried ? shown : carried;
    size_t n = (size_t)snprintf(out, cap, "Off");
    for (uint8_t aux = 1; aux <= last && n < cap; aux++)
    {
        n += (size_t)snprintf(out + n, cap - n, ";AUX%u%s", (unsigned)aux, aux > carried ? "!" : "");
    }
}

bool trikletChannelsFresh(uint32_t now, uint32_t lastValidPacket)
{
    return (int32_t)(now - lastValidPacket) < (int32_t)kTrikletChannelsStaleMs;
}

#endif
