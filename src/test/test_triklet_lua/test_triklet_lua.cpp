#include <string.h>
#include <unity.h>

#include "ConfigDefaults.h"
#include "TrikletLuaFolder.h"

void setUp() {}

void tearDown() {}

struct FakeHost : TrikletLuaHost
{
    static const uint8_t kMax = 32;
    static const uint8_t kFirstId = 20;

    struct Reg
    {
        propertiesCommon *param;
        parameterHandlerCallback callback;
    };

    Reg regs[kMax] = {};
    uint8_t count = 0;
    uint8_t room = kMax;

    commandParameter *respondedCmd = nullptr;
    commandStep_e respondedStep = lcsIdle;
    const char *respondedText = nullptr;
    uint8_t responses = 0;

    bool add(void *param, const parameterHandlerCallback &callback, uint8_t parent) override
    {
        if (count >= room)
        {
            return false;
        }
        propertiesCommon *p = (propertiesCommon *)param;
        p->id = (uint8_t)(kFirstId + count);
        p->parent = parent;
        regs[count++] = {p, callback};
        return true;
    }

    void respond(commandParameter *cmd, commandStep_e step, const char *text) override
    {
        respondedCmd = cmd;
        respondedStep = step;
        respondedText = text;
        responses++;
    }

    Reg &named(const char *name)
    {
        for (uint8_t i = 0; i < count; i++)
        {
            if (strcmp(regs[i].param->name, name) == 0)
            {
                return regs[i];
            }
        }
        TEST_FAIL_MESSAGE(name);
        return regs[0];
    }

    void write(const char *name, int32_t arg)
    {
        Reg &r = named(name);
        TEST_ASSERT_TRUE((bool)r.callback);
        r.callback(r.param, arg);
    }

    selectionParameter &selection(const char *name) { return *(selectionParameter *)named(name).param; }
};

struct FakeState : TrikletLuaState
{
    bool isActive = true;
    bool failed = false;
    uint32_t word = 0;
    uint8_t aux = 12;
    uint32_t t = 1000;
    TrikletStagedEdits edits;
    TrikletIdentify ident;

    TrikletStep savedStep = TrikletStep::Idle;
    uint32_t savedAt = 0;
    uint8_t saves = 0;

    FakeState() { edits.reset(ConfigDefaults::make(PairSet()).bridge); }

    bool active() override { return isActive; }
    bool taskFailed() override { return failed; }
    uint32_t fcWord() override { return word; }
    uint8_t linkAux() override { return aux; }
    TrikletStagedEdits &staged() override { return edits; }
    TrikletIdentify &identify() override { return ident; }
    TrikletSaveReply saveCommand(TrikletStep step, uint32_t now) override
    {
        savedStep = step;
        savedAt = now;
        saves++;
        return {TrikletStep::AskConfirm, "Save 1 change?"};
    }
    uint32_t now() override { return t; }
};

struct Rig
{
    FakeState state;
    FakeHost host;
    TrikletLuaFolder folder;

    Rig()
        : folder(state) {}
};

void test_registration_order_and_parents()
{
    Rig r;
    r.folder.registerParameters(r.host);

    static const char *const kNames[] = {
        "triklet setup", "FC", "Bridge", "OSD",
        "Rec type", "Rec channel", "Rec identify",
        "Mode type", "Mode channel", "Mode identify",
        "Cam type", "Cam channel", "Cam identify",
        "Save",
    };
    static const crsf_value_type_e kTypes[] = {
        CRSF_FOLDER, CRSF_INFO, CRSF_TEXT_SELECTION, CRSF_TEXT_SELECTION,
        CRSF_TEXT_SELECTION, CRSF_TEXT_SELECTION, CRSF_COMMAND,
        CRSF_TEXT_SELECTION, CRSF_TEXT_SELECTION, CRSF_COMMAND,
        CRSF_TEXT_SELECTION, CRSF_TEXT_SELECTION, CRSF_COMMAND,
        CRSF_COMMAND,
    };
    const uint8_t n = sizeof kNames / sizeof kNames[0];
    TEST_ASSERT_EQUAL_UINT8(n, r.host.count);
    for (uint8_t i = 0; i < n; i++)
    {
        const propertiesCommon *p = r.host.regs[i].param;
        TEST_ASSERT_EQUAL_STRING(kNames[i], p->name);
        TEST_ASSERT_EQUAL_UINT8(kTypes[i], p->type);
        TEST_ASSERT_EQUAL_UINT8(FakeHost::kFirstId + i, p->id);
        TEST_ASSERT_EQUAL_UINT8(i == 0 ? 0 : FakeHost::kFirstId, p->parent);
        TEST_ASSERT_EQUAL(i >= 2, (bool)r.host.regs[i].callback);
    }

    TEST_ASSERT_EQUAL_STRING("Off;On", r.host.selection("Bridge").options);
    TEST_ASSERT_EQUAL_STRING("Off;On", r.host.selection("OSD").options);
    TEST_ASSERT_EQUAL_STRING("Trigger;Switch", r.host.selection("Rec type").options);
    TEST_ASSERT_EQUAL_STRING("Trigger;Selector", r.host.selection("Mode type").options);
    TEST_ASSERT_EQUAL_STRING("Trigger", r.host.selection("Cam type").options);
}

