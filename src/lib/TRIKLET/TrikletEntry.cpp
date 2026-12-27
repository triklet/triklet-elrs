#if defined(USE_TRIKLET) || defined(UNIT_TEST)

#include "TrikletEntry.h"

ControlSample trikletGestureSample(const ControlSample &handset, const RxMap &map)
{
    ControlSample s = handset;
    for (uint8_t k = 0; k < RxMap::kSticks; k++)
    {
        if (map.source[k] >= handset.count)
        {
            s.valid = false;
            return s;
        }
        s.values[k] = handset.values[map.source[k]];
    }
    return s;
}

void TrikletEntry::begin(uint32_t now)
{
    entry_.begin(now);
    gesture_.abandon();
    sampled_ = false;
    shut_ = Shut::Open;
}

void TrikletEntry::sample(const ControlSample &handset, const RxMap &map, uint32_t now)
{
    if (!windowOpen())
    {
        return;
    }
    sampled_ = true;
    gesture_.sample(trikletGestureSample(handset, map), now);
    if (gesture_.takeRecognised())
    {
        capture(SetupAuthority::TransmitterGesture, now);
    }
}

void TrikletEntry::press(uint32_t now)
{
    capture(SetupAuthority::LocalButton, now);
}

void TrikletEntry::capture(SetupAuthority a, uint32_t now)
{
    if (shut_ == Shut::Open)
    {
        (void)entry_.capture(a, now);
    }
}

bool TrikletEntry::update(uint32_t now, ArmedReading armed, bool fcIdentified)
{
    if (!sampled_)
    {
        gesture_.tick(now);
    }
    sampled_ = false;

    uint32_t deadline;
    const bool asked = entry_.takeReadingRequest(deadline);
    if (asked)
    {
        entry_.reading(armed, fcIdentified, now);
    }
    entry_.update(now, fcIdentified, gesture_.inProgress());
    if (!entry_.gestureMayRun())
    {
        gesture_.abandon();
    }
    return asked && entry_.state() == SetupEntry::State::Accepted;
}

void TrikletEntry::close()
{
    shut_ = Shut::Closed;
    gesture_.abandon();
}

void TrikletEntry::pause()
{
    if (windowOpen())
    {
        shut_ = Shut::Paused;
        gesture_.abandon();
    }
}

void TrikletEntry::resume(uint32_t now)
{
    if (shut_ == Shut::Paused)
    {
        begin(now);
    }
}

#endif
