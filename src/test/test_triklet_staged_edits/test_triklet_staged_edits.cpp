#include <stdio.h>
#include <string.h>
#include <unity.h>

#include "CameraMode.h"
#include "ConfigDefaults.h"
#include "ConfigValidate.h"
#include "TrikletChannels.h"
#include "TrikletStagedEdits.h"

void setUp() {}

void tearDown() {}

static const uint16_t kVideo = cameraModeBit(CameraMode::Video);
static const uint16_t kPhoto = cameraModeBit(CameraMode::Photo);
static const uint16_t kBurst = cameraModeBit(CameraMode::Burst);

static BridgeConfig defaults()
{
    return ConfigDefaults::make(PairSet()).bridge;
}

static ConfigDocument documentWith(const BridgeConfig &b)
{
    ConfigDocument d = ConfigDefaults::make(PairSet());
    d.bridge = b;
    return d;
}

static const ControlKind kKinds[] = {ControlKind::Trigger, ControlKind::Switch, ControlKind::Selector};
static const ControlAction kActions[] = {ControlAction::Record, ControlAction::Mode, ControlAction::SwitchCamera};

void test_the_default_numbers()
{
    const ControlConfig t = controlKindDefaults(ControlKind::Trigger, kVideo, 3);
    TEST_ASSERT_EQUAL_UINT16(1500, t.range.min);
    TEST_ASSERT_EQUAL_UINT16(2100, t.range.max);
    TEST_ASSERT_EQUAL_UINT8(3, t.aux);

    const ControlConfig two = controlKindDefaults(ControlKind::Selector, kVideo, 1);
    TEST_ASSERT_EQUAL_UINT16(1500, two.boundaryUs);
    TEST_ASSERT_TRUE(two.cycleLow);

    const ControlConfig twoModes = controlKindDefaults(ControlKind::Selector, kVideo | kPhoto, 1);
    TEST_ASSERT_EQUAL_UINT16(1500, twoModes.boundaryUs);

    const ControlConfig three = controlKindDefaults(ControlKind::Selector, kVideo | kPhoto | kBurst, 1);
    TEST_ASSERT_EQUAL_UINT16(1250, three.boundaryUs);
    TEST_ASSERT_EQUAL_UINT16(1750, three.boundary2Us);
}

void test_nothing_is_pending_after_a_reset()
{
    TrikletStagedEdits e;
    e.reset(defaults());
    TEST_ASSERT_EQUAL_UINT8(0, e.pendingCount());
    char item[16] = "x";
    e.firstPending(item, sizeof item);
    TEST_ASSERT_EQUAL_STRING("", item);
    TEST_ASSERT_TRUE(e.bridge());
    TEST_ASSERT_TRUE(e.osd());
}

void test_a_kind_the_action_may_not_take_is_refused()
{
    TrikletStagedEdits e;
    e.reset(defaults());
    TEST_ASSERT_FALSE(e.stageKind(ControlAction::Record, ControlKind::Selector));
    TEST_ASSERT_FALSE(e.stageKind(ControlAction::Mode, ControlKind::Switch));
    TEST_ASSERT_FALSE(e.stageKind(ControlAction::SwitchCamera, ControlKind::Switch));
    TEST_ASSERT_FALSE(e.stageKind(ControlAction::SwitchCamera, ControlKind::Selector));
    TEST_ASSERT_EQUAL_UINT8(0, e.pendingCount());
}

void test_a_channel_past_the_link_is_refused()
{
    TrikletStagedEdits e;
    e.reset(defaults());
    TEST_ASSERT_FALSE(e.stageAux(ControlAction::Record, 5, 4));
    TEST_ASSERT_EQUAL_UINT8(0, e.aux(ControlAction::Record));
    TEST_ASSERT_TRUE(e.stageAux(ControlAction::Record, 4, 4));
    TEST_ASSERT_EQUAL_UINT8(1, e.pendingCount());
}

