#include <string.h>
#include <unity.h>

#include "CameraMode.h"
#include "ConfigDefaults.h"
#include "ConfigValidate.h"
#include "MemoryBlobStore.h"
#include "ScriptedKeyStore.h"
#include "TrikletWebEdits.h"

void setUp() {}

void tearDown() {}

static const uint16_t kVideo = cameraModeBit(CameraMode::Video);
static const uint16_t kPhoto = cameraModeBit(CameraMode::Photo);
static const uint16_t kBurst = cameraModeBit(CameraMode::Burst);

static BridgeConfig saved()
{
    BridgeConfig b = ConfigDefaults::make(PairSet()).bridge;
    b.enabledModes = kVideo | kPhoto;
    b.record.kind = ControlKind::Trigger;
    b.record.aux = 3;
    b.mode.kind = ControlKind::Selector;
    b.mode.aux = 5;
    b.mode.boundaryUs = 1500;
    return b;
}

static SetupRequest controlsPost(const BridgeConfig &from)
{
    SetupRequest r;
    r.kind = SetupRequest::Kind::SaveControls;
    r.controls = ControlsFields::of(from);
    return r;
}

static bool valid(const BridgeConfig &b)
{
    ConfigDocument d = ConfigDefaults::make(PairSet());
    d.bridge = b;
    return ConfigValidate::check(d, PairSet()).ok;
}

void test_a_posted_kind_and_channel_land()
{
    BridgeConfig posted = saved();
    posted.record.kind = ControlKind::Switch;
    posted.record.aux = 9;
    posted.switchCamera.aux = 4;
    SetupRequest r = controlsPost(posted);
    trikletWebFilter(r, saved());
    TEST_ASSERT_EQUAL((int)ControlKind::Switch, (int)r.controls.record.kind);
    TEST_ASSERT_EQUAL_UINT8(9, r.controls.record.aux);
    TEST_ASSERT_EQUAL_UINT8(4, r.controls.switchCamera.aux);

    BridgeConfig after = saved();
    r.controls.applyTo(after);
    TEST_ASSERT_TRUE(valid(after));
}

void test_a_kind_made_a_selector_takes_the_default_boundaries()
{
    BridgeConfig s = saved();
    s.mode.kind = ControlKind::Trigger;
    s.mode.boundaryUs = 0;
    s.mode.boundary2Us = 0;
    BridgeConfig posted = s;
    posted.mode.kind = ControlKind::Selector;
    SetupRequest r = controlsPost(posted);
    trikletWebFilter(r, s);
    TEST_ASSERT_EQUAL((int)ControlKind::Selector, (int)r.controls.mode.kind);
    TEST_ASSERT_EQUAL_UINT16(1500, r.controls.mode.boundaryUs);

    BridgeConfig after = s;
    r.controls.applyTo(after);
    TEST_ASSERT_TRUE(valid(after));
}

void test_a_selector_made_a_trigger_keeps_its_posted_positions()
{
    BridgeConfig posted = saved();
    posted.mode.kind = ControlKind::Trigger;
    posted.mode.range = Range{1700, 2100};
    posted.mode.boundaryUs = 0;
    SetupRequest r = controlsPost(posted);
    trikletWebFilter(r, saved());
    TEST_ASSERT_EQUAL((int)ControlKind::Trigger, (int)r.controls.mode.kind);
    TEST_ASSERT_EQUAL_UINT8(5, r.controls.mode.aux);
    TEST_ASSERT_EQUAL_UINT16(1700, r.controls.mode.range.min);
    TEST_ASSERT_EQUAL_UINT16(2100, r.controls.mode.range.max);
    TEST_ASSERT_EQUAL_UINT16(0, r.controls.mode.boundaryUs);

    BridgeConfig after = saved();
    r.controls.applyTo(after);
    TEST_ASSERT_TRUE(valid(after));
}

void test_the_positions_and_the_modes_land()
{
    BridgeConfig posted = saved();
    posted.enabledModes = kVideo | kPhoto | kBurst;
    posted.record.range = Range{1700, 2000};
    posted.mode.boundaryUs = 1300;
    posted.mode.boundary2Us = 1800;
    SetupRequest r = controlsPost(posted);
    trikletWebFilter(r, saved());
    TEST_ASSERT_EQUAL_UINT16(kVideo | kPhoto | kBurst, r.controls.enabledModes);
    TEST_ASSERT_EQUAL_UINT16(1700, r.controls.record.range.min);
    TEST_ASSERT_EQUAL_UINT16(2000, r.controls.record.range.max);
    TEST_ASSERT_EQUAL_UINT16(1300, r.controls.mode.boundaryUs);
    TEST_ASSERT_EQUAL_UINT16(1800, r.controls.mode.boundary2Us);

    BridgeConfig after = saved();
    r.controls.applyTo(after);
    TEST_ASSERT_TRUE(valid(after));
}

