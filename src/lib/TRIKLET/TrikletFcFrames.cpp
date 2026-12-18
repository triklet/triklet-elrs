#if defined(USE_TRIKLET) || defined(UNIT_TEST)

#include "TrikletFcFrames.h"

#include <string.h>

bool trikletFromFc(const crsf_header_t *frame)
{
    if (frame->type >= CRSF_FRAMETYPE_DEVICE_PING)
    {
        return ((const crsf_ext_header_t *)frame)->orig_addr == CRSF_ADDRESS_FLIGHT_CONTROLLER;
    }
    switch (frame->type)
    {
    case CRSF_FRAMETYPE_GPS:
    case CRSF_FRAMETYPE_VARIO:
    case CRSF_FRAMETYPE_BATTERY_SENSOR:
    case CRSF_FRAMETYPE_BARO_ALTITUDE:
    case CRSF_FRAMETYPE_ATTITUDE:
    case CRSF_FRAMETYPE_FLIGHT_MODE:
        return true;
    default:
        return false;
    }
}

static bool is(const char *mode, uint8_t len, const char *name)
{
    return len == strlen(name) && memcmp(mode, name, len) == 0;
}

bool trikletInavDisarmed(const char *mode, uint8_t len)
{
    return is(mode, len, "OK") || is(mode, len, "WAIT") || is(mode, len, "!ERR");
}

bool trikletBetaflightDisarmed(const char *mode, uint8_t len)
{
    if (len < 2 || is(mode, len, "!FS!"))
    {
        return false;
    }
    const char mark = mode[len - 1];
    return mark == '*' || mark == '!' || mark == '?';
}

bool trikletReadFlightMode(const crsf_header_t *frame, TrikletFlightMode &out)
{
    if (frame->type != CRSF_FRAMETYPE_FLIGHT_MODE || frame->frame_size < CRSF_FRAME_SIZE(0))
    {
        return false;
    }
    const char *mode = (const char *)frame->payload;
    const uint8_t payloadLen = frame->frame_size - CRSF_FRAME_SIZE(0);
    const void *nul = memchr(mode, '\0', payloadLen);
    const uint8_t len = nul != nullptr ? (uint8_t)((const char *)nul - mode) : payloadLen;

    out.betaflightDisarmed = trikletBetaflightDisarmed(mode, len);
    out.inavDisarmed = trikletInavDisarmed(mode, len);
    return true;
}

#endif
