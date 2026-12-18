#include "TrikletMsp.h"

#if defined(USE_TRIKLET)

#include <Arduino.h>
#include <string.h>

#include "CRSFEndpoint.h"
#include "CRSFRouter.h"
#include "common.h"
#include "crsf2msp.h"
#include "msp2crsf.h"

#include "MspPort.h"
#include "RtosQueue.h"
#include "RtosWord.h"
#include "TrikletMspAllow.h"
#include "TrikletMspTraffic.h"
#include "TrikletSources.h"

static constexpr auto kOrigin = (crsf_addr_e)0x14;

struct MspFrame
{
    uint8_t len;
    uint8_t bytes[UINT8_MAX];
};

static RtosQueue<MspFrame, 1> toFc;
static RtosQueue<MspFrame, 2> fromFc;
static RtosWord<uint32_t> fcFrames(0);
static RtosWord<uint8_t> flightMode(0);
static constexpr uint8_t kBetaflightDisarmed = 1 << 0;
static constexpr uint8_t kInavDisarmed = 1 << 1;
static constexpr uint8_t kFlightModeCount = 1 << 2;
static constexpr uint8_t kCountMask = (uint8_t)~(kBetaflightDisarmed | kInavDisarmed);

static RtosWord<bool> mayRequest(false);

static TrikletArmedNow armedNow;

static TrikletMspTraffic traffic(kOrigin);
static TrikletPresence fcPresence;
static MSP2CROSSFIRE msp2crsf;
static CROSSFIRE2MSP crsf2msp;
static void (*replyQueued)() = nullptr;

static void deliver(uint8_t *data, uint32_t len)
{
    if (len > UINT8_MAX)
    {
        return;
    }
    traffic.answered();
    MspFrame frame;
    frame.len = (uint8_t)len;
    memcpy(frame.bytes, data, len);
    if (fromFc.send(frame) && replyQueued != nullptr)
    {
        replyQueued();
    }
}

class TrikletMspEndpoint final : public CRSFEndpoint
{
public:
    TrikletMspEndpoint()
        : CRSFEndpoint(kOrigin) {}

    bool handleRaw(const crsf_header_t *message) override
    {
        if (trikletFromFc(message))
        {
            fcFrames.set(fcFrames.get() + 1);
            TrikletFlightMode mode;
            if (trikletReadFlightMode(message, mode))
            {
                const uint8_t count = (uint8_t)((flightMode.get() & kCountMask) + kFlightModeCount);
                const uint8_t verdicts = (uint8_t)((mode.betaflightDisarmed ? kBetaflightDisarmed : 0) |
                                                   (mode.inavDisarmed ? kInavDisarmed : 0));
                flightMode.set((uint8_t)(count | verdicts));
                armedNow.heard(mode, millis());
            }
        }
        if (message->type >= CRSF_FRAMETYPE_DEVICE_PING)
        {
            const auto *ext = (const crsf_ext_header_t *)message;
            traffic.observe(message->type, ext->dest_addr, ext->orig_addr, millis());
        }
        return false;
    }

    void handleMessage(const crsf_header_t *message) override
    {
        if (message->type == CRSF_FRAMETYPE_MSP_RESP &&
            ((const crsf_ext_header_t *)message)->orig_addr == CRSF_ADDRESS_FLIGHT_CONTROLLER)
        {
            crsf2msp.parse((const uint8_t *)message, deliver);
        }
    }
};

static TrikletMspEndpoint endpoint;

void trikletMspBegin(void (*onReply)())
{
    replyQueued = onReply;
    toFc.begin();
    fromFc.begin();
    crsfRouter.addEndpoint(&endpoint);
}

void trikletMspPump(uint32_t now)
{
    fcPresence.observe(trikletFcFrames(), now);
    traffic.fcHeard(fcPresence.present(now));
    const bool open = traffic.maySend(teamraceHasModelMatch, now);
    mayRequest.set(open);

    static MspFrame last;
    MspFrame frame;
    if (toFc.receive(frame, 0))
    {
        if (!open)
        {
            return;
        }
        last = frame;
        traffic.sent(now);
    }
    else if (!open || !traffic.takeResend(now))
    {
        return;
    }
    msp2crsf.parse(nullptr, last.bytes, last.len, kOrigin, CRSF_ADDRESS_FLIGHT_CONTROLLER);
}

bool mspPortWrite(const uint8_t *data, uint8_t len)
{
    if (!trikletMspAllowed(data, len) || !mayRequest.get())
    {
        return false;
    }
    MspFrame frame;
    frame.len = len;
    memcpy(frame.bytes, data, len);
    return toFc.send(frame);
}

bool trikletTakeFlightMode(TrikletFlightMode &out)
{
    static uint8_t taken = 0;
    const uint8_t word = flightMode.get();
    if ((word & kCountMask) == (taken & kCountMask))
    {
        return false;
    }
    taken = word;
    out.betaflightDisarmed = (word & kBetaflightDisarmed) != 0;
    out.inavDisarmed = (word & kInavDisarmed) != 0;
    return true;
}

uint32_t trikletFcFrames()
{
    return fcFrames.get();
}

bool trikletArmedOnLoop(TrikletFc fc, bool elrsArmBit, uint32_t now)
{
    return armedNow.armed(fc, elrsArmBit, now);
}

uint8_t mspPortRead(uint8_t *dst, uint8_t max)
{
    static MspFrame current;
    static uint8_t next = 0;
    if (next >= current.len)
    {
        if (!fromFc.receive(current, 0))
        {
            return 0;
        }
        next = 0;
    }
    const uint8_t left = current.len - next;
    const uint8_t n = max < left ? max : left;
    memcpy(dst, current.bytes + next, n);
    next += n;
    return n;
}

#endif
