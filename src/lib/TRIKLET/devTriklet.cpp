#include "devTriklet.h"

#if defined(USE_TRIKLET)

#include "OTA.h"
#include "common.h"
#include "devButton.h"
#include "hwTimer.h"

#include "BridgePass.h"
#include "CameraStack.h"
#include "ControlSample.h"
#include "FcLink.h"
#include "FcStage.h"
#include "Identity.h"
#include "MspClient.h"
#include "RtosQueue.h"
#include "RtosTask.h"
#include "RtosWake.h"
#include "SamplePublisher.h"
#include "SetupFeedback.h"
#include "Store.h"
#include "TrikletCamera.h"
#include "TrikletChannels.h"
#include "TrikletEntry.h"
#include "TrikletHostMode.h"
#include "TrikletLoop.h"
#include "TrikletMsp.h"
#include "TrikletSettings.h"
#include "TrikletSetup.h"
#include "TrikletSources.h"
#include "TrikletStop.h"

static constexpr uint32_t kSamplePeriodMs = 20;

static constexpr FcVersionFloors kFcFloors = {
    kStandaloneFcFloors.betaflight, kStandaloneFcFloors.betaflightFloor, true, {9, 0, 0}};

static constexpr int kPumpPeriodMs = 5;

static constexpr uint32_t kMspDeadlineMs = 250;

static constexpr uint32_t kLoopWaitMs = kSamplePeriodMs;

static constexpr uint32_t kTaskPriority = 1;
static constexpr int kTaskCore = 0;
static constexpr uint32_t kTaskStackBytes = 6144;

static constexpr uint32_t kSerialStopBoundMs = 500;
static constexpr uint32_t kUploadStopBoundMs = 3000;

extern uint32_t LastValidPacket;

static TrikletSettings settings;
static TrikletStagedEdits edits;
static TrikletSave save;
static TrikletIdentify identify;
static RtosWord<bool> active(false);
static RtosWord<bool> taskFailed(false);

bool trikletActive()
{
    return active.get();
}

bool trikletTaskFailed()
{
    return taskFailed.get();
}

TrikletStagedEdits &trikletStaged()
{
    return edits;
}

TrikletIdentify &trikletIdentify()
{
    return identify;
}

static SamplePublisher publisher;
struct TrikletInput
{
    ControlSample sample;
    bool identifyOpen;
};
static RtosQueue<TrikletInput, 1> inbox;
static RtosQueue<BridgeConfig, 1> configInbox;
static uint32_t lastSampleMs;
static RtosWake loopWake;
static RtosWord<TrikletHostMode> hostMode(TrikletHostMode::Run);
static RtosWord<bool> parkWanted(false);
static RtosWord<bool> loopParked(false);
static RtosWord<TrikletFc> fcForLoop(TrikletFc::None);
static RtosWord<bool> rxMapWanted(false);
static_assert(sizeof(RtosWord<RxMap>) == sizeof(RtosWord<uint32_t>) &&
                  alignof(RtosWord<RxMap>) == alignof(RtosWord<uint32_t>) && sizeof(RxMap) == 4,
              "RxMap crosses as a word does");
static RtosWord<RxMap> rxMapForLoop(kTrikletNoRxMap);

static TrikletEntry entry;
static RtosWord<bool> pressWanted(false);
static RtosWord<bool> windowOpenNow(false);
static RtosWord<uint8_t> gestureProgress(0);
static RtosQueue<SetupOutcome, 1> setupOutcomes;

extern void setWifiUpdateMode();

static MspClient msp(kMspDeadlineMs);
static TrikletGate gate;
static TrikletArmedReader armedReader;
static TrikletPresence presence;
static FcLink fcLink(msp, kSamplePeriodMs, kFcFloors, gate, armedReader);
static SetupFeedback feedback;
static BridgeConfig bridge;

static BridgeMode passMode = BridgeMode::Run;

static void wakeLoop()
{
    loopWake.wake();
}

static void requestPark()
{
    parkWanted.set(true);
    wakeLoop();
}

bool trikletLoopRuns()
{
    return loopWake.bound() && !parkWanted.get();
}

bool trikletSetupWindowOpen()
{
    return windowOpenNow.get();
}

static bool loopHasParked()
{
    return !loopWake.bound() || loopParked.get();
}

static uint32_t nowMs()
{
    return millis();
}

static void pauseTick()
{
    vTaskDelay(1);
}

