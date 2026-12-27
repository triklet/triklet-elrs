#if defined(USE_TRIKLET) || defined(UNIT_TEST)

#include "TrikletStagedEdits.h"

#include <stdio.h>

#include "ChannelIdentify.h"
#include "ConfigValidate.h"
#include "TrikletChannels.h"

const uint8_t TrikletStagedEdits::kItemChars;

static_assert(kTrikletMaxAux <= ChannelIdentify::kMaxAux, "Identify watches every channel the folder offers");

void TrikletStagedEdits::reset(const BridgeConfig &saved)
{
    saved_ = saved;
    for (uint8_t i = 0; i < kControlActions; i++)
    {
        const ControlConfig &c = controlOf(saved_, (ControlAction)i);
        staged_[i].kind = c.kind;
        staged_[i].aux = c.aux;
    }
    bridge_ = saved.cameraFunction;
    osd_ = saved.osdSend;
}

bool TrikletStagedEdits::stageKind(ControlAction action, ControlKind kind)
{
    if (!kindPermittedFor(kind, action))
    {
        return false;
    }
    staged_[(uint8_t)action].kind = kind;
    return true;
}

bool TrikletStagedEdits::stageAux(ControlAction action, uint8_t aux, uint8_t carried)
{
    if (!ConfigValidate::auxAllowed(aux, savedAux(action), carried))
    {
        return false;
    }
    staged_[(uint8_t)action].aux = aux;
    return true;
}

uint8_t TrikletStagedEdits::pendingCount() const
{
    uint8_t n = 0;
    for (uint8_t i = 0; i < kControlActions; i++)
    {
        const ControlConfig &c = controlOf(saved_, (ControlAction)i);
        n += staged_[i].aux != c.aux ? 1 : 0;
        n += staged_[i].kind != c.kind ? 1 : 0;
    }
    n += bridge_ != saved_.cameraFunction ? 1 : 0;
    n += osd_ != saved_.osdSend ? 1 : 0;
    return n;
}

static const char *actionShort(ControlAction a)
{
    switch (a)
    {
    case ControlAction::Mode:
        return "Mode";
    case ControlAction::SwitchCamera:
        return "Cam";
    case ControlAction::Record:
        break;
    }
    return "Rec";
}

static const char *kindShort(ControlKind k)
{
    switch (k)
    {
    case ControlKind::Switch:
        return "Switch";
    case ControlKind::Selector:
        return "Sel";
    case ControlKind::Trigger:
        break;
    }
    return "Trig";
}

void TrikletStagedEdits::firstPending(char *out, size_t cap) const
{
    if (cap == 0)
    {
        return;
    }
    out[0] = 0;
    for (uint8_t i = 0; i < kControlActions; i++)
    {
        const ControlAction a = (ControlAction)i;
        const ControlConfig &c = controlOf(saved_, a);
        if (staged_[i].aux != c.aux)
        {
            if (staged_[i].aux == 0)
            {
                snprintf(out, cap, "%s Off", actionShort(a));
            }
            else
            {
                snprintf(out, cap, "%s AUX%u", actionShort(a), (unsigned)staged_[i].aux);
            }
            return;
        }
        if (staged_[i].kind != c.kind)
        {
            snprintf(out, cap, "%s %s", actionShort(a), kindShort(staged_[i].kind));
            return;
        }
    }
    if (bridge_ != saved_.cameraFunction)
    {
        snprintf(out, cap, "Bridge %s", bridge_ ? "On" : "Off");
    }
    else if (osd_ != saved_.osdSend)
    {
        snprintf(out, cap, "OSD %s", osd_ ? "On" : "Off");
    }
}

BridgeConfig TrikletStagedEdits::compose() const
{
    BridgeConfig b = saved_;
    for (uint8_t i = 0; i < kControlActions; i++)
    {
        ControlConfig &c = controlOf(b, (ControlAction)i);
        if (staged_[i].kind != c.kind && staged_[i].kind == ControlKind::Selector)
        {
            fillSelectorBoundaries(c, b.enabledModes);
        }
        c.kind = staged_[i].kind;
        c.aux = staged_[i].aux;
    }
    b.cameraFunction = bridge_;
    b.osdSend = osd_;
    return b;
}

#endif
