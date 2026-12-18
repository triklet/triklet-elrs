#if defined(USE_TRIKLET) || defined(UNIT_TEST)

#include "TrikletIdentify.h"

#include <stdio.h>

const uint32_t TrikletIdentify::kPollMs;
const uint32_t TrikletIdentify::kLeaseMs;

TrikletSaveReply TrikletIdentify::reply() const
{
    if (state_ == State::Idle)
    {
        return {TrikletStep::Idle, ""};
    }
    return {TrikletStep::Executing, text_};
}

static void movedText(char *out, size_t cap, uint32_t mask)
{
    size_t n = (size_t)snprintf(out, cap, "Moved AUX");
    bool first = true;
    for (uint8_t ch = 0; ch < 32 && n < cap; ch++)
    {
        if (mask & ((uint32_t)1 << ch))
        {
            n += (size_t)snprintf(out + n, cap - n, first ? "%u" : ",%u", (unsigned)(ch + 1));
            first = false;
        }
    }
}

void TrikletIdentify::settle(uint32_t now)
{
    identify_.tick(now);
    switch (identify_.state())
    {
    case ChannelIdentify::State::Idle:
        state_ = State::Idle;
        return;
    case ChannelIdentify::State::Identified:
        snprintf(text_, sizeof text_, "Found AUX%u", (unsigned)identify_.aux());
        identify_.abandon();
        state_ = State::Held;
        return;
    case ChannelIdentify::State::Rejected:
        if (identify_.rejection() == ChannelIdentify::Rejection::Ambiguous)
        {
            movedText(text_, kLineChars, identify_.movedMask());
        }
        else
        {
            snprintf(text_, sizeof text_, "No movement");
        }
        identify_.abandon();
        state_ = State::Held;
        return;
    case ChannelIdentify::State::Baselining:
    case ChannelIdentify::State::Acquiring:
        break;
    }
    const uint32_t elapsed = identify_.elapsedMs(now);
    const uint32_t left = elapsed >= ChannelIdentify::kAcquisitionMs ? 0 : ChannelIdentify::kAcquisitionMs - elapsed;
    snprintf(text_, sizeof text_, "Move switch %us", (unsigned)((left + 999) / 1000));
}

TrikletSaveReply TrikletIdentify::onCommand(ControlAction action, TrikletStep step, uint32_t now)
{
    if (step == TrikletStep::Click)
    {
        identify_.abandon();
        identify_.start(now);
        action_ = action;
        state_ = State::Running;
        settle(now);
        return reply();
    }
    if (action != action_ || state_ == State::Idle)
    {
        return {TrikletStep::Idle, ""};
    }
    if (step == TrikletStep::Cancel)
    {
        identify_.abandon();
        state_ = State::Idle;
        return reply();
    }
    if (state_ == State::Running)
    {
        identify_.refreshLease(now);
        settle(now);
    }
    return reply();
}

void TrikletIdentify::update(const ControlSample &s, uint32_t now)
{
    if (state_ != State::Running)
    {
        return;
    }
    identify_.update(s, now);
    if (identify_.state() == ChannelIdentify::State::Idle)
    {
        state_ = State::Idle;
    }
}

#endif
