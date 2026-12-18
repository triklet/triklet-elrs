#pragma once

#include <stdint.h>

#include "ControlSample.h"
#include "MspPayloads.h"
#include "SetupEntry.h"
#include "StickGesture.h"

static constexpr RxMap kTrikletNoRxMap = {{0xFF, 0xFF, 0xFF, 0xFF}};

ControlSample trikletGestureSample(const ControlSample &handset, const RxMap &map);

class TrikletEntry
{
public:
    void begin(uint32_t now);

    void sample(const ControlSample &handset, const RxMap &map, uint32_t now);

    void press(uint32_t now);

    bool update(uint32_t now, ArmedReading armed, bool fcIdentified);

    void close();

    bool windowOpen() const { return entry_.gestureMayRun() && !closed_; }

    uint8_t progress() const { return gesture_.progress(); }

    bool takeOutcome(SetupOutcome &out) { return entry_.takeOutcome(out); }

private:
    void capture(SetupAuthority a, uint32_t now);

    SetupEntry entry_;
    StickGesture gesture_;
    bool sampled_ = false;
    bool closed_ = false;
};
