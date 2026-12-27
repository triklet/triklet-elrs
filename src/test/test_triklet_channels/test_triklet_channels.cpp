#include <string.h>
#include <unity.h>

#include "OTA.h"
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

void test_hybrid_and_wide_carry_aux8()
{
    TEST_ASSERT_EQUAL_UINT8(8, trikletCarriedAux(false, smHybridOr16ch));
    TEST_ASSERT_EQUAL_UINT8(8, trikletCarriedAux(false, smWideOr8ch));
    TEST_ASSERT_EQUAL_UINT8(8, trikletCarriedAux(false, sm12ch));
}

void test_full_res_carries_by_its_mode()
{
    TEST_ASSERT_EQUAL_UINT8(4, trikletCarriedAux(true, smWideOr8ch));
    TEST_ASSERT_EQUAL_UINT8(8, trikletCarriedAux(true, sm12ch));
    TEST_ASSERT_EQUAL_UINT8(12, trikletCarriedAux(true, smHybridOr16ch));
}

void test_the_options_stop_at_the_carried_channel()
{
    char out[kTrikletChannelOptionsChars];
    trikletChannelOptions(out, sizeof out, 4, 2);
    TEST_ASSERT_EQUAL_STRING("Off;AUX1;AUX2;AUX3;AUX4", out);
    trikletChannelOptions(out, sizeof out, 8, 0);
    TEST_ASSERT_EQUAL_STRING("Off;AUX1;AUX2;AUX3;AUX4;AUX5;AUX6;AUX7;AUX8", out);
}

void test_a_shown_channel_past_the_link_is_marked()
{
    char out[kTrikletChannelOptionsChars];
    trikletChannelOptions(out, sizeof out, 8, 10);
    TEST_ASSERT_EQUAL_STRING("Off;AUX1;AUX2;AUX3;AUX4;AUX5;AUX6;AUX7;AUX8;AUX9!;AUX10!", out);
}

void test_every_stored_channel_has_an_option()
{
    char out[kTrikletChannelOptionsChars];
    trikletChannelOptions(out, sizeof out, 4, 14);
    TEST_ASSERT_EQUAL_STRING("Off;AUX1;AUX2;AUX3;AUX4;AUX5!;AUX6!;AUX7!;AUX8!;AUX9!;AUX10!;AUX11!;AUX12!;AUX13!;AUX14!",
                             out);
    trikletChannelOptions(out, sizeof out, 0, ControlSample::kMaxAux);
    TEST_ASSERT_EQUAL_UINT32(kTrikletChannelOptionsChars - 1, strlen(out));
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
    RUN_TEST(test_hybrid_and_wide_carry_aux8);
    RUN_TEST(test_full_res_carries_by_its_mode);
    RUN_TEST(test_the_options_stop_at_the_carried_channel);
    RUN_TEST(test_a_shown_channel_past_the_link_is_marked);
    RUN_TEST(test_every_stored_channel_has_an_option);
    RUN_TEST(test_a_reset_counts_none);
    RUN_TEST(test_values_are_microseconds);
    UNITY_END();
    return 0;
}
