#include <unity.h>

#include "TrikletEntry.h"

void setUp() {}

void tearDown() {}

static const uint32_t kPassMs = 20;
static const uint16_t kLow = 1000;
static const uint16_t kMid = 1500;

static const RxMap kAetr = {{0, 1, 3, 2}};
static const RxMap kTaer = {{1, 2, 3, 0}};

static ControlSample handset(uint16_t pitch, uint16_t throttle = kLow, uint16_t yaw = kMid)
{
    ControlSample s;
    s.valid = true;
    s.count = 8;
    for (uint8_t i = 0; i < s.count; i++)
    {
        s.values[i] = kMid;
    }
    s.values[1] = pitch;
    s.values[2] = throttle;
    s.values[3] = yaw;
    return s;
}

static ControlSample taerHandset(uint16_t pitch, uint16_t throttle = kLow, uint16_t yaw = kMid)
{
    ControlSample s = handset(kMid);
    s.values[0] = throttle;
    s.values[1] = kMid;
    s.values[2] = pitch;
    s.values[3] = yaw;
    return s;
}

struct Rig
{
    TrikletEntry entry;
    uint32_t t = 0;
    int entered = 0;
    bool fc = true;
    RxMap map = kAetr;
    bool taer = false;

    Rig() { entry.begin(0); }

    ArmedReading reading(bool armed) const
    {
        if (armed)
        {
            return ArmedReading::Armed;
        }
        return fc ? ArmedReading::Disarmed : ArmedReading::Unknown;
    }

    void hold(uint16_t pitch, uint32_t ms, bool armed = false)
    {
        for (uint32_t end = t + ms; t < end; t += kPassMs)
        {
            entry.sample(taer ? taerHandset(pitch) : handset(pitch), map, t);
            entered += entry.update(t, reading(armed), fc) ? 1 : 0;
        }
    }

    void gesture(bool armed = false)
    {
        hold(kMid, 400, armed);
        for (int i = 0; i < 3; i++)
        {
            hold(kLow, 400, armed);
            hold(kMid, 400, armed);
        }
    }

    void pressAt(uint32_t at, bool armed = false)
    {
        t = at;
        entry.press(t);
        entered += entry.update(t, reading(armed), fc) ? 1 : 0;
    }
};

static void the_gesture_reads_each_stick_from_the_channel_the_fc_maps()
{
    ControlSample s = trikletGestureSample(handset(kMid, 1100, 1900), kAetr);
    TEST_ASSERT_TRUE(s.valid);
    TEST_ASSERT_EQUAL_UINT16(1900, s.values[StickGesture::kYaw]);
    TEST_ASSERT_EQUAL_UINT16(1100, s.values[StickGesture::kThrottle]);
    TEST_ASSERT_EQUAL_UINT16(kMid, s.values[4]);

    s = trikletGestureSample(taerHandset(1200, 1100, 1900), kTaer);
    TEST_ASSERT_TRUE(s.valid);
    TEST_ASSERT_EQUAL_UINT16(kMid, s.values[StickGesture::kRoll]);
    TEST_ASSERT_EQUAL_UINT16(1200, s.values[StickGesture::kPitch]);
    TEST_ASSERT_EQUAL_UINT16(1900, s.values[StickGesture::kYaw]);
    TEST_ASSERT_EQUAL_UINT16(1100, s.values[StickGesture::kThrottle]);

    const RxMap late = {{4, 5, 7, 6}};
    ControlSample h = handset(kMid);
    h.values[5] = 1200;
    h.values[6] = 1100;
    h.values[7] = 1900;
    s = trikletGestureSample(h, late);
    TEST_ASSERT_TRUE(s.valid);
    TEST_ASSERT_EQUAL_UINT16(1200, s.values[StickGesture::kPitch]);
    TEST_ASSERT_EQUAL_UINT16(1900, s.values[StickGesture::kYaw]);
    TEST_ASSERT_EQUAL_UINT16(1100, s.values[StickGesture::kThrottle]);
}

static void a_short_or_invalid_sample_stays_invalid()
{
    ControlSample s = handset(kMid, 1100, 1900);
    s.valid = false;
    TEST_ASSERT_FALSE(trikletGestureSample(s, kAetr).valid);
    s.valid = true;
    s.count = 3;
    TEST_ASSERT_FALSE(trikletGestureSample(s, kAetr).valid);
}

