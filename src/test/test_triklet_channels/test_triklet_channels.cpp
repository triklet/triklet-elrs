#include <unity.h>

#include "TrikletChannels.h"
#include "crsf_protocol.h"

static const uint8_t kChannels = 16;

static uint32_t channels[kChannels];
static uint16_t us[kChannels];

static void fill(uint8_t carried)
{
    for (uint8_t i = 0; i < kChannels; i++)
        channels[i] = i < carried ? CRSF_CHANNEL_VALUE_MID : CRSF_CHANNEL_VALUE_UNSET;
}

void setUp() {}

void tearDown() {}

void test_every_channel_carried()
{
    fill(kChannels);
    TEST_ASSERT_EQUAL_UINT8(kChannels, trikletCopyChannels(channels, kChannels, us));
    TEST_ASSERT_EQUAL_UINT16(CRSF_to_US(CRSF_CHANNEL_VALUE_MID), us[kChannels - 1]);
}

void test_an_8ch_mode_counts_8()
{
    fill(8);
    TEST_ASSERT_EQUAL_UINT8(8, trikletCopyChannels(channels, kChannels, us));
}

void test_a_12ch_mode_counts_12()
{
    fill(12);
    TEST_ASSERT_EQUAL_UINT8(12, trikletCopyChannels(channels, kChannels, us));
}

void test_a_reset_counts_none()
{
    fill(0);
    TEST_ASSERT_EQUAL_UINT8(0, trikletCopyChannels(channels, kChannels, us));
}

void test_values_are_microseconds()
{
    fill(1);
    channels[0] = CRSF_CHANNEL_VALUE_2000;
    trikletCopyChannels(channels, kChannels, us);
    TEST_ASSERT_EQUAL_UINT16(2000, us[0]);
}

void test_channels_fresh_inside_the_bound()
{
    TEST_ASSERT_TRUE(trikletChannelsFresh(1000, 1000));
    TEST_ASSERT_TRUE(trikletChannelsFresh(1000 + kTrikletChannelsStaleMs - 1, 1000));
    TEST_ASSERT_FALSE(trikletChannelsFresh(1000 + kTrikletChannelsStaleMs, 1000));
}

void test_a_packet_after_now_is_fresh()
{
    TEST_ASSERT_TRUE(trikletChannelsFresh(1000, 1003));
}

void test_freshness_across_the_millis_wrap()
{
    TEST_ASSERT_TRUE(trikletChannelsFresh(10, UINT32_MAX - 10));
    TEST_ASSERT_FALSE(trikletChannelsFresh(kTrikletChannelsStaleMs, UINT32_MAX));
}

int main(int argc, char **argv)
{
    UNITY_BEGIN();
    RUN_TEST(test_channels_fresh_inside_the_bound);
    RUN_TEST(test_a_packet_after_now_is_fresh);
    RUN_TEST(test_freshness_across_the_millis_wrap);
    RUN_TEST(test_every_channel_carried);
    RUN_TEST(test_an_8ch_mode_counts_8);
    RUN_TEST(test_a_12ch_mode_counts_12);
    RUN_TEST(test_a_reset_counts_none);
    RUN_TEST(test_values_are_microseconds);
    UNITY_END();
    return 0;
}
