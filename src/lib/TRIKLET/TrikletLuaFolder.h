#pragma once

#include <stdint.h>

#include "CRSFParameters.h"
#include "TrikletChannels.h"
#include "TrikletFcSeen.h"
#include "TrikletIdentify.h"
#include "TrikletSave.h"
#include "TrikletStagedEdits.h"

class TrikletLuaHost
{
public:
    virtual bool add(void *param, const parameterHandlerCallback &callback, uint8_t parent) = 0;
    virtual void respond(commandParameter *cmd, commandStep_e step, const char *text) = 0;

protected:
    ~TrikletLuaHost() = default;
};

class TrikletLuaState
{
public:
    virtual bool active() = 0;
    virtual bool taskFailed() = 0;
    virtual uint32_t fcWord() = 0;
    virtual uint8_t linkAux() = 0;
    virtual TrikletStagedEdits &staged() = 0;
    virtual TrikletIdentify &identify() = 0;
    virtual TrikletSaveReply saveCommand(TrikletStep step, uint32_t now) = 0;
    virtual uint32_t now() = 0;

protected:
    ~TrikletLuaState() = default;
};

class TrikletLuaFolder
{
public:
    static const char kTitle[];
    static const char kNotRunning[];
    static const char kOffOn[];

    explicit constexpr TrikletLuaFolder(TrikletLuaState &state)
        : state_(state),
          folder_{{kTitle, CRSF_FOLDER}, nullptr},
          fc_{{"FC", CRSF_INFO}, fcText_},
          bridge_{{"Bridge", CRSF_TEXT_SELECTION}, 1, kOffOn, STR_EMPTYSPACE},
          osd_{{"OSD", CRSF_TEXT_SELECTION}, 1, kOffOn, STR_EMPTYSPACE},
          actions_{
              {ControlAction::Record,
               {{"Rec type", CRSF_TEXT_SELECTION}, 0, "Trigger;Switch", STR_EMPTYSPACE},
               {{"Rec channel", CRSF_TEXT_SELECTION}, 0, channelOptions_[0], STR_EMPTYSPACE},
               {{"Rec identify", CRSF_COMMAND}, lcsIdle, STR_EMPTYSPACE}},
              {ControlAction::Mode,
               {{"Mode type", CRSF_TEXT_SELECTION}, 0, "Trigger;Selector", STR_EMPTYSPACE},
               {{"Mode channel", CRSF_TEXT_SELECTION}, 0, channelOptions_[1], STR_EMPTYSPACE},
               {{"Mode identify", CRSF_COMMAND}, lcsIdle, STR_EMPTYSPACE}},
              {ControlAction::SwitchCamera,
               {{"Cam type", CRSF_TEXT_SELECTION}, 0, "Trigger", STR_EMPTYSPACE},
               {{"Cam channel", CRSF_TEXT_SELECTION}, 0, channelOptions_[2], STR_EMPTYSPACE},
               {{"Cam identify", CRSF_COMMAND}, lcsIdle, STR_EMPTYSPACE}},
          },
          save_{{"Save", CRSF_COMMAND}, lcsIdle, STR_EMPTYSPACE}
    {
    }

    void registerParameters(TrikletLuaHost &host);

    void retitle();
    void fcRefresh();
    void refreshChannels();

private:
    struct LuaAction
    {
        ControlAction action;
        selectionParameter type;
        selectionParameter channel;
        commandParameter identify;
    };

    void refreshValues();
    void reply(propertiesCommon *item, const TrikletSaveReply &r);

    TrikletLuaState &state_;
    TrikletLuaHost *host_ = nullptr;

    folderParameter folder_;
    char fcText_[kTrikletFcTextChars + 1] = {};
    uint32_t fcTextWord_ = UINT32_MAX;
    stringParameter fc_;
    selectionParameter bridge_;
    selectionParameter osd_;
    char channelOptions_[kControlActions][kTrikletChannelOptionsChars] = {};
    LuaAction actions_[kControlActions];
    commandParameter save_;
};
