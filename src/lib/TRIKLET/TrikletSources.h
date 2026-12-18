#pragma once

#include <stdint.h>

#include "ArmedReading.h"
#include "ControlSample.h"
#include "FcSources.h"
#include "TrikletFcFrames.h"

class TrikletGate : public ControlInput
{
public:
    void offer(const ControlSample &s);

    bool takeSample(ControlSample &out) override;
    bool qualified() const override { return pending_.valid; }

private:
    ControlSample pending_ = {};
    bool havePending_ = false;
};

class TrikletArmedReader : public ArmedAuthority
{
public:
    void heard(const TrikletFlightMode &f, bool inav);

    void update(uint32_t now);

    void requestArmedReading(uint32_t deadline) override;
    void retireArmedReading() override;
    bool takeArmedReading(ArmedReading &out) override;

private:
    void resolve(ArmedReading r);

    bool open_ = false;
    bool ready_ = false;
    uint32_t deadline_ = 0;
    ArmedReading result_ = ArmedReading::Armed;
};

class TrikletPresence
{
public:
    static const uint32_t kSilentMs = 1000;

    void observe(uint32_t frames, uint32_t now);

    bool silent(uint32_t now) const { return now - heardAt_ > kSilentMs; }

    bool heard() const { return frames_ != 0; }

    bool present(uint32_t now) const { return heard() && !silent(now); }

private:
    uint32_t frames_ = 0;
    uint32_t heardAt_ = 0;
};
