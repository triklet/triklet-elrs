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
#include "SetupFeedback.h"
#include "Store.h"
#include "TrikletCamera.h"
#include "TrikletChannels.h"
#include "TrikletFcSeen.h"
#include "TrikletHostMode.h"
#include "TrikletLoop.h"
#include "TrikletMsp.h"
#include "TrikletRxLoop.h"
#include "TrikletSettings.h"
#include "TrikletSetup.h"
#include "TrikletSources.h"
#include "TrikletStop.h"
#include "WifiPage.h"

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

struct TrikletInput
{
    ControlSample sample;
    bool identifyOpen;
};
static RtosQueue<TrikletInput, 1> inbox;
static RtosQueue<BridgeConfig, 1> configInbox;
static uint32_t lastSampleMs;
static RtosWake loopWake;
static RtosWord<bool> parkWanted(false);
static RtosWord<bool> loopParked(false);
static RtosWord<uint32_t> fcSeenWord(0);

uint32_t trikletFcSeenWord()
{
    return fcSeenWord.get();
}

static_assert(kTrikletMaxAux == CRSF_NUM_CHANNELS - ControlSample::kFirstAuxIndex, "the last AUX is the last channel");

static RtosQueue<SetupOutcome, 1> setupOutcomes;

extern void setWifiUpdateMode();

static MspClient msp(kMspDeadlineMs);
static TrikletGate gate;
static TrikletArmedReader armedReader;
static TrikletPresence presence;
static FcLink fcLink(msp, kSamplePeriodMs, kFcFloors, gate, armedReader);
static TrikletFcSeen fcSeen;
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

static void enterWifi()
{
    setWifiUpdateMode();
}

static void windowClosed()
{
    devicesTriggerEvent(EVENT_TRIKLET_WINDOW_CLOSED);
}

static CommitResult commitSettings(const BridgeConfig &next)
{
    storeWritesAllow(true);
    const CommitResult result = settings.commit(next);
    storeWritesAllow(false);
    return result;
}

static void configSaved(const BridgeConfig &cfg)
{
    configInbox.sendNewest(cfg);
    wakeLoop();
}

static void publishOutcome(const SetupOutcome &o)
{
    setupOutcomes.sendNewest(o);
    wakeLoop();
}

static const TrikletRxActs rxActs = {trikletArmedOnLoop, enterWifi, windowClosed,
                                     commitSettings, configSaved, publishOutcome};
static TrikletRxLoop rxLoop(settings, edits, rxActs);

static TrikletRxFacts rxFacts()
{
    return {connectionState == wifiUpdate, connectionState == serialUpdate, InBindingMode,
            connectionState == disconnected, hwTimer::running, cameraFunctionGated()};
}

TrikletIdentify &trikletIdentify()
{
    return rxLoop.identify();
}

uint8_t trikletLinkAux()
{
    return rxLoop.carriedAux();
}

bool trikletSetupWindowOpen()
{
    return rxLoop.windowOpen();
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
    const bool stopped = stopper.stop(kUploadStopBoundMs) == TrikletStopResult::Stopped;
    wifiPageClose();
    return stopped;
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
        const TrikletPassFacts facts = trikletPassFacts(rxLoop.hostMode());
        passMode = facts.mode;
        fcLink.setRxMapWanted(rxLoop.rxMapWanted());
        bridgePass(now, {facts.mode, bridge, facts.quiet, input.identifyOpen});
    }
}

BridgeMode bridgeHostAfterControls(uint32_t now)
{
    rxLoop.setFc(identifiedFc());
    fcSeen.update(fcLink.facts(now));
    fcSeenWord.set(trikletFcWord(fcSeen.facts()));
    RxMap map;
    rxLoop.setRxMap(fcLink.rxMap(map) ? map : kTrikletNoRxMap);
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
    return feedback.show(rxLoop.gestureProgress(), now, shown);
}

void bridgeHostServe(uint32_t now)
{
    trikletSetupPublish(now, fcSeen.facts());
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
    registerButtonFunction(ACTION_TRIKLET_SETUP, []() { rxLoop.press(); });
    rxLoop.begin(millis());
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
    const TrikletRxFacts facts = rxFacts();
    rxLoop.hostEvent(facts, millis());
    if (facts.serialUpdate)
    {
        (void)stopper.stop(kSerialStopBoundMs);
        return DURATION_NEVER;
    }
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
    rxLoop.sample(sample, trikletCarriedAux(OtaIsFullRes, OtaSwitchModeCurrent), now);
    inbox.sendNewest({sample, rxLoop.identify().active()});
    wakeLoop();
}

TrikletSaveReply trikletSaveCommand(TrikletStep step, uint32_t now)
{
    return rxLoop.saveCommand(step, isArmed, now);
}

bool trikletSavePending()
{
    return rxLoop.savePending(isArmed, millis());
}

void trikletSaveInWindow()
{
    rxLoop.saveInWindow(rxFacts(), isArmed, millis());
}

static int timeout()
{
    const uint32_t now = millis();
    rxLoop.expireSave(isArmed, now);
    trikletMspPump(now);
    if (now - lastSampleMs >= kSamplePeriodMs)
    {
        lastSampleMs = now;
        sampleChannels(now);
    }
    rxLoop.windowUpdate(isArmed, now);
    rxLoop.feedbackPublish();
    trikletLuaFcRefresh();
    trikletLuaChannelsRefresh();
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
