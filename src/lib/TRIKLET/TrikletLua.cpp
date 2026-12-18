#if defined(USE_TRIKLET)

#include "RXEndpoint.h"

#include <Arduino.h>

#include "TrikletLoop.h"

static const char kTitle[] = "triklet setup";
static const char kNotRunning[] = "triklet not running";

static folderParameter luaTriklet = {
    {kTitle, CRSF_FOLDER},
};

void trikletLuaRetitle()
{
    luaTriklet.common.name = trikletTaskFailed() ? kNotRunning : kTitle;
}

static const char kOffOn[] = "Off;On";

static selectionParameter luaBridge = {
    {"Bridge", CRSF_TEXT_SELECTION},
    1,
    kOffOn,
    STR_EMPTYSPACE,
};

static selectionParameter luaOsd = {
    {"OSD", CRSF_TEXT_SELECTION},
    1,
    kOffOn,
    STR_EMPTYSPACE,
};

static const char kChannels[] = "Off;AUX1;AUX2;AUX3;AUX4;AUX5;AUX6;AUX7;AUX8;AUX9;AUX10;AUX11;AUX12";

struct LuaAction
{
    ControlAction action;
    selectionParameter type;
    selectionParameter channel;
    commandParameter identify;
};

static LuaAction luaActions[kControlActions] = {
    {ControlAction::Record,
     {{"Rec type", CRSF_TEXT_SELECTION}, 0, "Trigger;Switch", STR_EMPTYSPACE},
     {{"Rec channel", CRSF_TEXT_SELECTION}, 0, kChannels, STR_EMPTYSPACE},
     {{"Rec identify", CRSF_COMMAND}, lcsIdle, STR_EMPTYSPACE}},
    {ControlAction::Mode,
     {{"Mode type", CRSF_TEXT_SELECTION}, 0, "Trigger;Selector", STR_EMPTYSPACE},
     {{"Mode channel", CRSF_TEXT_SELECTION}, 0, kChannels, STR_EMPTYSPACE},
     {{"Mode identify", CRSF_COMMAND}, lcsIdle, STR_EMPTYSPACE}},
    {ControlAction::SwitchCamera,
     {{"Cam type", CRSF_TEXT_SELECTION}, 0, "Trigger", STR_EMPTYSPACE},
     {{"Cam channel", CRSF_TEXT_SELECTION}, 0, kChannels, STR_EMPTYSPACE},
     {{"Cam identify", CRSF_COMMAND}, lcsIdle, STR_EMPTYSPACE}},
};

static_assert((int)TrikletStep::Idle == lcsIdle && (int)TrikletStep::Click == lcsClick &&
                  (int)TrikletStep::Executing == lcsExecuting && (int)TrikletStep::AskConfirm == lcsAskConfirm &&
                  (int)TrikletStep::Confirmed == lcsConfirmed && (int)TrikletStep::Cancel == lcsCancel &&
                  (int)TrikletStep::Query == lcsQuery,
              "TrikletStep numbers its steps as commandStep_e does");

static commandParameter luaSave = {
    {"Save", CRSF_COMMAND},
    lcsIdle,
    STR_EMPTYSPACE,
};

static uint8_t kindIndex(const LuaAction &a, ControlKind kind)
{
    const ControlActionRow *row = controlRow(a.action);
    for (uint8_t i = 0; i < row->kindCount; i++)
    {
        if (row->kinds[i] == kind)
        {
            return i;
        }
    }
    return 0;
}

static void refreshValues()
{
    const TrikletStagedEdits &edits = trikletStaged();
    luaBridge.value = edits.bridge() ? 1 : 0;
    luaOsd.value = edits.osd() ? 1 : 0;
    for (LuaAction &a : luaActions)
    {
        a.type.value = kindIndex(a, edits.kind(a.action));
        a.channel.value = edits.aux(a.action);
    }
}

void RXEndpoint::registerTrikletParameters()
{
    if (!trikletActive())
    {
        return;
    }
    if (!registerParameter(&luaTriklet))
    {
        return;
    }
    const uint8_t folder = luaTriklet.common.id;
    registerParameter(&luaBridge, [](propertiesCommon *, int32_t arg) {
        trikletStaged().stageBridge(arg == 1);
        refreshValues(); }, folder);
    registerParameter(&luaOsd, [](propertiesCommon *, int32_t arg) {
        trikletStaged().stageOsd(arg == 1);
        refreshValues(); }, folder);
    for (LuaAction &a : luaActions)
    {
        LuaAction *action = &a;
        registerParameter(&a.type, [action](propertiesCommon *, int32_t arg) {
            const ControlActionRow *row = controlRow(action->action);
            if (arg >= 0 && arg < row->kindCount)
            {
                (void)trikletStaged().stageKind(action->action, row->kinds[arg]);
            }
            refreshValues(); }, folder);
        registerParameter(&a.channel, [action](propertiesCommon *, int32_t arg) {
            if (arg >= 0)
            {
                (void)trikletStaged().stageAux(action->action, (uint8_t)arg);
            }
            refreshValues(); }, folder);
        registerParameter(&a.identify, [this, action](propertiesCommon *item, int32_t arg) {
            const TrikletSaveReply r = trikletIdentify().onCommand(action->action, (TrikletStep)arg, millis());
            sendCommandResponse((commandParameter *)item, (commandStep_e)r.step, r.text); }, folder);
    }
    registerParameter(&luaSave, [this](propertiesCommon *item, int32_t arg) {
        const TrikletSaveReply r = trikletSaveCommand((TrikletStep)arg, millis());
        refreshValues();
        sendCommandResponse((commandParameter *)item, (commandStep_e)r.step, r.text); }, folder);
    refreshValues();
}

#endif
