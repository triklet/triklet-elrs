#pragma once

#include <stddef.h>
#include <stdint.h>

#include "ConfigDocument.h"
#include "ControlCatalogue.h"

class TrikletStagedEdits
{
public:
    static const uint8_t kItemChars = 10;

    void reset(const BridgeConfig &saved);

    bool stageKind(ControlAction action, ControlKind kind);
    bool stageAux(ControlAction action, uint8_t aux, uint8_t carried);
    void stageBridge(bool on) { bridge_ = on; }
    void stageOsd(bool on) { osd_ = on; }

    ControlKind kind(ControlAction action) const { return staged_[(uint8_t)action].kind; }
    uint8_t aux(ControlAction action) const { return staged_[(uint8_t)action].aux; }
    uint8_t savedAux(ControlAction action) const { return controlOf(saved_, action).aux; }
    bool bridge() const { return bridge_; }
    bool osd() const { return osd_; }

    uint8_t pendingCount() const;

    void firstPending(char *out, size_t cap) const;

    BridgeConfig compose() const;

private:
    struct Action
    {
        ControlKind kind;
        uint8_t aux;
    };

    BridgeConfig saved_;
    Action staged_[kControlActions] = {};
    bool bridge_ = true;
    bool osd_ = true;
};
