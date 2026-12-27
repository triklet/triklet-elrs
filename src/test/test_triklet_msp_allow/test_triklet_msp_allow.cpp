#include <unity.h>

#include <string.h>

#include "MspCodec.h"
#include "MspPayloads.h"
#include "TrikletMspAllow.h"
#include "msp_ids.h"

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

static const uint8_t kFlagsAt = 3;
static const uint8_t kPayloadAt = 8;

static const uint16_t kReads[] = {MSP_API_VERSION, MSP_FC_VARIANT, MSP_FC_VERSION, MSP_RX_MAP,
                                  MSP2_INAV_CUSTOM_OSD_ELEMENTS};

void test_every_read_triklet_needs_passes()
{
    uint8_t buf[16];
    for (uint16_t command : kReads)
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

static uint8_t libraryFrame(uint8_t *out, uint16_t command, const uint8_t *payload, uint8_t len)
{
    return mspEncodeFrame(command, payload, len, out, kMspRequestLen + kMspMaxWritePayload);
}

static uint8_t bfFrame(uint8_t *out, uint8_t slot, const char *text)
{
    uint8_t payload[kMspMaxWritePayload];
    const uint8_t len = mspEncodeBfCustomMessage(slot, text, payload, sizeof(payload));
    TEST_ASSERT_NOT_EQUAL(0, len);
    return libraryFrame(out, MSP2_SET_TEXT, payload, len);
}

static uint8_t inavFrame(uint8_t *out, uint8_t index, const char *text)
{
    uint8_t payload[kMspMaxWritePayload];
    const uint8_t len = mspEncodeInavCustomElement(index, text, payload, sizeof(payload));
    TEST_ASSERT_NOT_EQUAL(0, len);
    return libraryFrame(out, MSP2_INAV_SET_CUSTOM_OSD_ELEMENTS, payload, len);
}

void test_every_custom_message_the_library_sends_passes()
{
    uint8_t buf[64];
    for (uint8_t slot = 0; slot < kBfCustomMsgSlots; slot++)
    {
        TEST_ASSERT_TRUE(trikletMspAllowed(buf, bfFrame(buf, slot, "")));
        TEST_ASSERT_TRUE(trikletMspAllowed(buf, bfFrame(buf, slot, "REC")));
        TEST_ASSERT_TRUE(trikletMspAllowed(buf, bfFrame(buf, slot, "0123456789ABCDEF")));
    }
}

void test_every_custom_element_the_library_sends_passes()
{
    uint8_t buf[64];
    for (uint8_t index = 0; index < kInavCustomElements; index++)
    {
        TEST_ASSERT_TRUE(trikletMspAllowed(buf, inavFrame(buf, index, "")));
        TEST_ASSERT_TRUE(trikletMspAllowed(buf, inavFrame(buf, index, "0123456789ABCDE")));
    }
}

void test_set_text_names_and_other_subtypes_are_refused()
{
    const uint8_t subtypes[] = {0, 1, 2, 3, 4, 5, 6, 11, 12, 0xFF};
    uint8_t buf[64];
    const uint8_t n = bfFrame(buf, 0, "REC");
    for (uint8_t subtype : subtypes)
    {
        buf[kPayloadAt] = subtype;
        TEST_ASSERT_FALSE_MESSAGE(trikletMspAllowed(buf, n), "subtype let through");
    }
}

void test_set_text_with_a_length_off_its_size_is_refused()
{
    const uint8_t lengths[] = {2, 4, 0};
    uint8_t buf[64];
    const uint8_t n = bfFrame(buf, 0, "REC");
    for (uint8_t length : lengths)
    {
        buf[kPayloadAt + 1] = length;
        TEST_ASSERT_FALSE_MESSAGE(trikletMspAllowed(buf, n), "length off its size let through");
    }
}

void test_set_text_empty_or_too_long_is_refused()
{
    uint8_t buf[64];
    const uint8_t empty[] = {kBfCustomMsgSubtypeBase, 0};
    TEST_ASSERT_FALSE(trikletMspAllowed(buf, libraryFrame(buf, MSP2_SET_TEXT, empty, sizeof(empty))));

    uint8_t longText[2 + kBfCustomMsgChars + 1];
    longText[0] = kBfCustomMsgSubtypeBase;
    longText[1] = kBfCustomMsgChars + 1;
    memset(longText + 2, 'A', kBfCustomMsgChars + 1);
    TEST_ASSERT_FALSE(trikletMspAllowed(buf, libraryFrame(buf, MSP2_SET_TEXT, longText, sizeof(longText))));

    const uint8_t subtypeOnly[] = {kBfCustomMsgSubtypeBase};
    TEST_ASSERT_FALSE(trikletMspAllowed(buf, libraryFrame(buf, MSP2_SET_TEXT, subtypeOnly, sizeof(subtypeOnly))));
    TEST_ASSERT_FALSE(trikletMspAllowed(buf, frame(buf, MSP2_SET_TEXT, 0)));
}

void test_a_custom_element_past_inavs_count_is_refused()
{
    uint8_t buf[64];
    const uint8_t n = inavFrame(buf, 0, "REC");
    buf[kPayloadAt] = kInavCustomElements;
    TEST_ASSERT_FALSE(trikletMspAllowed(buf, n));
    buf[kPayloadAt] = 0xFF;
    TEST_ASSERT_FALSE(trikletMspAllowed(buf, n));
}

void test_a_custom_element_of_another_size_is_refused()
{
    uint8_t buf[64];
    TEST_ASSERT_FALSE(trikletMspAllowed(buf, frame(buf, MSP2_INAV_SET_CUSTOM_OSD_ELEMENTS, 0)));
    TEST_ASSERT_FALSE(trikletMspAllowed(buf, frame(buf, MSP2_INAV_SET_CUSTOM_OSD_ELEMENTS, 1)));
    TEST_ASSERT_FALSE(trikletMspAllowed(buf, frame(buf, MSP2_INAV_SET_CUSTOM_OSD_ELEMENTS, kInavCustomElementPayload - 1)));
    TEST_ASSERT_FALSE(trikletMspAllowed(buf, frame(buf, MSP2_INAV_SET_CUSTOM_OSD_ELEMENTS, kInavCustomElementPayload + 1)));
}

void test_a_custom_element_other_than_plain_text_is_refused()
{
    uint8_t buf[64];
    for (uint8_t at = 1; at <= 12; at++)
    {
        const uint8_t n = inavFrame(buf, 0, "REC");
        buf[kPayloadAt + at] ^= 0x01;
        TEST_ASSERT_FALSE_MESSAGE(trikletMspAllowed(buf, n), "element field let through");
    }
}

void test_a_read_with_a_payload_is_refused()
{
    uint8_t buf[16];
    for (uint16_t command : kReads)
    {
        TEST_ASSERT_FALSE_MESSAGE(trikletMspAllowed(buf, frame(buf, command, 1)), "read payload let through");
    }
}

void test_a_frame_with_flags_set_is_refused()
{
    uint8_t buf[64];
    const uint8_t n = bfFrame(buf, 0, "REC");
    buf[kFlagsAt] = 1;
    TEST_ASSERT_FALSE(trikletMspAllowed(buf, n));

    const uint8_t r = frame(buf, 1, 0);
    buf[kFlagsAt] = 0x80;
    TEST_ASSERT_FALSE(trikletMspAllowed(buf, r));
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
    RUN_TEST(test_every_custom_message_the_library_sends_passes);
    RUN_TEST(test_every_custom_element_the_library_sends_passes);
    RUN_TEST(test_set_text_names_and_other_subtypes_are_refused);
    RUN_TEST(test_set_text_with_a_length_off_its_size_is_refused);
    RUN_TEST(test_set_text_empty_or_too_long_is_refused);
    RUN_TEST(test_a_custom_element_past_inavs_count_is_refused);
    RUN_TEST(test_a_custom_element_of_another_size_is_refused);
    RUN_TEST(test_a_custom_element_other_than_plain_text_is_refused);
    RUN_TEST(test_a_read_with_a_payload_is_refused);
    RUN_TEST(test_a_frame_with_flags_set_is_refused);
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
