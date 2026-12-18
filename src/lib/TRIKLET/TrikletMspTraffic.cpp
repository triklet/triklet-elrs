#if defined(USE_TRIKLET) || defined(UNIT_TEST)

#include "TrikletMspTraffic.h"

#include "crsf_protocol.h"

#include <algorithm>

const uint32_t TrikletMspTraffic::kOtherHoldMs;
const uint32_t TrikletMspTraffic::kOtherQuietMs;
const uint32_t TrikletMspTraffic::kResendWindowMs;
const uint32_t TrikletMspTraffic::kUnansweredAttempts;
const uint32_t TrikletMspTraffic::kBackoffMs;
const uint32_t TrikletMspTraffic::kBackoffMaxMs;

void TrikletMspTraffic::observe(uint8_t type, uint8_t dest, uint8_t orig, uint32_t now)
{
    if (orig == CRSF_ADDRESS_FLIGHT_CONTROLLER)
    {
        if (type == CRSF_FRAMETYPE_MSP_RESP && dest != origin_)
        {
            heldUntil_ = now + kOtherQuietMs;
            holding_ = true;
        }
        return;
    }
    const bool toFc = type == CRSF_FRAMETYPE_MSP_REQ || type == CRSF_FRAMETYPE_MSP_WRITE;
    if (toFc && dest == CRSF_ADDRESS_FLIGHT_CONTROLLER && orig != origin_)
    {
        heldUntil_ = now + kOtherHoldMs;
        holding_ = true;
        if (resendable_)
        {
            collided_ = true;
            renew();
        }
    }
}

void TrikletMspTraffic::fcHeard(bool heard)
{
    if (heard && !fcHeard_)
    {
        renew();
    }
    fcHeard_ = heard;
}

bool TrikletMspTraffic::maySend(bool teamraceMatch, uint32_t now) const
{
    if (!teamraceMatch || !fcHeard_)
    {
        return false;
    }
    if (unanswered_ >= kUnansweredAttempts && now - sentAt_ < backoffMs())
    {
        return false;
    }
    return !holding_ || (int32_t)(now - heldUntil_) >= 0;
}

uint32_t TrikletMspTraffic::backoffMs() const
{
    static_assert((kBackoffMs << 5) >= kBackoffMaxMs, "five doublings reach the cap");
    const uint32_t doublings = std::min<uint32_t>(unanswered_ - kUnansweredAttempts, 5);
    return std::min(kBackoffMs << doublings, kBackoffMaxMs);
}

void TrikletMspTraffic::sent(uint32_t now)
{
    sentAt_ = now;
    collided_ = false;
    resendable_ = true;
    unanswered_++;
}

void TrikletMspTraffic::answered()
{
    resendable_ = false;
    collided_ = false;
    renew();
}

void TrikletMspTraffic::renew()
{
    unanswered_ = 0;
}

bool TrikletMspTraffic::takeResend(uint32_t now)
{
    if (!collided_)
    {
        return false;
    }
    collided_ = false;
    const bool resend = resendable_ && (int32_t)(now - sentAt_) < (int32_t)kResendWindowMs;
    resendable_ = false;
    return resend;
}

#endif