static const TrikletStopActs stopActs = {requestPark, loopHasParked, nowMs, pauseTick, trikletCameraStop};
static TrikletStopper stopper(stopActs);

bool trikletStopForUpload()
{
    return stopper.stop(kUploadStopBoundMs) == TrikletStopResult::Stopped;
}

static TrikletFc identifiedFc()
{
    if (fcLink.state() != FcState::Supported)
    {
        return TrikletFc::None;
    }
    switch (fcLink.variant())
    {
    case FcVariant::Betaflight:
        return TrikletFc::Betaflight;
    case FcVariant::Inav:
        return TrikletFc::Inav;
    default:
        return TrikletFc::None;
    }
}

static void trikletLoop(void *)
{
    loopWake.bind();
    TrikletInput input = {};
    for (;;)
    {
        loopWake.wait(kLoopWaitMs);
        if (parkWanted.get())
        {
            rtosPark(loopParked);
        }
        (void)configInbox.receive(bridge, 0);
        const bool sampled = inbox.receive(input, 0);
        if (sampled)
        {
            gate.offer(input.sample);
        }
        TrikletFlightMode mode;
        if (trikletTakeFlightMode(mode))
        {
            armedReader.heard(mode, fcLink.variant() == FcVariant::Inav);
        }

        const uint32_t now = millis();
        presence.observe(trikletFcFrames(), now);
        if (presence.silent(now))
        {
            fcLink.fcAbsent();
        }
        const TrikletPassFacts facts = trikletPassFacts(hostMode.get());
        passMode = facts.mode;
        fcLink.setRxMapWanted(rxMapWanted.get());
        bridgePass(now, {facts.mode, bridge, facts.quiet, input.identifyOpen});
    }
}

BridgeMode bridgeHostAfterControls(uint32_t now)
{
    fcForLoop.set(identifiedFc());
    RxMap map;
    rxMapForLoop.set(fcLink.rxMap(map) ? map : kTrikletNoRxMap);
    armedReader.update(now);
    if (passMode == BridgeMode::Setup)
    {
        trikletSetupOpen();
    }
    return passMode;
}

bool bridgeHostBeforeOsd(uint32_t now, OsdElements &shown)
{
    SetupOutcome o;
    if (setupOutcomes.receive(o, 0))
    {
        feedback.outcome(o, now);
    }
    return feedback.show(gestureProgress.get(), now, shown);
}

void bridgeHostServe(uint32_t now)
{
    trikletSetupPublish(now);
    trikletWebUpdate();
}

static bool initialize()
{
    if (OPT_HAS_VTX_SPI)
    {
        return false;
    }
    identityBegin();
    storeWritesAllow(false);
    (void)settings.load();
    edits.reset(settings.saved().bridge);
    inbox.begin();
    configInbox.begin();
    configInbox.sendNewest(settings.saved().bridge);
    setupOutcomes.begin();
    fcStageBegin(fcLink, settings.saved().bridge.osdSend);
    trikletMspBegin(wakeLoop);
    trikletCameraPrepare(settings.runtime());
    trikletSetupPrepare(settings);
    registerButtonFunction(ACTION_TRIKLET_SETUP, []() { pressWanted.set(true); });
    entry.begin(millis());
    windowOpenNow.set(entry.windowOpen());
    active.set(true);
    return true;
}

static int start()
{
    if (!rtosStartTask(trikletLoop, "triklet", kTaskStackBytes, nullptr, kTaskPriority, kTaskCore))
    {
        taskFailed.set(true);
        trikletLuaRetitle();
        return DURATION_NEVER;
    }
    return kPumpPeriodMs;
}

static int event()
{
    if (connectionState == wifiUpdate || connectionState == serialUpdate || InBindingMode)
    {
        entry.close();
        windowOpenNow.set(false);
        rxMapWanted.set(false);
    }
    if (connectionState == serialUpdate)
    {
        (void)stopper.stop(kSerialStopBoundMs);
        return DURATION_NEVER;
    }
    if (connectionState == wifiUpdate && hostMode.get() != TrikletHostMode::WifiMode)
    {
        edits.reset(settings.saved().bridge);
    }
    hostMode.set(trikletHostModeNext(hostMode.get(), connectionState == wifiUpdate, InBindingMode));
    wakeLoop();
    return DURATION_IGNORE;
}