void test_an_inactive_device_registers_nothing()
{
    Rig r;
    r.state.isActive = false;
    r.folder.registerParameters(r.host);
    TEST_ASSERT_EQUAL_UINT8(0, r.host.count);
}

void test_no_room_for_the_folder_gives_no_children()
{
    Rig r;
    r.host.room = 0;
    r.folder.registerParameters(r.host);
    TEST_ASSERT_EQUAL_UINT8(0, r.host.count);
}

void test_the_title_says_when_the_task_failed()
{
    Rig r;
    r.folder.registerParameters(r.host);
    const propertiesCommon *folder = r.host.regs[0].param;
    r.folder.retitle();
    TEST_ASSERT_EQUAL_STRING("triklet setup", folder->name);
    r.state.failed = true;
    r.folder.retitle();
    TEST_ASSERT_EQUAL_STRING("triklet not running", folder->name);
}

void test_the_fc_text_follows_the_word_only_when_it_changes()
{
    Rig r;
    r.folder.registerParameters(r.host);
    stringParameter &fc = *(stringParameter *)r.host.named("FC").param;
    TEST_ASSERT_EQUAL_STRING("identifying", fc.value);

    char *text = (char *)fc.value;
    strcpy(text, "x");
    r.folder.fcRefresh();
    TEST_ASSERT_EQUAL_STRING("x", fc.value);

    FcLinkFacts f;
    f.state = FcState::Supported;
    f.variant = FcVariant::Inav;
    f.version = {9, 0, 1};
    r.state.word = trikletFcWord(f);
    r.folder.fcRefresh();
    TEST_ASSERT_EQUAL_STRING("INAV 9.0.1", fc.value);
}

void test_bridge_and_osd_stage_and_refresh()
{
    Rig r;
    r.folder.registerParameters(r.host);
    TEST_ASSERT_EQUAL_UINT8(1, r.host.selection("Bridge").value);
    TEST_ASSERT_EQUAL_UINT8(1, r.host.selection("OSD").value);

    r.host.write("Bridge", 0);
    TEST_ASSERT_FALSE(r.state.edits.bridge());
    TEST_ASSERT_EQUAL_UINT8(0, r.host.selection("Bridge").value);

    r.host.write("OSD", 0);
    TEST_ASSERT_FALSE(r.state.edits.osd());
    TEST_ASSERT_EQUAL_UINT8(0, r.host.selection("OSD").value);

    r.host.write("Bridge", 1);
    r.host.write("OSD", 2);
    TEST_ASSERT_TRUE(r.state.edits.bridge());
    TEST_ASSERT_FALSE(r.state.edits.osd());
    TEST_ASSERT_EQUAL_UINT8(1, r.host.selection("Bridge").value);
    TEST_ASSERT_EQUAL_UINT8(0, r.host.selection("OSD").value);
}

void test_the_type_index_maps_to_the_catalogue_kinds()
{
    Rig r;
    r.folder.registerParameters(r.host);
    r.host.write("Rec type", 1);
    TEST_ASSERT_TRUE(r.state.edits.kind(ControlAction::Record) == ControlKind::Switch);
    TEST_ASSERT_EQUAL_UINT8(1, r.host.selection("Rec type").value);

    r.host.write("Mode type", 1);
    TEST_ASSERT_TRUE(r.state.edits.kind(ControlAction::Mode) == ControlKind::Selector);
    TEST_ASSERT_EQUAL_UINT8(1, r.host.selection("Mode type").value);

    r.state.edits.stageKind(ControlAction::Record, ControlKind::Trigger);
    r.host.write("Cam type", 0);
    TEST_ASSERT_EQUAL_UINT8(0, r.host.selection("Rec type").value);
    TEST_ASSERT_TRUE(r.state.edits.kind(ControlAction::SwitchCamera) == ControlKind::Trigger);
}

