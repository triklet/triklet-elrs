#if defined(USE_TRIKLET) || defined(UNIT_TEST)

#include "TrikletLuaFolder.h"

const char TrikletLuaFolder::kTitle[] = "triklet setup";
const char TrikletLuaFolder::kNotRunning[] = "triklet not running";
const char TrikletLuaFolder::kOffOn[] = "Off;On";

static_assert((int)TrikletStep::Idle == lcsIdle && (int)TrikletStep::Click == lcsClick &&
                  (int)TrikletStep::Executing == lcsExecuting && (int)TrikletStep::AskConfirm == lcsAskConfirm &&
                  (int)TrikletStep::Confirmed == lcsConfirmed && (int)TrikletStep::Cancel == lcsCancel &&
                  (int)TrikletStep::Query == lcsQuery,
              "TrikletStep numbers its steps as commandStep_e does");

void TrikletLuaFolder::retitle()
{
    folder_.common.name = state_.taskFailed() ? kNotRunning : kTitle;
}

void TrikletLuaFolder::fcRefresh()
{
    const uint32_t word = state_.fcWord();
    if (word != fcTextWord_)
    {
        fcTextWord_ = word;
        trikletFcText(word, fcText_, sizeof fcText_);
    }
}

void TrikletLuaFolder::refreshChannels()
{
    const uint8_t carried = state_.linkAux();
    const TrikletStagedEdits &edits = state_.staged();
    for (uint8_t i = 0; i < kControlActions; i++)
    {
        const ControlAction a = actions_[i].action;
        const uint8_t shown = edits.aux(a) > edits.savedAux(a) ? edits.aux(a) : edits.savedAux(a);
        trikletChannelOptions(channelOptions_[i], sizeof channelOptions_[i], carried, shown);
    }
}

static uint8_t kindIndex(ControlAction action, ControlKind kind)
{
    const ControlActionRow *row = controlRow(action);
    for (uint8_t i = 0; i < row->kindCount; i++)
    {
        if (row->kinds[i] == kind)
        {
            return i;
        }
    }
    return 0;
}

void TrikletLuaFolder::refreshValues()
{
    const TrikletStagedEdits &edits = state_.staged();
    bridge_.value = edits.bridge() ? 1 : 0;
    osd_.value = edits.osd() ? 1 : 0;
    refreshChannels();
    for (LuaAction &a : actions_)
    {
        a.type.value = kindIndex(a.action, edits.kind(a.action));
        a.channel.value = edits.aux(a.action);
    }
}

void TrikletLuaFolder::reply(propertiesCommon *item, const TrikletSaveReply &r)
{
    host_->respond((commandParameter *)item, (commandStep_e)r.step, r.text);
}

void TrikletLuaFolder::registerParameters(TrikletLuaHost &host)
{
    if (!state_.active())
    {
        return;
    }
    if (!host.add(&folder_, nullptr, 0))
    {
        return;
    }
    host_ = &host;
    const uint8_t folder = folder_.common.id;
    fcRefresh();
    host.add(&fc_, nullptr, folder);
    host.add(&bridge_, [this](propertiesCommon *, int32_t arg) {
        state_.staged().stageBridge(arg == 1);
        refreshValues(); }, folder);
    host.add(&osd_, [this](propertiesCommon *, int32_t arg) {
        state_.staged().stageOsd(arg == 1);
        refreshValues(); }, folder);
    for (LuaAction &a : actions_)
    {
        LuaAction *action = &a;
        host.add(&a.type, [this, action](propertiesCommon *, int32_t arg) {
            const ControlActionRow *row = controlRow(action->action);
            if (arg >= 0 && arg < row->kindCount)
            {
                (void)state_.staged().stageKind(action->action, row->kinds[arg]);
            }
            refreshValues(); }, folder);
        host.add(&a.channel, [this, action](propertiesCommon *, int32_t arg) {
            if (arg >= 0)
            {
                (void)state_.staged().stageAux(action->action, (uint8_t)arg, state_.linkAux());
            }
            refreshValues(); }, folder);
        host.add(&a.identify, [this, action](propertiesCommon *item, int32_t arg) {
            reply(item, state_.identify().onCommand(action->action, (TrikletStep)arg, state_.now())); }, folder);
    }
    host.add(&save_, [this](propertiesCommon *item, int32_t arg) {
        const TrikletSaveReply r = state_.saveCommand((TrikletStep)arg, state_.now());
        refreshValues();
        reply(item, r); }, folder);
    refreshValues();
}

#endif
