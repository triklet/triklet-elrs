#pragma once

#include <stdint.h>

#include "ChannelIdentify.h"
#include "ConfigDocument.h"
#include "ControlSample.h"
#include "TrikletSave.h"

class TrikletIdentify
{
public:
    static const uint32_t kPollMs = 2000;
    static const uint32_t kLeaseMs = 3 * kPollMs;

    TrikletIdentify()
        : identify_(kLeaseMs) {}

    TrikletSaveReply onCommand(ControlAction action, TrikletStep step, uint32_t now);

    void update(const ControlSample &s, uint32_t now);

    bool active() const { return state_ == State::Running; }

private:
    enum class State : uint8_t
    {
        Idle,
        Running,
        Held,
    };

    TrikletSaveReply reply() const;
    void settle(uint32_t now);

    ChannelIdentify identify_;
    State state_ = State::Idle;
    ControlAction action_ = ControlAction::Record;
    static const uint8_t kLineChars = TrikletSave::kTextChars + 1;
    char text_[kLineChars + 3] = {};
};
