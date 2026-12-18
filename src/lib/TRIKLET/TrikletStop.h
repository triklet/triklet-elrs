#pragma once

#include <stdint.h>

#include "Claim.h"
#include "RtosWord.h"

struct TrikletStopActs
{
    void (*requestPark)();
    bool (*loopParked)();
    uint32_t (*nowMs)();
    void (*pause)();
    bool (*stopCentral)(uint32_t leftMs);
};

enum class TrikletStopResult : uint8_t
{
    Stopped,
    LoopNotParked,
    CentralNotParked,
    InProgress,
};

class TrikletStopper
{
public:
    explicit TrikletStopper(const TrikletStopActs &acts)
        : acts_(acts), result_(TrikletStopResult::InProgress) {}

    TrikletStopResult stop(uint32_t boundMs);

private:
    const TrikletStopActs &acts_;
    Claim<bool, false> started_;
    RtosWord<TrikletStopResult> result_;
};
