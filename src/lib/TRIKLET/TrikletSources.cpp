#if defined(USE_TRIKLET) || defined(UNIT_TEST)

#include "TrikletSources.h"

const uint32_t TrikletPresence::kSilentMs;

void TrikletGate::offer(const ControlSample &s)
{
    pending_ = s;
    havePending_ = true;
}

bool TrikletGate::takeSample(ControlSample &out)
{
    if (!havePending_)
    {
        return false;
    }
    out = pending_;
    havePending_ = false;
    return true;
}

void TrikletArmedReader::heard(const TrikletFlightMode &f, bool inav)
{
    if (open_)
    {
        const bool disarmed = inav ? f.inavDisarmed : f.betaflightDisarmed;
        resolve(disarmed ? ArmedReading::Disarmed : ArmedReading::Armed);
    }
}

void TrikletArmedReader::update(uint32_t now)
{
    if (open_ && (int32_t)(now - deadline_) >= 0)
    {
        resolve(ArmedReading::Armed);
    }
}

void TrikletArmedReader::requestArmedReading(uint32_t deadline)
{
    open_ = true;
    ready_ = false;
    deadline_ = deadline;
}

void TrikletArmedReader::retireArmedReading()
{
    open_ = false;
    ready_ = false;
}

bool TrikletArmedReader::takeArmedReading(ArmedReading &out)
{
    if (!ready_)
    {
        return false;
    }
    out = result_;
    ready_ = false;
    return true;
}

void TrikletArmedReader::resolve(ArmedReading r)
{
    open_ = false;
    ready_ = true;
    result_ = r;
}

void TrikletPresence::observe(uint32_t frames, uint32_t now)
{
    if (frames != frames_)
    {
        frames_ = frames;
        heardAt_ = now;
    }
}

#endif
