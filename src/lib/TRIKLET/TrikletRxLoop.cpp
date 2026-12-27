#if defined(USE_TRIKLET) || defined(UNIT_TEST)

#include "TrikletRxLoop.h"

void TrikletRxLoop::begin(uint32_t now)
{
    entry_.begin(now);
    windowOpenNow_.set(entry_.windowOpen());
}

void TrikletRxLoop::hostEvent(const TrikletRxFacts &facts, uint32_t now)
{
    if (facts.wifi || facts.serialUpdate)
    {
        entry_.close();
        closeWords();
    }
    else if (facts.binding)
    {
        entry_.pause();
        closeWords();
    }
    else
    {
        entry_.resume(now);
        windowOpenNow_.set(entry_.windowOpen());
    }
    if (facts.serialUpdate)
    {
        return;
    }
    if (facts.wifi && hostMode_.get() != TrikletHostMode::WifiMode)
    {
        edits_.reset(settings_.saved().bridge);
    }
    hostMode_.set(trikletHostModeNext(hostMode_.get(), facts.wifi, facts.binding));
}

void TrikletRxLoop::sample(ControlSample &sample, uint8_t carriedAux, uint32_t now)
{
    if (sample.valid)
    {
        carriedAux_.set(carriedAux);
    }
    publisher_.publish(sample);
    (void)publisher_.take(sample);
    identify_.update(sample, now);
    entry_.sample(sample, rxMapForLoop_.get(), now);
}

TrikletSaveReply TrikletRxLoop::saveCommand(TrikletStep step, bool elrsArmBit, uint32_t now)
{
    if (hostMode_.get() == TrikletHostMode::WifiMode)
    {
        return {TrikletStep::Idle, ""};
    }
    TrikletSaveFacts f = {};
    if (step == TrikletStep::Click || step == TrikletStep::Confirmed)
    {
        edits_.firstPending(item_, sizeof item_);
        f.pending = edits_.pendingCount();
        f.firstItem = item_;
        f.armed = armedNow(elrsArmBit, now);
        f.verdict = settings_.check(edits_.compose());
    }
    return save_.onCommand(step, f, now);
}

bool TrikletRxLoop::savePending(bool elrsArmBit, uint32_t now)
{
    return hostMode_.get() != TrikletHostMode::WifiMode && save_.confirmed() &&
           save_.wantsWindow(armedNow(elrsArmBit, now), now);
}

void TrikletRxLoop::saveInWindow(const TrikletRxFacts &facts, bool elrsArmBit, uint32_t now)
{
    if (hostMode_.get() == TrikletHostMode::WifiMode)
    {
        return;
    }
    if (!save_.mayWrite(armedNow(elrsArmBit, now), facts.disconnected, facts.timerRunning, now))
    {
        return;
    }
    const BridgeConfig next = edits_.compose();
    const CommitResult result = acts_.commit(next);
    save_.finished(result, next.cameraFunction == facts.cameraGated);
    if (result.ok())
    {
        edits_.reset(settings_.saved().bridge);
        acts_.configSaved(settings_.saved().bridge);
    }
}

void TrikletRxLoop::expireSave(bool elrsArmBit, uint32_t now)
{
    if (save_.confirmed())
    {
        save_.expire(armedNow(elrsArmBit, now), now);
    }
}

ArmedReading TrikletRxLoop::armedReading(bool fcIdentified, bool elrsArmBit, uint32_t now) const
{
    if (elrsArmBit || (fcIdentified && armedNow(elrsArmBit, now)))
    {
        return ArmedReading::Armed;
    }
    return fcIdentified ? ArmedReading::Disarmed : ArmedReading::Unknown;
}

void TrikletRxLoop::windowUpdate(bool elrsArmBit, uint32_t now)
{
    const bool pressed = pressWanted_.get();
    if (pressed)
    {
        pressWanted_.set(false);
    }
    if (!entry_.windowOpen())
    {
        return;
    }
    if (pressed)
    {
        entry_.press(now);
    }
    const TrikletFc fc = fcForLoop_.get();
    const bool fcIdentified = fc != TrikletFc::None;
    if (entry_.update(now, armedReading(fcIdentified, elrsArmBit, now), fcIdentified))
    {
        acts_.enterWifi();
    }
    if (!entry_.windowOpen())
    {
        closeWords();
        acts_.windowClosed();
        return;
    }
    rxMapWanted_.set(fcIdentified && !acts_.armed(fc, elrsArmBit, now));
}

void TrikletRxLoop::closeWords()
{
    windowOpenNow_.set(false);
    rxMapWanted_.set(false);
}

void TrikletRxLoop::feedbackPublish()
{
    SetupOutcome o;
    if (entry_.takeOutcome(o))
    {
        acts_.outcome(o);
    }
    gestureProgress_.set(entry_.windowOpen() ? entry_.progress() : 0);
}

#endif
