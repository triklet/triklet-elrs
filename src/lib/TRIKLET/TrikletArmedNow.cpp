#if defined(USE_TRIKLET) || defined(UNIT_TEST)

#include "TrikletArmedNow.h"

#include "TrikletSources.h"

const uint32_t TrikletArmedNow::kStaleMs;

static_assert(TrikletArmedNow::kStaleMs == TrikletPresence::kSilentMs, "stale is the FC's silence");

void TrikletArmedNow::heard(const TrikletFlightMode &f, uint32_t now)
{
    last_ = f;
    heardAt_ = now;
}

bool TrikletArmedNow::armed(TrikletFc fc, bool elrsArmBit, uint32_t now) const
{
    if (fc == TrikletFc::None)
    {
        return elrsArmBit;
    }
    if (now - heardAt_ > kStaleMs)
    {
        return true;
    }
    return !(fc == TrikletFc::Inav ? last_.inavDisarmed : last_.betaflightDisarmed);
}

#endif
