#if defined(USE_TRIKLET) || defined(UNIT_TEST)

#include "TrikletMspLink.h"

#include <string.h>

#include "TrikletMspAllow.h"

constexpr crsf_addr_e TrikletMspLink::kOrigin;

static constexpr uint8_t kBetaflightDisarmed = 1 << 0;
static constexpr uint8_t kInavDisarmed = 1 << 1;
static constexpr uint8_t kFlightModeCount = 1 << 2;
static constexpr uint8_t kCountMask = (uint8_t)~(kBetaflightDisarmed | kInavDisarmed);

TrikletMspLink::TrikletMspLink(uint32_t (*now)())
    : CRSFEndpoint(kOrigin), now_(now) {}

void TrikletMspLink::begin(CRSFRouter &router, void (*onReply)())
{
    replyQueued_ = onReply;
    toFc_.begin();
    fromFc_.begin();
    router.addEndpoint(this);
}

void TrikletMspLink::deliver(uint8_t *data, uint32_t len)
{
    if (len > UINT8_MAX)
    {
        return;
    }
    traffic_.answered();
    MspFrame frame;
    frame.len = (uint8_t)len;
    memcpy(frame.bytes, data, len);
    if (fromFc_.send(frame) && replyQueued_ != nullptr)
    {
        replyQueued_();
    }
}

bool TrikletMspLink::handleRaw(const crsf_header_t *message)
{
    if (trikletFromFc(message))
    {
        fcFrames_.set(fcFrames_.get() + 1);
        TrikletFlightMode mode;
        if (trikletReadFlightMode(message, mode))
        {
            const uint8_t count = (uint8_t)((flightMode_.get() & kCountMask) + kFlightModeCount);
            const uint8_t verdicts = (uint8_t)((mode.betaflightDisarmed ? kBetaflightDisarmed : 0) |
                                               (mode.inavDisarmed ? kInavDisarmed : 0));
            flightMode_.set((uint8_t)(count | verdicts));
            armedNow_.heard(mode, now_());
        }
    }
    if (message->type >= CRSF_FRAMETYPE_DEVICE_PING)
    {
        const auto *ext = (const crsf_ext_header_t *)message;
        traffic_.observe(message->type, ext->dest_addr, ext->orig_addr, now_());
    }
    return false;
}

void TrikletMspLink::handleMessage(const crsf_header_t *message)
{
    if (message->type == CRSF_FRAMETYPE_MSP_RESP &&
        ((const crsf_ext_header_t *)message)->orig_addr == CRSF_ADDRESS_FLIGHT_CONTROLLER)
    {
        crsf2msp_.parse((const uint8_t *)message, [this](uint8_t *data, uint32_t len) { deliver(data, len); });
    }
}

void TrikletMspLink::pump(uint32_t now, bool teamraceMatch)
{
    fcPresence_.observe(fcFrames(), now);
    traffic_.fcHeard(fcPresence_.present(now));
    const bool open = traffic_.maySend(teamraceMatch, now);
    mayRequest_.set(open);

    MspFrame frame;
    if (toFc_.receive(frame, 0))
    {
        if (!open)
        {
            return;
        }
        last_ = frame;
        traffic_.sent(now);
    }
    else if (!open || !traffic_.takeResend(now))
    {
        return;
    }
    msp2crsf_.parse(nullptr, last_.bytes, last_.len, kOrigin, CRSF_ADDRESS_FLIGHT_CONTROLLER);
}

bool TrikletMspLink::write(const uint8_t *data, uint8_t len)
{
    if (!trikletMspAllowed(data, len) || !mayRequest_.get())
    {
        return false;
    }
    MspFrame frame;
    frame.len = len;
    memcpy(frame.bytes, data, len);
    return toFc_.send(frame);
}

uint8_t TrikletMspLink::read(uint8_t *dst, uint8_t max)
{
    if (next_ >= current_.len)
    {
        if (!fromFc_.receive(current_, 0))
        {
            return 0;
        }
        next_ = 0;
    }
    const uint8_t left = current_.len - next_;
    const uint8_t n = max < left ? max : left;
    memcpy(dst, current_.bytes + next_, n);
    next_ += n;
    return n;
}

bool TrikletMspLink::takeFlightMode(TrikletFlightMode &out)
{
    const uint8_t word = flightMode_.get();
    if ((word & kCountMask) == (taken_ & kCountMask))
    {
        return false;
    }
    taken_ = word;
    out.betaflightDisarmed = (word & kBetaflightDisarmed) != 0;
    out.inavDisarmed = (word & kInavDisarmed) != 0;
    return true;
}

bool TrikletMspLink::armedOnLoop(TrikletFc fc, bool elrsArmBit, uint32_t now) const
{
    return armedNow_.armed(fc, elrsArmBit, now);
}

#endif
