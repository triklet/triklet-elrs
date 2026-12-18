#pragma once

#include <stdint.h>

#include "ConfigDocument.h"
#include "ConfigRuntime.h"
#include "LoadResult.h"

class TrikletSettings
{
public:
    LoadResult load();

    CommitResult commit(const BridgeConfig &next);

    Verdict check(const BridgeConfig &next) const;

    const ConfigDocument &saved() const { return runtime_.document(); }
    const PairSet &pairs() const { return runtime_.pairs(); }
    uint32_t generation() const { return runtime_.configGeneration(); }

    ConfigRuntime &runtime() { return runtime_; }

private:
    ConfigRuntime runtime_;
};
