#if defined(USE_TRIKLET) || defined(UNIT_TEST)

#include "TrikletFcSeen.h"

#include <stdio.h>

void TrikletFcSeen::update(const FcLinkFacts &live)
{
    const bool again = live.state == FcState::Identifying && facts_.state != FcState::Identifying;
    const bool quiet = live.state == FcState::NotIdentified && fcAnswered(facts_.state);
    if (!again && !quiet)
    {
        facts_ = live;
    }
}

uint32_t trikletFcWord(const FcLinkFacts &f)
{
    return (uint32_t)f.state | (uint32_t)f.variant << 4 | (uint32_t)f.version.major << 8 |
           (uint32_t)f.version.minor << 16 | (uint32_t)f.version.patch << 24;
}

void trikletFcText(uint32_t word, char *out, size_t cap)
{
    const FcState state = (FcState)(word & 0x0f);
    const char *fixed = "identifying";
    switch (state)
    {
    case FcState::Supported:
    case FcState::UnsupportedVersion:
    {
        const FcVariant variant = (FcVariant)(word >> 4 & 0x0f);
        char version[16];
        fcVersionText(variant, {(uint8_t)(word >> 8), (uint8_t)(word >> 16), (uint8_t)(word >> 24)}, version,
                      sizeof version);
        snprintf(out, cap, "%s %s%s", fcVariantName(variant), version,
                 state == FcState::UnsupportedVersion ? " old" : "");
        return;
    }
    case FcState::UnsupportedVariant:
        fixed = "unsupported";
        break;
    case FcState::NotIdentified:
        fixed = "not found";
        break;
    case FcState::Identifying:
        break;
    }
    snprintf(out, cap, "%s", fixed);
}

#endif