static void sampleChannels(uint32_t now)
{
    ControlSample sample;
    sample.valid = connectionState == connected && connectionHasModelMatch && teamraceHasModelMatch &&
                   trikletChannelsFresh(now, LastValidPacket) && OtaIsChannelDataComplete(ChannelData);
    if (sample.valid)
    {
        sample.count = trikletCopyChannels(ChannelData, CRSF_NUM_CHANNELS, sample.values);
    }
    publisher.publish(sample);
    (void)publisher.take(sample);
    identify.update(sample, now);
    entry.sample(sample, rxMapForLoop.get(), now);
    inbox.sendNewest({sample, identify.active()});
    wakeLoop();
}

static bool armedOnLoop(uint32_t now)
{
    return trikletArmedOnLoop(fcForLoop.get(), isArmed, now);
}

TrikletSaveReply trikletSaveCommand(TrikletStep step, uint32_t now)
{
    if (hostMode.get() == TrikletHostMode::WifiMode)
    {
        return {TrikletStep::Idle, ""};
    }
    TrikletSaveFacts facts = {};
    if (step == TrikletStep::Click || step == TrikletStep::Confirmed)
    {
        static char item[TrikletStagedEdits::kItemChars + 1];
        edits.firstPending(item, sizeof item);
        facts.pending = edits.pendingCount();
        facts.firstItem = item;
        facts.armed = armedOnLoop(now);
        facts.verdict = settings.check(edits.compose());
    }
    return save.onCommand(step, facts, now);
}

bool trikletSavePending()
{
    return hostMode.get() != TrikletHostMode::WifiMode && save.confirmed() && save.due(millis());
}

void trikletSaveInWindow()
{
    const uint32_t now = millis();
    if (hostMode.get() == TrikletHostMode::WifiMode)
    {
        return;
    }
    if (!save.mayWrite(armedOnLoop(now), connectionState == disconnected, hwTimer::running, now))
    {
        return;
    }
    const BridgeConfig next = edits.compose();
    storeWritesAllow(true);
    const CommitResult result = settings.commit(next);
    storeWritesAllow(false);
    save.finished(result, next.cameraFunction == cameraFunctionGated());
    if (result.ok())
    {
        edits.reset(settings.saved().bridge);
        configInbox.sendNewest(settings.saved().bridge);
        wakeLoop();
    }
}

static ArmedReading armedReadingOnLoop(bool fcIdentified, uint32_t now)
{
    if (isArmed || (fcIdentified && armedOnLoop(now)))
    {
        return ArmedReading::Armed;
    }
    return fcIdentified ? ArmedReading::Disarmed : ArmedReading::Unknown;
}

static void setupWindowUpdate(uint32_t now)
{
    if (!entry.windowOpen())
    {
        return;
    }
    if (pressWanted.get())
    {
        pressWanted.set(false);
        entry.press(now);
    }
    const TrikletFc fc = fcForLoop.get();
    const bool fcIdentified = fc != TrikletFc::None;
    if (entry.update(now, armedReadingOnLoop(fcIdentified, now), fcIdentified))
    {
        setWifiUpdateMode();
    }
    if (!entry.windowOpen())
    {
        windowOpenNow.set(false);
        rxMapWanted.set(false);
        devicesTriggerEvent(EVENT_TRIKLET_WINDOW_CLOSED);
        return;
    }
    rxMapWanted.set(fcIdentified && !trikletArmedOnLoop(fc, isArmed, now));
}

static void setupFeedbackPublish()
{
    SetupOutcome o;
    if (entry.takeOutcome(o))
    {
        setupOutcomes.sendNewest(o);
        wakeLoop();
    }
    gestureProgress.set(entry.windowOpen() ? entry.progress() : 0);
}

static int timeout()
{
    const uint32_t now = millis();
    if (save.confirmed())
    {
        save.expire(armedOnLoop(now), now);
    }
    trikletMspPump(now);
    if (now - lastSampleMs >= kSamplePeriodMs)
    {
        lastSampleMs = now;
        sampleChannels(now);
    }
    setupWindowUpdate(now);
    setupFeedbackPublish();
    return kPumpPeriodMs;
}

device_t Triklet_device = {
    .initialize = initialize,
    .start = start,
    .event = event,
    .timeout = timeout,
    .subscribe = EVENT_CONNECTION_CHANGED | EVENT_ENTER_BIND_MODE | EVENT_EXIT_BIND_MODE,
};

#endif
