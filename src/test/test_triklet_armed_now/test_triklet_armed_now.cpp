#include <unity.h>

#include "TrikletArmedNow.h"

void setUp() {}

void tearDown() {}

static TrikletFlightMode mode(bool bfDisarmed, bool inavDisarmed)
{
    TrikletFlightMode m;
    m.betaflightDisarmed = bfDisarmed;
    m.inavDisarmed = inavDisarmed;
    return m;
}

void test_with_no_fc_the_arm_bit_decides()
{
    TrikletArmedNow a;
    TEST_ASSERT_FALSE(a.armed(TrikletFc::None, false, 0));
    TEST_ASSERT_TRUE(a.armed(TrikletFc::None, true, 0));
}

void test_with_no_fc_a_disarmed_frame_is_not_read()
{
    TrikletArmedNow a;
    a.heard(mode(true, true), 100);
    TEST_ASSERT_TRUE(a.armed(TrikletFc::None, true, 100));
}

void test_an_identified_fc_never_heard_is_armed()
{
    TrikletArmedNow a;
    TEST_ASSERT_TRUE(a.armed(TrikletFc::Betaflight, false, 0));
    TEST_ASSERT_TRUE(a.armed(TrikletFc::Inav, false, 0));
}

void test_each_firmware_reads_its_own_rule()
{
    TrikletArmedNow a;
    a.heard(mode(true, false), 100);
    TEST_ASSERT_FALSE(a.armed(TrikletFc::Betaflight, false, 100));
    TEST_ASSERT_TRUE(a.armed(TrikletFc::Inav, false, 100));

    a.heard(mode(false, true), 200);
    TEST_ASSERT_TRUE(a.armed(TrikletFc::Betaflight, false, 200));
    TEST_ASSERT_FALSE(a.armed(TrikletFc::Inav, false, 200));
}

void test_an_identified_fc_ignores_the_arm_bit()
{
    TrikletArmedNow a;
    a.heard(mode(true, true), 100);
    TEST_ASSERT_FALSE(a.armed(TrikletFc::Betaflight, true, 100));
    a.heard(mode(false, false), 200);
    TEST_ASSERT_TRUE(a.armed(TrikletFc::Betaflight, false, 200));
}

void test_a_disarmed_frame_goes_stale_after_the_bound()
{
    TrikletArmedNow a;
    a.heard(mode(true, true), 100);
    TEST_ASSERT_FALSE(a.armed(TrikletFc::Betaflight, false, 100 + TrikletArmedNow::kStaleMs));
    TEST_ASSERT_TRUE(a.armed(TrikletFc::Betaflight, false, 100 + TrikletArmedNow::kStaleMs + 1));
}

void test_an_fc_dropped_moves_to_the_arm_bit()
{
    TrikletArmedNow a;
    a.heard(mode(false, false), 100);
    TEST_ASSERT_TRUE(a.armed(TrikletFc::Betaflight, false, 100));
    TEST_ASSERT_FALSE(a.armed(TrikletFc::None, false, 100));
}

void test_the_clock_wraps()
{
    TrikletArmedNow a;
    a.heard(mode(true, true), 0xFFFFFF00u);
    TEST_ASSERT_FALSE(a.armed(TrikletFc::Betaflight, false, 0x00000010u));
}

int main()
{
    UNITY_BEGIN();
    RUN_TEST(test_with_no_fc_the_arm_bit_decides);
    RUN_TEST(test_with_no_fc_a_disarmed_frame_is_not_read);
    RUN_TEST(test_an_identified_fc_never_heard_is_armed);
    RUN_TEST(test_each_firmware_reads_its_own_rule);
    RUN_TEST(test_an_identified_fc_ignores_the_arm_bit);
    RUN_TEST(test_a_disarmed_frame_goes_stale_after_the_bound);
    RUN_TEST(test_an_fc_dropped_moves_to_the_arm_bit);
    RUN_TEST(test_the_clock_wraps);
    return UNITY_END();
}