static void a_map_past_the_handsets_channels_reads_no_sticks()
{
    const RxMap late = {{4, 5, 7, 6}};
    ControlSample s = handset(kMid);
    s.count = 6;
    TEST_ASSERT_FALSE(trikletGestureSample(s, late).valid);
}

static void with_no_map_the_gesture_never_enters_and_the_press_still_does()
{
    Rig r;
    r.map = kTrikletNoRxMap;
    r.t = 20000;
    r.gesture();
    r.hold(kMid, 1000);
    TEST_ASSERT_EQUAL_INT(0, r.entered);
    TEST_ASSERT_EQUAL_UINT8(0, r.entry.progress());
    SetupOutcome o;
    TEST_ASSERT_FALSE(r.entry.takeOutcome(o));

    r.pressAt(r.t + 20);
    TEST_ASSERT_EQUAL_INT(1, r.entered);
}

static void a_taer_handset_enters_through_its_map()
{
    Rig r;
    r.taer = true;
    r.map = kTaer;
    r.t = 20000;
    r.gesture();
    r.hold(kMid, 1000);
    TEST_ASSERT_EQUAL_INT(1, r.entered);
}

static void a_map_lost_mid_gesture_ends_it()
{
    Rig r;
    r.t = 20000;
    r.hold(kMid, 400);
    for (int i = 0; i < 2; i++)
    {
        r.hold(kLow, 400);
        r.hold(kMid, 400);
    }
    TEST_ASSERT_EQUAL_UINT8(2, r.entry.progress());

    r.map = kTrikletNoRxMap;
    r.hold(kLow, 400);
    r.hold(kMid, 400);
    TEST_ASSERT_EQUAL_INT(0, r.entered);
    TEST_ASSERT_EQUAL_UINT8(0, r.entry.progress());
}

static void the_gesture_disarmed_in_the_window_enters_once()
{
    Rig r;
    r.t = 20000;
    r.gesture();
    r.hold(kMid, 1000);
    TEST_ASSERT_EQUAL_INT(1, r.entered);
    TEST_ASSERT_FALSE(r.entry.windowOpen());
}

static void the_gesture_armed_does_not_enter()
{
    Rig r;
    r.t = 20000;
    r.gesture(true);
    r.hold(kMid, 1000, true);
    TEST_ASSERT_EQUAL_INT(0, r.entered);
    SetupOutcome o;
    TEST_ASSERT_TRUE(r.entry.takeOutcome(o));
    TEST_ASSERT_FALSE(o.accepted);
    TEST_ASSERT_EQUAL_INT((int)SetupRejection::Armed, (int)o.reason);
    TEST_ASSERT_TRUE(r.entry.windowOpen());
}

static void a_gesture_finished_after_the_window_does_not_enter()
{
    Rig r;
    r.t = 58000;
    r.gesture();
    r.hold(kMid, 1000);
    TEST_ASSERT_EQUAL_INT(0, r.entered);
    TEST_ASSERT_FALSE(r.entry.windowOpen());
}

static void a_press_inside_the_window_enters()
{
    Rig r;
    r.pressAt(59000);
    TEST_ASSERT_EQUAL_INT(1, r.entered);
}

static void a_press_after_the_window_does_not()
{
    Rig r;
    r.pressAt(61000);
    TEST_ASSERT_EQUAL_INT(0, r.entered);
    SetupOutcome o;
    TEST_ASSERT_TRUE(r.entry.takeOutcome(o));
    TEST_ASSERT_EQUAL_INT((int)SetupRejection::Late, (int)o.reason);
}

static void a_press_armed_does_not_enter()
{
    Rig r;
    r.pressAt(10000, true);
    TEST_ASSERT_EQUAL_INT(0, r.entered);
}

static void the_gesture_with_no_fc_is_refused_nofc()
{
    Rig r;
    r.fc = false;
    r.t = 20000;
    r.gesture();
    r.hold(kMid, 1000);
    TEST_ASSERT_EQUAL_INT(0, r.entered);
    SetupOutcome o;
    TEST_ASSERT_TRUE(r.entry.takeOutcome(o));
    TEST_ASSERT_FALSE(o.accepted);
    TEST_ASSERT_EQUAL_INT((int)SetupRejection::NoFc, (int)o.reason);
    TEST_ASSERT_TRUE(r.entry.windowOpen());
}

static void a_press_with_no_fc_enters()
{
    Rig r;
    r.fc = false;
    r.pressAt(10000);
    TEST_ASSERT_EQUAL_INT(1, r.entered);
}

