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

    void pause();

    void resume(uint32_t now);

    bool windowOpen() const { return entry_.gestureMayRun() && shut_ == Shut::Open; }

    uint8_t progress() const { return gesture_.progress(); }

    bool takeOutcome(SetupOutcome &out) { return entry_.takeOutcome(out); }

private:
    void capture(SetupAuthority a, uint32_t now);

    SetupEntry entry_;
    StickGesture gesture_;
    enum class Shut : uint8_t
    {
        Open,
        Paused,
        Closed,
    };

    bool sampled_ = false;
    Shut shut_ = Shut::Open;
};
