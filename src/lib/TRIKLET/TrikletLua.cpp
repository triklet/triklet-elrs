#if defined(USE_TRIKLET)

#include "RXEndpoint.h"

#include <Arduino.h>

#include "TrikletLoop.h"
#include "TrikletLuaFolder.h"

namespace
{
class LoopState final : public TrikletLuaState
{
public:
    bool active() override { return trikletActive(); }
    bool taskFailed() override { return trikletTaskFailed(); }
    uint32_t fcWord() override { return trikletFcSeenWord(); }
    uint8_t linkAux() override { return trikletLinkAux(); }
    TrikletStagedEdits &staged() override { return trikletStaged(); }
    TrikletIdentify &identify() override { return trikletIdentify(); }
    TrikletSaveReply saveCommand(TrikletStep step, uint32_t now) override { return trikletSaveCommand(step, now); }
    uint32_t now() override { return millis(); }
};

LoopState loopState;
TrikletLuaFolder folder(loopState);
} // namespace

void trikletLuaRetitle()
{
    folder.retitle();
}

void trikletLuaFcRefresh()
{
    folder.fcRefresh();
}

void trikletLuaChannelsRefresh()
{
    folder.refreshChannels();
}

void RXEndpoint::registerTrikletParameters()
{
    class EndpointHost : public TrikletLuaHost
    {
    public:
        explicit EndpointHost(RXEndpoint *endpoint) : endpoint_(endpoint) {}

        bool add(void *param, const parameterHandlerCallback &callback, uint8_t parent) override
        {
            return endpoint_->registerParameter(param, callback, parent);
        }

        void respond(commandParameter *cmd, commandStep_e step, const char *text) override
        {
            endpoint_->sendCommandResponse(cmd, step, text);
        }

    private:
        RXEndpoint *endpoint_;
    };
    static EndpointHost host(this);
    folder.registerParameters(host);
}

#endif
