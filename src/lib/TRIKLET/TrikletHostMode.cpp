#if defined(USE_TRIKLET) || defined(UNIT_TEST)

#include "TrikletHostMode.h"

TrikletHostMode trikletHostModeNext(TrikletHostMode last, bool wifi, bool binding)
{
    if (last == TrikletHostMode::WifiMode || wifi)
    {
        return TrikletHostMode::WifiMode;
    }
    return binding ? TrikletHostMode::Bind : TrikletHostMode::Run;
}

TrikletPassFacts trikletPassFacts(TrikletHostMode mode)
{
    TrikletPassFacts f;
    f.mode = mode == TrikletHostMode::WifiMode ? BridgeMode::Setup : BridgeMode::Run;
    f.quiet = mode == TrikletHostMode::Bind;
    return f;
}

#endif
