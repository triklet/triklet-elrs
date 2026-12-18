#if defined(USE_TRIKLET) || defined(UNIT_TEST)

#include "TrikletSave.h"

#include <stdio.h>

const uint8_t TrikletSave::kConfirmChars;
const uint8_t TrikletSave::kTextChars;
const uint32_t TrikletSave::kDueAfterMs;
const uint32_t TrikletSave::kExpireMs;

const char *trikletRefusedName(ConfigField field)
{
    switch (field)
    {
    case ConfigField::RecordControl:
        return "Rec";
    case ConfigField::ModeControl:
        return "Mode";
    case ConfigField::SwitchCameraControl:
        return "Cam";
    default:
        return "config";
    }
}

TrikletSaveReply TrikletSave::reply()
{
    switch (state_)
    {
    case State::AskConfirm:
        return {TrikletStep::AskConfirm, text_};
    case State::Due:
    case State::Held:
        return {TrikletStep::Executing, text_};
    case State::Idle:
        break;
    }
    return {TrikletStep::Idle, ""};
}

void TrikletSave::hold(const char *text)
{
    snprintf(text_, sizeof text_, "%s", text);
    state_ = State::Held;
}

void TrikletSave::refuseArmed()
{
    counts_.refusedArmed++;
    hold("Refused: armed");
}

void TrikletSave::refuseField(ConfigField field)
{
    snprintf(text_, sizeof text_, "Refused: %s", trikletRefusedName(field));
    state_ = State::Held;
}

TrikletSaveReply TrikletSave::refuseOrAsk(const TrikletSaveFacts &facts)
{
    if (facts.pending == 0)
    {
        hold("Nothing to save");
    }
    else if (facts.armed)
    {
        refuseArmed();
    }
    else if (!facts.verdict.ok)
    {
        refuseField(facts.verdict.field);
    }
    else
    {
        snprintf(text_, sizeof text_, "Save %u: %s%s", (unsigned)facts.pending, facts.firstItem,
                 facts.pending > 1 ? ".." : "");
        state_ = State::AskConfirm;
    }
    return reply();
}

TrikletSaveReply TrikletSave::onCommand(TrikletStep step, const TrikletSaveFacts &facts, uint32_t now)
{
    switch (step)
    {
    case TrikletStep::Click:
        if (state_ == State::Due)
        {
            return reply();
        }
        return refuseOrAsk(facts);

    case TrikletStep::Confirmed:
        if (state_ != State::AskConfirm)
        {
            return reply();
        }
        if (refuseOrAsk(facts).step != TrikletStep::AskConfirm)
        {
            return reply();
        }
        snprintf(text_, sizeof text_, "Saving");
        state_ = State::Due;
        confirmedAt_ = now;
        return reply();

    case TrikletStep::Cancel:
        if (state_ != State::Due)
        {
            state_ = State::Idle;
        }
        return {TrikletStep::Idle, ""};

    case TrikletStep::Query:
    case TrikletStep::Idle:
    case TrikletStep::Executing:
    case TrikletStep::AskConfirm:
        break;
    }
    return reply();
}

bool TrikletSave::due(uint32_t now) const
{
    return confirmed() && now - confirmedAt_ >= kDueAfterMs;
}

void TrikletSave::expire(bool armed, uint32_t now)
{
    if (state_ != State::Due)
    {
        return;
    }
    if (armed)
    {
        refuseArmed();
    }
    else if (now - confirmedAt_ > kExpireMs)
    {
        counts_.expired++;
        hold("Not saved: busy");
    }
}

bool TrikletSave::mayWrite(bool armed, bool disconnected, bool timerRunning, uint32_t now)
{
    if (!due(now))
    {
        return false;
    }
    if (armed)
    {
        refuseArmed();
        return false;
    }
    if (!disconnected || timerRunning)
    {
        counts_.refusedWindow++;
        hold("Not saved: link");
        return false;
    }
    counts_.run++;
    return true;
}

void TrikletSave::finished(const CommitResult &result, bool repower)
{
    switch (result.status)
    {
    case CommitStatus::Ok:
        hold(repower ? "Saved. Repower RX" : "Saved");
        return;
    case CommitStatus::Invalid:
        refuseField(result.verdict.field);
        return;
    case CommitStatus::StorageError:
        break;
    }
    hold("Not saved: store");
}

#endif
