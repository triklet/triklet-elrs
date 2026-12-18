#pragma once

#include <stdint.h>

#include "BridgeMode.h"

enum class TrikletHostMode : uint8_t
{
    Run,
    Bind,
    WifiMode,
};

TrikletHostMode trikletHostModeNext(TrikletHostMode last, bool wifi, bool binding);

struct TrikletPassFacts
{
    BridgeMode mode;
    bool quiet;
};

TrikletPassFacts trikletPassFacts(TrikletHostMode mode);
