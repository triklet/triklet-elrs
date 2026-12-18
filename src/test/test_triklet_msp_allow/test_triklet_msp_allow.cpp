#include <unity.h>

#include "TrikletMspAllow.h"

void setUp() {}

void tearDown() {}

static uint8_t frame(uint8_t *out, uint16_t command, uint8_t payloadLen)
{
    uint8_t n = 0;
    out[n++] = '$';
    out[n++] = 'X';
    out[n++] = '<';
    out[n++] = 0;
    out[n++] = (uint8_t)(command & 0xFF);
    out[n++] = (uint8_t)(command >> 8);
    out[n++] = payloadLen;
    out[n++] = 0;
    for (uint8_t i = 0; i < payloadLen; i++)
    {
        out[n++] = 0x55;
    }
    out[n++] = 0;
    return n;
}

void test_every_read_triklet_needs_passes()
{
    const uint16_t reads[] = {1, 2, 3, 64, 0x2100};
    uint8_t buf[16];
    for (uint16_t command : reads)
    {
        TEST_ASSERT_TRUE_MESSAGE(trikletMspAllowed(buf, frame(buf, command, 0)), "read refused");
    }
}

void test_the_standalone_polls_reads_are_refused()
{
    const uint16_t reads[] = {75, 101, 105, 119, 0x2000};
    uint8_t buf[16];
    for (uint16_t command : reads)
    {
        TEST_ASSERT_FALSE_MESSAGE(trikletMspAllowed(buf, frame(buf, command, 0)), "poll read let through");
    }
}

void test_the_two_osd_writes_pass()
{
    uint8_t buf[64];
    TEST_ASSERT_TRUE(trikletMspAllowed(buf, frame(buf, 0x3007, 20)));
    TEST_ASSERT_TRUE(trikletMspAllowed(buf, frame(buf, 0x2102, 40)));
}

void test_flight_and_config_writes_are_refused()
{
    const uint16_t writes[] = {200, 99, 250, 68, 188, 76, 0x1004};
    uint8_t buf[16];
    for (uint16_t command : writes)
    {
        TEST_ASSERT_FALSE_MESSAGE(trikletMspAllowed(buf, frame(buf, command, 2)), "write let through");
    }
}

void test_the_channel_maps_write_is_refused()
{
    uint8_t buf[16];
    TEST_ASSERT_FALSE(trikletMspAllowed(buf, frame(buf, 65, 4)));
}

void test_a_listed_command_in_the_high_byte_is_not_matched()
{
    uint8_t buf[16];
    const uint8_t n = frame(buf, 3, 0);
    buf[4] = 0;
    buf[5] = 3;
    TEST_ASSERT_FALSE(trikletMspAllowed(buf, n));
}

void test_only_a_v2_request_passes()
{
    uint8_t buf[16];
    const uint8_t n = frame(buf, 1, 0);

    buf[2] = '>';
    TEST_ASSERT_FALSE(trikletMspAllowed(buf, n));
    buf[2] = '<';

    buf[1] = 'M';
    TEST_ASSERT_FALSE(trikletMspAllowed(buf, n));
}

void test_a_second_frame_behind_a_listed_one_is_refused()
{
    uint8_t buf[32];
    const uint8_t first = frame(buf, 1, 0);
    const uint8_t second = frame(buf + first, 200, 2);
    TEST_ASSERT_FALSE(trikletMspAllowed(buf, first + second));
}

void test_a_size_past_the_frame_is_refused()
{
    uint8_t buf[16];
    const uint8_t n = frame(buf, 1, 2);
    TEST_ASSERT_FALSE(trikletMspAllowed(buf, n - 1));
}

void test_a_frame_shorter_than_its_header_is_refused()
{
    uint8_t buf[16];
    frame(buf, 1, 0);
    for (uint8_t len = 0; len < 9; len++)
    {
        TEST_ASSERT_FALSE(trikletMspAllowed(buf, len));
    }
}

int main(int argc, char **argv)
{
    UNITY_BEGIN();
    RUN_TEST(test_every_read_triklet_needs_passes);
    RUN_TEST(test_the_standalone_polls_reads_are_refused);
    RUN_TEST(test_the_two_osd_writes_pass);
    RUN_TEST(test_flight_and_config_writes_are_refused);
    RUN_TEST(test_the_channel_maps_write_is_refused);
    RUN_TEST(test_a_listed_command_in_the_high_byte_is_not_matched);
    RUN_TEST(test_only_a_v2_request_passes);
    RUN_TEST(test_a_second_frame_behind_a_listed_one_is_refused);
    RUN_TEST(test_a_size_past_the_frame_is_refused);
    RUN_TEST(test_a_frame_shorter_than_its_header_is_refused);
    UNITY_END();
    return 0;
}
