#include <string.h>
#include <unity.h>

#include "TrikletFcFrames.h"

void setUp() {}

void tearDown() {}

static const crsf_header_t *shortFrame(uint8_t *buf, uint8_t type, const void *payload, uint8_t len)
{
    buf[0] = CRSF_SYNC_BYTE;
    buf[1] = CRSF_FRAME_SIZE(len);
    buf[2] = type;
    memcpy(buf + 3, payload, len);
    buf[3 + len] = 0;
    return (const crsf_header_t *)buf;
}

static const crsf_header_t *extFrame(uint8_t *buf, uint8_t type, uint8_t dest, uint8_t orig)
{
    buf[0] = CRSF_SYNC_BYTE;
    buf[1] = CRSF_FRAME_LENGTH_EXT_TYPE_CRC;
    buf[2] = type;
    buf[3] = dest;
    buf[4] = orig;
    buf[5] = 0;
    return (const crsf_header_t *)buf;
}

static bool disarmed(bool inav, const char *mode)
{
    const uint8_t len = (uint8_t)strlen(mode);
    return inav ? trikletInavDisarmed(mode, len) : trikletBetaflightDisarmed(mode, len);
}

void test_the_fcs_telemetry_counts_as_the_fc()
{
    const uint8_t types[] = {CRSF_FRAMETYPE_GPS, CRSF_FRAMETYPE_VARIO, CRSF_FRAMETYPE_BATTERY_SENSOR,
                             CRSF_FRAMETYPE_BARO_ALTITUDE, CRSF_FRAMETYPE_ATTITUDE, CRSF_FRAMETYPE_FLIGHT_MODE};
    uint8_t buf[16];
    const uint8_t payload[4] = {};
    for (uint8_t type : types)
    {
        TEST_ASSERT_TRUE(trikletFromFc(shortFrame(buf, type, payload, sizeof(payload))));
    }
}

void test_what_the_receiver_or_handset_sends_does_not()
{
    uint8_t buf[16];
    const uint8_t payload[4] = {};
    TEST_ASSERT_FALSE(trikletFromFc(shortFrame(buf, CRSF_FRAMETYPE_LINK_STATISTICS, payload, sizeof(payload))));
    TEST_ASSERT_FALSE(trikletFromFc(shortFrame(buf, CRSF_FRAMETYPE_RC_CHANNELS_PACKED, payload, sizeof(payload))));
}

void test_an_extended_frame_counts_only_from_the_fcs_address()
{
    uint8_t buf[8];
    TEST_ASSERT_TRUE(trikletFromFc(extFrame(buf, CRSF_FRAMETYPE_MSP_RESP, 0x14, CRSF_ADDRESS_FLIGHT_CONTROLLER)));
    TEST_ASSERT_FALSE(trikletFromFc(extFrame(buf, CRSF_FRAMETYPE_MSP_REQ, CRSF_ADDRESS_FLIGHT_CONTROLLER,
                                             CRSF_ADDRESS_RADIO_TRANSMITTER)));
}

void test_betaflight_reads_disarmed_only_on_its_mark()
{
    TEST_ASSERT_TRUE(disarmed(false, "ACRO*"));
    TEST_ASSERT_TRUE(disarmed(false, "ANGL!"));
    TEST_ASSERT_TRUE(disarmed(false, "HOR?"));
    TEST_ASSERT_TRUE(disarmed(false, "!FS!*"));

    TEST_ASSERT_FALSE(disarmed(false, "ACRO"));
    TEST_ASSERT_FALSE(disarmed(false, "AIR"));
    TEST_ASSERT_FALSE(disarmed(false, "!FS!"));
    TEST_ASSERT_FALSE(disarmed(false, "*"));
    TEST_ASSERT_FALSE(disarmed(false, ""));
}

void test_inav_reads_disarmed_only_on_its_names()
{
    TEST_ASSERT_TRUE(disarmed(true, "OK"));
    TEST_ASSERT_TRUE(disarmed(true, "WAIT"));
    TEST_ASSERT_TRUE(disarmed(true, "!ERR"));

    TEST_ASSERT_FALSE(disarmed(true, "ACRO"));
    TEST_ASSERT_FALSE(disarmed(true, "OKAY"));
    TEST_ASSERT_FALSE(disarmed(true, "ACRO*"));
    TEST_ASSERT_FALSE(disarmed(true, "!FS!"));
    TEST_ASSERT_FALSE(disarmed(true, ""));
}

void test_neither_rule_reads_the_others_mark()
{
    TEST_ASSERT_FALSE(disarmed(false, "OK"));
    TEST_ASSERT_FALSE(disarmed(false, "WAIT"));
}

void test_a_flight_mode_frame_is_read_up_to_its_nul()
{
    uint8_t buf[32];
    TrikletFlightMode mode;
    TEST_ASSERT_TRUE(trikletReadFlightMode(shortFrame(buf, CRSF_FRAMETYPE_FLIGHT_MODE, "ACRO*", 6), mode));
    TEST_ASSERT_TRUE(mode.betaflightDisarmed);
    TEST_ASSERT_FALSE(mode.inavDisarmed);

    TEST_ASSERT_TRUE(trikletReadFlightMode(shortFrame(buf, CRSF_FRAMETYPE_FLIGHT_MODE, "OK", 3), mode));
    TEST_ASSERT_FALSE(mode.betaflightDisarmed);
    TEST_ASSERT_TRUE(mode.inavDisarmed);
}

void test_a_mode_with_no_nul_ends_with_the_payload()
{
    uint8_t buf[32];
    TrikletFlightMode mode;
    TEST_ASSERT_TRUE(trikletReadFlightMode(shortFrame(buf, CRSF_FRAMETYPE_FLIGHT_MODE, "WAIT", 4), mode));
    TEST_ASSERT_TRUE(mode.inavDisarmed);
}

void test_only_a_flight_mode_frame_is_read()
{
    uint8_t buf[32];
    TrikletFlightMode mode;
    TEST_ASSERT_FALSE(trikletReadFlightMode(shortFrame(buf, CRSF_FRAMETYPE_ATTITUDE, "ACRO*", 6), mode));
}

int main(int argc, char **argv)
{
    UNITY_BEGIN();
    RUN_TEST(test_the_fcs_telemetry_counts_as_the_fc);
    RUN_TEST(test_what_the_receiver_or_handset_sends_does_not);
    RUN_TEST(test_an_extended_frame_counts_only_from_the_fcs_address);
    RUN_TEST(test_betaflight_reads_disarmed_only_on_its_mark);
    RUN_TEST(test_inav_reads_disarmed_only_on_its_names);
    RUN_TEST(test_neither_rule_reads_the_others_mark);
    RUN_TEST(test_a_flight_mode_frame_is_read_up_to_its_nul);
    RUN_TEST(test_a_mode_with_no_nul_ends_with_the_payload);
    RUN_TEST(test_only_a_flight_mode_frame_is_read);
    UNITY_END();
    return 0;
}
