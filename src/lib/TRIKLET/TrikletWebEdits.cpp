#if defined(USE_TRIKLET) || defined(UNIT_TEST)

#include "TrikletWebEdits.h"

#include <string.h>

#include "TrikletStagedEdits.h"

void trikletWebFilter(SetupRequest &req, const BridgeConfig &saved)
{
    if (req.kind == SetupRequest::Kind::SaveControls)
    {
        for (uint8_t i = 0; i < kControlActions; i++)
        {
            ControlConfig &c = controlOf(req.controls, (ControlAction)i);
            if (c.kind == ControlKind::Selector)
            {
                fillSelectorBoundaries(c, req.controls.enabledModes);
            }
        }
    }
    else if (req.kind == SetupRequest::Kind::SaveConfig)
    {
        memcpy(req.config.setupSsid, saved.setupSsid, sizeof req.config.setupSsid);
    }
}

#endif
