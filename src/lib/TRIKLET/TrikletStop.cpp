#if defined(USE_TRIKLET) || defined(UNIT_TEST)

#include "TrikletStop.h"

TrikletStopResult TrikletStopper::stop(uint32_t boundMs)
{
    if (!started_.take(true))
    {
        return result_.get();
    }

    const uint32_t start = acts_.nowMs();
    acts_.requestPark();
    while (!acts_.loopParked() && acts_.nowMs() - start < boundMs)
    {
        acts_.pause();
    }
    TrikletStopResult result = TrikletStopResult::LoopNotParked;
    if (acts_.loopParked())
    {
        const uint32_t spent = acts_.nowMs() - start;
        const uint32_t left = spent < boundMs ? boundMs - spent : 0;
        result = acts_.stopCentral(left) ? TrikletStopResult::Stopped : TrikletStopResult::CentralNotParked;
    }
    result_.set(result);
    return result;
}

#endif