void test_the_saved_channel_past_the_link_may_be_staged_back()
{
    BridgeConfig b = defaults();
    b.record.kind = ControlKind::Trigger;
    b.record.aux = 10;
    TrikletStagedEdits e;
    e.reset(b);
    TEST_ASSERT_EQUAL_UINT8(10, e.savedAux(ControlAction::Record));
    TEST_ASSERT_TRUE(e.stageAux(ControlAction::Record, 3, 8));
    TEST_ASSERT_FALSE(e.stageAux(ControlAction::Record, 9, 8));
    TEST_ASSERT_TRUE(e.stageAux(ControlAction::Record, 10, 8));
    TEST_ASSERT_EQUAL_UINT8(0, e.pendingCount());
}

void test_setting_a_field_back_leaves_nothing_pending()
{
    TrikletStagedEdits e;
    e.reset(defaults());
    TEST_ASSERT_TRUE(e.stageAux(ControlAction::Record, 5, kTrikletMaxAux));
    TEST_ASSERT_TRUE(e.stageKind(ControlAction::Mode, ControlKind::Selector));
    e.stageBridge(false);
    TEST_ASSERT_EQUAL_UINT8(3, e.pendingCount());

    TEST_ASSERT_TRUE(e.stageAux(ControlAction::Record, 0, kTrikletMaxAux));
    TEST_ASSERT_TRUE(e.stageKind(ControlAction::Mode, ControlKind::Trigger));
    e.stageBridge(true);
    TEST_ASSERT_EQUAL_UINT8(0, e.pendingCount());
}

void test_the_first_pending_item_follows_the_order()
{
    TrikletStagedEdits e;
    e.reset(defaults());
    char item[16];

    e.stageOsd(false);
    e.firstPending(item, sizeof item);
    TEST_ASSERT_EQUAL_STRING("OSD Off", item);

    e.stageBridge(false);
    e.firstPending(item, sizeof item);
    TEST_ASSERT_EQUAL_STRING("Bridge Off", item);

    TEST_ASSERT_TRUE(e.stageKind(ControlAction::SwitchCamera, ControlKind::Trigger));
    TEST_ASSERT_TRUE(e.stageAux(ControlAction::SwitchCamera, 12, kTrikletMaxAux));
    e.firstPending(item, sizeof item);
    TEST_ASSERT_EQUAL_STRING("Cam AUX12", item);

    TEST_ASSERT_TRUE(e.stageKind(ControlAction::Mode, ControlKind::Selector));
    e.firstPending(item, sizeof item);
    TEST_ASSERT_EQUAL_STRING("Mode Sel", item);

    TEST_ASSERT_TRUE(e.stageKind(ControlAction::Record, ControlKind::Switch));
    e.firstPending(item, sizeof item);
    TEST_ASSERT_EQUAL_STRING("Rec Switch", item);

    TEST_ASSERT_TRUE(e.stageAux(ControlAction::Record, 5, kTrikletMaxAux));
    e.firstPending(item, sizeof item);
    TEST_ASSERT_EQUAL_STRING("Rec AUX5", item);
    TEST_ASSERT_EQUAL_UINT8(6, e.pendingCount());
}

void test_a_channel_cleared_reads_off()
{
    BridgeConfig b = defaults();
    b.record.aux = 4;
    TrikletStagedEdits e;
    e.reset(b);
    TEST_ASSERT_TRUE(e.stageAux(ControlAction::Record, 0, kTrikletMaxAux));
    char item[16];
    e.firstPending(item, sizeof item);
    TEST_ASSERT_EQUAL_STRING("Rec Off", item);
}

void test_a_channel_change_keeps_the_positions()
{
    BridgeConfig b = defaults();
    b.record.aux = 2;
    b.record.range = {1200, 1600};
    TrikletStagedEdits e;
    e.reset(b);
    TEST_ASSERT_TRUE(e.stageAux(ControlAction::Record, 6, kTrikletMaxAux));
    const BridgeConfig c = e.compose();
    TEST_ASSERT_EQUAL_UINT8(6, c.record.aux);
    TEST_ASSERT_EQUAL_UINT16(1200, c.record.range.min);
    TEST_ASSERT_EQUAL_UINT16(1600, c.record.range.max);
}