void test_an_unset_selector_boundary_takes_the_default_for_the_saved_modes()
{
    BridgeConfig posted = saved();
    posted.mode.boundaryUs = 0;
    posted.mode.boundary2Us = 0;
    SetupRequest two = controlsPost(posted);
    trikletWebFilter(two, saved());
    TEST_ASSERT_EQUAL_UINT16(1500, two.controls.mode.boundaryUs);

    posted.enabledModes = kVideo | kPhoto | kBurst;
    SetupRequest three = controlsPost(posted);
    trikletWebFilter(three, saved());
    TEST_ASSERT_EQUAL_UINT16(1250, three.controls.mode.boundaryUs);
    TEST_ASSERT_EQUAL_UINT16(1750, three.controls.mode.boundary2Us);

    BridgeConfig after = saved();
    three.controls.applyTo(after);
    TEST_ASSERT_TRUE(valid(after));
}

void test_a_set_boundary_is_kept_and_only_a_selector_is_filled()
{
    BridgeConfig posted = saved();
    posted.record.boundaryUs = 0;
    SetupRequest r = controlsPost(posted);
    trikletWebFilter(r, saved());
    TEST_ASSERT_EQUAL_UINT16(0, r.controls.record.boundaryUs);
    TEST_ASSERT_EQUAL_UINT16(1500, r.controls.mode.boundaryUs);
}

void test_the_config_form_needs_send_camera_and_lazy()
{
    TrikletConfigForm f;
    TEST_ASSERT_FALSE(f.complete());
    TEST_ASSERT_FALSE(f.set(nullptr, "true"));
    TEST_ASSERT_FALSE(f.set("name", "triklet"));
    TEST_ASSERT_FALSE(f.set("lazy", "maybe"));
    TEST_ASSERT_TRUE(f.set("send", "false"));
    TEST_ASSERT_TRUE(f.set("camera", "false"));
    TEST_ASSERT_FALSE(f.complete());
    TEST_ASSERT_TRUE(f.set("lazy", "true"));
    TEST_ASSERT_TRUE(f.complete());
    SetupRequest r;
    f.into(r);
    TEST_ASSERT_EQUAL((int)SetupRequest::Kind::SaveConfig, (int)r.kind);
    TEST_ASSERT_FALSE(r.config.osdSend);
    TEST_ASSERT_FALSE(r.config.cameraFunction);
    TEST_ASSERT_TRUE(r.config.lazyStart);
}

void test_a_config_save_keeps_the_flags_and_the_saved_network()
{
    BridgeConfig s = saved();
    s.osdSend = true;
    s.cameraFunction = true;
    s.lazyStart = false;
    strcpy(s.setupSsid, "kept");
    SetupRequest r;
    r.kind = SetupRequest::Kind::SaveConfig;
    r.config.osdSend = false;
    r.config.cameraFunction = false;
    r.config.lazyStart = true;
    strcpy(r.config.setupSsid, "posted");
    trikletWebFilter(r, s);
    TEST_ASSERT_FALSE(r.config.osdSend);
    TEST_ASSERT_FALSE(r.config.cameraFunction);
    TEST_ASSERT_TRUE(r.config.lazyStart);
    TEST_ASSERT_EQUAL_STRING("kept", r.config.setupSsid);
}

void test_other_requests_pass_unchanged()
{
    SetupRequest r;
    r.kind = SetupRequest::Kind::RemoveCamera;
    r.slot = 2;
    trikletWebFilter(r, saved());
    TEST_ASSERT_EQUAL((int)SetupRequest::Kind::RemoveCamera, (int)r.kind);
    TEST_ASSERT_EQUAL_UINT8(2, r.slot);
}

int main()
{
    UNITY_BEGIN();
    RUN_TEST(test_a_posted_kind_and_channel_land);
    RUN_TEST(test_a_kind_made_a_selector_takes_the_default_boundaries);
    RUN_TEST(test_a_selector_made_a_trigger_keeps_its_posted_positions);
    RUN_TEST(test_the_positions_and_the_modes_land);
    RUN_TEST(test_an_unset_selector_boundary_takes_the_default_for_the_saved_modes);
    RUN_TEST(test_a_set_boundary_is_kept_and_only_a_selector_is_filled);
    RUN_TEST(test_the_config_form_needs_send_camera_and_lazy);
    RUN_TEST(test_a_config_save_keeps_the_flags_and_the_saved_network);
    RUN_TEST(test_other_requests_pass_unchanged);
    return UNITY_END();
}
