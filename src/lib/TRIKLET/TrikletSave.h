#pragma once

#include <stdint.h>

#include "ConfigValidate.h"
#include "SnapshotStore.h"

enum class TrikletStep : uint8_t
{
    Idle = 0,
    Click = 1,
    Executing = 2,
    AskConfirm = 3,
    Confirmed = 4,
    Cancel = 5,
    Query = 6,
};

struct TrikletSaveFacts
{
    uint8_t pending;
    const char *firstItem;
    bool armed;
    Verdict verdict;
};

struct TrikletSaveReply
{
    TrikletStep step;
    const char *text;
};

struct TrikletSaveCounts
{
    uint16_t run;
    uint16_t refusedArmed;
    uint16_t refusedWindow;
    uint16_t expired;
};

const char *trikletRefusedName(ConfigField field);

class TrikletSave
{
public:
    static const uint8_t kConfirmChars = 20;
    static const uint8_t kTextChars = 17;
    static const uint32_t kDueAfterMs = 200;
    static const uint32_t kExpireMs = 5000;

    TrikletSaveReply onCommand(TrikletStep step, const TrikletSaveFacts &facts, uint32_t now);

    bool confirmed() const { return state_ == State::Due; }

    bool due(uint32_t now) const;

    bool wantsWindow(bool armed, uint32_t now) const { return due(now) && !armed; }

    void expire(bool armed, uint32_t now);

    bool mayWrite(bool armed, bool disconnected, bool timerRunning, uint32_t now);

    void finished(const CommitResult &result, bool repower);

    const TrikletSaveCounts &counts() const { return counts_; }

private:
    enum class State : uint8_t
    {
        Idle,
        AskConfirm,
        Due,
        Held,
    };

    TrikletSaveReply reply();
    void hold(const char *text);
    void refuseArmed();
    void refuseField(ConfigField field);
    TrikletSaveReply refuseOrAsk(const TrikletSaveFacts &facts);

    State state_ = State::Idle;
    uint32_t confirmedAt_ = 0;
    char text_[kConfirmChars + 1] = {};
    TrikletSaveCounts counts_ = {};
};