void test_a_kind_change_keeps_the_positions()
{
    BridgeConfig b = defaults();
    b.record.aux = 2;
    b.record.range = {1200, 1600};
    TrikletStagedEdits e;
    e.reset(b);
    TEST_ASSERT_TRUE(e.stageKind(ControlAction::Record, ControlKind::Switch));
    const BridgeConfig c = e.compose();
    TEST_ASSERT_EQUAL((int)ControlKind::Switch, (int)c.record.kind);
    TEST_ASSERT_EQUAL_UINT8(2, c.record.aux);
    TEST_ASSERT_EQUAL_UINT16(1200, c.record.range.min);
    TEST_ASSERT_EQUAL_UINT16(1600, c.record.range.max);
}

void test_a_selector_keeps_boundaries_set_before()
{
    BridgeConfig b = defaults();
    b.enabledModes = kVideo | kPhoto | kBurst;
    b.mode.aux = 3;
    b.mode.boundaryUs = 1300;
    b.mode.boundary2Us = 1800;
    b.mode.cycleLow = false;
    TrikletStagedEdits e;
    e.reset(b);
    TEST_ASSERT_TRUE(e.stageKind(ControlAction::Mode, ControlKind::Selector));
    const BridgeConfig c = e.compose();
    TEST_ASSERT_EQUAL((int)ControlKind::Selector, (int)c.mode.kind);
    TEST_ASSERT_EQUAL_UINT16(1300, c.mode.boundaryUs);
    TEST_ASSERT_EQUAL_UINT16(1800, c.mode.boundary2Us);
    TEST_ASSERT_FALSE(c.mode.cycleLow);
}

void test_a_kind_staged_and_set_back_loses_nothing()
{
    BridgeConfig b = defaults();
    b.record.aux = 2;
    b.record.range = {1200, 1600};
    TrikletStagedEdits e;
    e.reset(b);
    TEST_ASSERT_TRUE(e.stageKind(ControlAction::Record, ControlKind::Switch));
    TEST_ASSERT_TRUE(e.stageKind(ControlAction::Record, ControlKind::Trigger));
    const BridgeConfig c = e.compose();
    TEST_ASSERT_EQUAL_UINT16(1200, c.record.range.min);
    TEST_ASSERT_EQUAL_UINT16(1600, c.record.range.max);
}

void test_a_selector_takes_its_region_count_from_the_enabled_modes()
{
    BridgeConfig b = defaults();
    b.enabledModes = kVideo | kPhoto | kBurst;
    TrikletStagedEdits e;
    e.reset(b);
    TEST_ASSERT_TRUE(e.stageKind(ControlAction::Mode, ControlKind::Selector));
    const BridgeConfig c = e.compose();
    TEST_ASSERT_EQUAL_UINT16(1250, c.mode.boundaryUs);
    TEST_ASSERT_EQUAL_UINT16(1750, c.mode.boundary2Us);
}

void test_the_flags_compose()
{
    TrikletStagedEdits e;
    e.reset(defaults());
    e.stageBridge(false);
    e.stageOsd(false);
    const BridgeConfig c = e.compose();
    TEST_ASSERT_FALSE(c.cameraFunction);
    TEST_ASSERT_FALSE(c.osdSend);
}

void test_a_reset_takes_newer_saved_flags_over_staged_ones()
{
    TrikletStagedEdits e;
    e.reset(defaults());
    e.stageBridge(false);
    TEST_ASSERT_EQUAL_UINT8(1, e.pendingCount());
    BridgeConfig page = defaults();
    page.osdSend = false;
    e.reset(page);
    TEST_ASSERT_EQUAL_UINT8(0, e.pendingCount());
    TEST_ASSERT_TRUE(e.bridge());
    TEST_ASSERT_FALSE(e.osd());
    const BridgeConfig c = e.compose();
    TEST_ASSERT_TRUE(c.cameraFunction);
    TEST_ASSERT_FALSE(c.osdSend);
}