void test_a_channel_stays_offered_past_the_carried_aux()
{
    Rig r;
    BridgeConfig saved = ConfigDefaults::make(PairSet()).bridge;
    saved.record.aux = 6;
    r.state.edits.reset(saved);
    r.state.aux = 4;
    r.folder.registerParameters(r.host);

    TEST_ASSERT_EQUAL_STRING("Off;AUX1;AUX2;AUX3;AUX4;AUX5!;AUX6!", r.host.selection("Rec channel").options);
    TEST_ASSERT_EQUAL_STRING("Off;AUX1;AUX2;AUX3;AUX4", r.host.selection("Mode channel").options);
    TEST_ASSERT_EQUAL_UINT8(6, r.host.selection("Rec channel").value);

    r.host.write("Mode channel", 3);
    TEST_ASSERT_EQUAL_UINT8(3, r.state.edits.aux(ControlAction::Mode));
    TEST_ASSERT_EQUAL_UINT8(3, r.host.selection("Mode channel").value);

    r.state.aux = 8;
    r.folder.refreshChannels();
    TEST_ASSERT_EQUAL_STRING("Off;AUX1;AUX2;AUX3;AUX4;AUX5;AUX6;AUX7;AUX8", r.host.selection("Cam channel").options);
}

void test_an_out_of_range_argument_is_ignored()
{
    Rig r;
    r.folder.registerParameters(r.host);
    r.host.write("Rec channel", 2);
    r.host.write("Rec type", 1);

    r.host.write("Rec type", 2);
    r.host.write("Rec type", -1);
    r.host.write("Cam type", 1);
    TEST_ASSERT_TRUE(r.state.edits.kind(ControlAction::Record) == ControlKind::Switch);
    TEST_ASSERT_TRUE(r.state.edits.kind(ControlAction::SwitchCamera) == ControlKind::Trigger);

    r.host.write("Rec channel", -1);
    TEST_ASSERT_EQUAL_UINT8(2, r.state.edits.aux(ControlAction::Record));
    r.host.write("Rec channel", 13);
    TEST_ASSERT_EQUAL_UINT8(2, r.state.edits.aux(ControlAction::Record));
    TEST_ASSERT_EQUAL_UINT8(2, r.host.selection("Rec channel").value);
}

void test_save_replies_with_its_step()
{
    Rig r;
    r.folder.registerParameters(r.host);
    r.state.t = 4321;
    r.host.write("Save", lcsClick);
    TEST_ASSERT_EQUAL_UINT8(1, r.state.saves);
    TEST_ASSERT_TRUE(r.state.savedStep == TrikletStep::Click);
    TEST_ASSERT_EQUAL_UINT32(4321, r.state.savedAt);
    TEST_ASSERT_EQUAL_UINT8(1, r.host.responses);
    TEST_ASSERT_EQUAL_PTR(r.host.named("Save").param, r.host.respondedCmd);
    TEST_ASSERT_EQUAL_UINT8(lcsAskConfirm, r.host.respondedStep);
    TEST_ASSERT_EQUAL_STRING("Save 1 change?", r.host.respondedText);
}

void test_identify_replies_for_its_action()
{
    Rig r;
    r.folder.registerParameters(r.host);
    r.host.write("Mode identify", lcsClick);
    TEST_ASSERT_EQUAL_UINT8(1, r.host.responses);
    TEST_ASSERT_EQUAL_PTR(r.host.named("Mode identify").param, r.host.respondedCmd);

    TrikletIdentify direct;
    const TrikletSaveReply want = direct.onCommand(ControlAction::Mode, TrikletStep::Click, r.state.t);
    TEST_ASSERT_EQUAL_UINT8((uint8_t)want.step, r.host.respondedStep);
    TEST_ASSERT_EQUAL_STRING(want.text, r.host.respondedText);
}

int main(int, char **)
{
    UNITY_BEGIN();
    RUN_TEST(test_registration_order_and_parents);
    RUN_TEST(test_an_inactive_device_registers_nothing);
    RUN_TEST(test_no_room_for_the_folder_gives_no_children);
    RUN_TEST(test_the_title_says_when_the_task_failed);
    RUN_TEST(test_the_fc_text_follows_the_word_only_when_it_changes);
    RUN_TEST(test_bridge_and_osd_stage_and_refresh);
    RUN_TEST(test_the_type_index_maps_to_the_catalogue_kinds);
    RUN_TEST(test_a_channel_stays_offered_past_the_carried_aux);
    RUN_TEST(test_an_out_of_range_argument_is_ignored);
    RUN_TEST(test_save_replies_with_its_step);
    RUN_TEST(test_identify_replies_for_its_action);
    return UNITY_END();
}
