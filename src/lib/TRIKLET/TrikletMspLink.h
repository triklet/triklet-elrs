#pragma once

#include <stdint.h>

#include "CRSFEndpoint.h"
#include "CRSFRouter.h"
#include "crsf2msp.h"
#include "msp2crsf.h"

#include "RtosQueue.h"
#include "RtosWord.h"
#include "TrikletArmedNow.h"
#include "TrikletFcFrames.h"
#include "TrikletMspTraffic.h"
#include "TrikletSources.h"

class TrikletMspLink final : private CRSFEndpoint
{
public:
    static constexpr crsf_addr_e kOrigin = (crsf_addr_e)0x14;

    explicit TrikletMspLink(uint32_t (*now)());

    void begin(CRSFRouter &router, void (*onReply)());

    void pump(uint32_t now, bool teamraceMatch);

    bool write(const uint8_t *data, uint8_t len);
    uint8_t read(uint8_t *dst, uint8_t max);

    bool takeFlightMode(TrikletFlightMode &out);
    uint32_t fcFrames() const { return fcFrames_.get(); }
    bool armedOnLoop(TrikletFc fc, bool elrsArmBit, uint32_t now) const;

private:
    struct MspFrame
    {
        uint8_t len;
        uint8_t bytes[UINT8_MAX];
    };

    bool handleRaw(const crsf_header_t *message) override;

    void handleMessage(const crsf_header_t *message) override;

    void deliver(uint8_t *data, uint32_t len);

    uint32_t (*now_)();
    void (*replyQueued_)() = nullptr;

    RtosQueue<MspFrame, 1> toFc_;
    RtosQueue<MspFrame, 2> fromFc_;

    RtosWord<uint32_t> fcFrames_{0};
    RtosWord<uint8_t> flightMode_{0};
    uint8_t taken_ = 0;
    uint8_t next_ = 0;

    RtosWord<bool> mayRequest_{false};

    TrikletArmedNow armedNow_;
    TrikletMspTraffic traffic_{kOrigin};
    TrikletPresence fcPresence_;
    MSP2CROSSFIRE msp2crsf_;
    CROSSFIRE2MSP crsf2msp_;

    MspFrame last_ = {};
    MspFrame current_ = {};
};