void test_every_item_is_short()
{
    BridgeConfig b = defaults();
    b.record.aux = 1;
    b.mode.aux = 1;
    b.switchCamera.aux = 1;
    b.cameraFunction = false;
    b.osdSend = false;
    TrikletStagedEdits e;
    char item[32];
    for (ControlAction a : kActions)
    {
        e.reset(b);
        TEST_ASSERT_TRUE(e.stageAux(a, kTrikletMaxAux, kTrikletMaxAux));
        e.firstPending(item, sizeof item);
        TEST_ASSERT_TRUE(strlen(item) <= TrikletStagedEdits::kItemChars);
        for (ControlKind k : kKinds)
        {
            e.reset(b);
            if (k != ControlKind::Trigger && e.stageKind(a, k))
            {
                e.firstPending(item, sizeof item);
                TEST_ASSERT_TRUE(strlen(item) <= TrikletStagedEdits::kItemChars);
            }
        }
    }
    e.reset(b);
    e.stageBridge(true);
    e.firstPending(item, sizeof item);
    TEST_ASSERT_EQUAL_STRING("Bridge On", item);
    e.reset(defaults());
    e.stageBridge(false);
    e.firstPending(item, sizeof item);
    TEST_ASSERT_EQUAL_STRING("Bridge Off", item);
    TEST_ASSERT_TRUE(strlen(item) <= TrikletStagedEdits::kItemChars);
}

void test_every_composition_is_valid()
{
    const PairSet none;
    unsigned checked = 0;
    for (uint16_t modes = 1; modes <= (kVideo | kPhoto | kBurst); modes++)
    {
        for (ControlAction a : kActions)
        {
            for (ControlKind k : kKinds)
            {
                if (!kindPermittedFor(k, a))
                {
                    continue;
                }
                for (uint8_t aux = 0; aux <= kTrikletMaxAux; aux++)
                {
                    for (uint8_t f = 0; f <= sizeof kKinds / sizeof kKinds[0]; f++)
                    {
                        const bool raw = f == sizeof kKinds / sizeof kKinds[0];
                        const ControlKind from = raw ? controlOf(defaults(), a).kind : kKinds[f];
                        if (!kindPermittedFor(from, a))
                        {
                            continue;
                        }
                        BridgeConfig b = defaults();
                        b.enabledModes = modes;
                        if (!raw)
                        {
                            controlOf(b, a) = controlKindDefaults(from, modes, 0);
                        }
                        TrikletStagedEdits e;
                        e.reset(b);
                        TEST_ASSERT_TRUE(e.stageKind(a, k));
                        TEST_ASSERT_TRUE(e.stageAux(a, aux, kTrikletMaxAux));
                        const ConfigDocument doc = documentWith(e.compose());
                        const Verdict v = ConfigValidate::check(doc, none);
                        if (!v.ok)
                        {
                            char msg[96];
                            snprintf(msg, sizeof msg, "modes %u action %u kind %u from %u aux %u: %s %s",
                                     (unsigned)modes, (unsigned)a, (unsigned)k, (unsigned)from, (unsigned)aux,
                                     configFieldName(v.field), configReasonName(v.reason));
                            TEST_FAIL_MESSAGE(msg);
                        }
                        checked++;
                    }
                }
            }
        }
    }
    TEST_ASSERT_TRUE(checked > 0);
}

int main()
{
    UNITY_BEGIN();
    RUN_TEST(test_the_default_numbers);
    RUN_TEST(test_nothing_is_pending_after_a_reset);
    RUN_TEST(test_a_kind_the_action_may_not_take_is_refused);
    RUN_TEST(test_a_channel_past_the_link_is_refused);
    RUN_TEST(test_the_saved_channel_past_the_link_may_be_staged_back);
    RUN_TEST(test_setting_a_field_back_leaves_nothing_pending);
    RUN_TEST(test_the_first_pending_item_follows_the_order);
    RUN_TEST(test_a_channel_cleared_reads_off);
    RUN_TEST(test_a_channel_change_keeps_the_positions);
    RUN_TEST(test_a_kind_change_keeps_the_positions);
    RUN_TEST(test_a_selector_keeps_boundaries_set_before);
    RUN_TEST(test_a_kind_staged_and_set_back_loses_nothing);
    RUN_TEST(test_a_selector_takes_its_region_count_from_the_enabled_modes);
    RUN_TEST(test_the_flags_compose);
    RUN_TEST(test_a_reset_takes_newer_saved_flags_over_staged_ones);
    RUN_TEST(test_every_item_is_short);
    RUN_TEST(test_every_composition_is_valid);
    return UNITY_END();
}