static void a_press_armed_with_no_fc_does_not_enter()
{
    Rig r;
    r.fc = false;
    r.pressAt(10000, true);
    TEST_ASSERT_EQUAL_INT(0, r.entered);
}

static void nothing_enters_twice()
{
    Rig r;
    r.pressAt(10000);
    r.pressAt(11000);
    r.t = 12000;
    r.gesture();
    TEST_ASSERT_EQUAL_INT(1, r.entered);
}

static void a_closed_window_takes_nothing()
{
    Rig r;
    r.entry.close();
    r.pressAt(10000);
    r.t = 12000;
    r.gesture();
    TEST_ASSERT_EQUAL_INT(0, r.entered);
    TEST_ASSERT_FALSE(r.entry.windowOpen());
}

static void a_paused_window_takes_nothing()
{
    Rig r;
    r.entry.pause();
    TEST_ASSERT_FALSE(r.entry.windowOpen());
    r.pressAt(10000);
    r.t = 12000;
    r.gesture();
    TEST_ASSERT_EQUAL_INT(0, r.entered);
}

static void a_resumed_window_runs_sixty_seconds_from_the_resume()
{
    Rig r;
    r.entry.update(30000, ArmedReading::Disarmed, true);
    r.entry.pause();
    r.entry.resume(100000);
    TEST_ASSERT_TRUE(r.entry.windowOpen());
    r.entry.update(159980, ArmedReading::Disarmed, true);
    TEST_ASSERT_TRUE(r.entry.windowOpen());
    r.pressAt(159980);
    TEST_ASSERT_EQUAL_INT(1, r.entered);

    Rig late;
    late.entry.pause();
    late.entry.resume(100000);
    late.entry.update(160000, ArmedReading::Disarmed, true);
    TEST_ASSERT_FALSE(late.entry.windowOpen());
}

static void a_closed_or_ended_window_does_not_resume()
{
    Rig closed;
    closed.entry.pause();
    closed.entry.close();
    closed.entry.resume(1000);
    TEST_ASSERT_FALSE(closed.entry.windowOpen());

    Rig ended;
    ended.entry.update(60000, ArmedReading::Disarmed, true);
    ended.entry.pause();
    ended.entry.resume(61000);
    TEST_ASSERT_FALSE(ended.entry.windowOpen());
}

static void the_window_is_open_from_the_start_until_sixty_seconds()
{
    Rig r;
    TEST_ASSERT_TRUE(r.entry.windowOpen());
    r.entry.update(59980, ArmedReading::Disarmed, true);
    TEST_ASSERT_TRUE(r.entry.windowOpen());
    r.entry.update(60000, ArmedReading::Disarmed, true);
    TEST_ASSERT_FALSE(r.entry.windowOpen());
}

int main()
{
    UNITY_BEGIN();
    RUN_TEST(the_gesture_reads_each_stick_from_the_channel_the_fc_maps);
    RUN_TEST(a_short_or_invalid_sample_stays_invalid);
    RUN_TEST(a_map_past_the_handsets_channels_reads_no_sticks);
    RUN_TEST(with_no_map_the_gesture_never_enters_and_the_press_still_does);
    RUN_TEST(a_taer_handset_enters_through_its_map);
    RUN_TEST(a_map_lost_mid_gesture_ends_it);
    RUN_TEST(the_gesture_disarmed_in_the_window_enters_once);
    RUN_TEST(the_gesture_armed_does_not_enter);
    RUN_TEST(a_gesture_finished_after_the_window_does_not_enter);
    RUN_TEST(a_press_inside_the_window_enters);
    RUN_TEST(a_press_after_the_window_does_not);
    RUN_TEST(a_press_armed_does_not_enter);
    RUN_TEST(the_gesture_with_no_fc_is_refused_nofc);
    RUN_TEST(a_press_with_no_fc_enters);
    RUN_TEST(a_press_armed_with_no_fc_does_not_enter);
    RUN_TEST(nothing_enters_twice);
    RUN_TEST(a_closed_window_takes_nothing);
    RUN_TEST(a_paused_window_takes_nothing);
    RUN_TEST(a_resumed_window_runs_sixty_seconds_from_the_resume);
    RUN_TEST(a_closed_or_ended_window_does_not_resume);
    RUN_TEST(the_window_is_open_from_the_start_until_sixty_seconds);
    return UNITY_END();
}
