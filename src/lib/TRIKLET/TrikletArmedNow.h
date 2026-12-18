#pragma once

#include <stdint.h>

#include "TrikletFcFrames.h"

enum class TrikletFc : uint8_t
{
    None,
    Betaflight,
    Inav,
};

class TrikletArmedNow
{
public:
    static const uint32_t kStaleMs = 1000;

    void heard(const TrikletFlightMode &f, uint32_t now);

    bool armed(TrikletFc fc, bool elrsArmBit, uint32_t now) const;

private:
    uint32_t heardAt_ = 0;
    TrikletFlightMode last_ = {false, false};
};
