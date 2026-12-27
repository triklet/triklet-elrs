#pragma once

#include <stdint.h>

#include "ControlSample.h"
#include "RtosWord.h"
#include "SamplePublisher.h"
#include "TrikletArmedNow.h"
#include "TrikletChannels.h"
#include "TrikletEntry.h"
#include "TrikletHostMode.h"
#include "TrikletIdentify.h"
#include "TrikletSave.h"
#include "TrikletSettings.h"
#include "TrikletStagedEdits.h"

struct TrikletRxFacts
{
    bool wifi;
    bool serialUpdate;
    bool binding;
    bool disconnected;
    bool timerRunning;
    bool cameraGated;
};

struct TrikletRxActs
{
    bool (*armed)(TrikletFc fc, bool elrsArmBit, uint32_t now);
    void (*enterWifi)();
    void (*windowClosed)();
    CommitResult (*commit)(const BridgeConfig &next);
    void (*configSaved)(const BridgeConfig &cfg);
    void (*outcome)(const SetupOutcome &o);
};

static_assert(sizeof(RtosWord<RxMap>) == sizeof(RtosWord<uint32_t>) &&
                  alignof(RtosWord<RxMap>) == alignof(RtosWord<uint32_t>) && sizeof(RxMap) == 4,
              "RxMap crosses as a word does");

class TrikletRxLoop
{
public:
    TrikletRxLoop(TrikletSettings &settings, TrikletStagedEdits &edits, const TrikletRxActs &acts)
        : settings_(settings), edits_(edits), acts_(acts) {}

    void begin(uint32_t now);

    void hostEvent(const TrikletRxFacts &facts, uint32_t now);

    void sample(ControlSample &sample, uint8_t carriedAux, uint32_t now);

    TrikletSaveReply saveCommand(TrikletStep step, bool elrsArmBit, uint32_t now);

    bool savePending(bool elrsArmBit, uint32_t now);

    void saveInWindow(const TrikletRxFacts &facts, bool elrsArmBit, uint32_t now);

    void expireSave(bool elrsArmBit, uint32_t now);

    void windowUpdate(bool elrsArmBit, uint32_t now);

    void feedbackPublish();

    void press() { pressWanted_.set(true); }

    void setFc(TrikletFc fc) { fcForLoop_.set(fc); }
    void setRxMap(const RxMap &map) { rxMapForLoop_.set(map); }

    TrikletHostMode hostMode() const { return hostMode_.get(); }
    bool windowOpen() const { return windowOpenNow_.get(); }
    uint8_t gestureProgress() const { return gestureProgress_.get(); }
    bool rxMapWanted() const { return rxMapWanted_.get(); }
    uint8_t carriedAux() const { return carriedAux_.get(); }

    TrikletIdentify &identify() { return identify_; }

private:
    bool armedNow(bool elrsArmBit, uint32_t now) const { return acts_.armed(fcForLoop_.get(), elrsArmBit, now); }
    ArmedReading armedReading(bool fcIdentified, bool elrsArmBit, uint32_t now) const;
    void closeWords();

    TrikletSettings &settings_;
    TrikletStagedEdits &edits_;
    const TrikletRxActs &acts_;
    TrikletEntry entry_;
    TrikletSave save_;
    TrikletIdentify identify_;
    SamplePublisher publisher_;
    char item_[TrikletStagedEdits::kItemChars + 1] = {};

    RtosWord<TrikletHostMode> hostMode_{TrikletHostMode::Run};
    RtosWord<TrikletFc> fcForLoop_{TrikletFc::None};
    RtosWord<bool> rxMapWanted_{false};
    RtosWord<RxMap> rxMapForLoop_{kTrikletNoRxMap};
    RtosWord<bool> pressWanted_{false};
    RtosWord<bool> windowOpenNow_{false};
    RtosWord<uint8_t> gestureProgress_{0};
    RtosWord<uint8_t> carriedAux_{kTrikletMaxAux};
};
