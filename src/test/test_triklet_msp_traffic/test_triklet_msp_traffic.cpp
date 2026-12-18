#include <unity.h>

#include "TrikletMspTraffic.h"
#include "crsf_protocol.h"

static const uint8_t kOrigin = 0x14;
static const uint8_t kFc = CRSF_ADDRESS_FLIGHT_CONTROLLER;
static const uint8_t kHandset = CRSF_ADDRESS_RADIO_TRANSMITTER;
static const uint8_t kWifi = CRSF_ADDRESS_BLUETOOTH_WIFI;

void setUp() {}

void tearDown() {}

static TrikletMspTraffic heardFc()
{
    TrikletMspTraffic t(kOrigin);
    t.fcHeard(true);
    return t;
}

void test_silent_until_the_fc_is_heard()
{
    TrikletMspTraffic t(kOrigin);
    TEST_ASSERT_FALSE(t.maySend(true, 1000));
    t.fcHeard(true);
    TEST_ASSERT_TRUE(t.maySend(true, 1000));
    t.fcHeard(false);
    TEST_ASSERT_FALSE(t.maySend(true, 1000));
}

void test_silent_without_a_team_race_match()
{
    TrikletMspTraffic t = heardFc();
    TEST_ASSERT_FALSE(t.maySend(false, 0));
}

void test_another_request_holds()
{
    TrikletMspTraffic t = heardFc();
    t.observe(CRSF_FRAMETYPE_MSP_REQ, kFc, kHandset, 100);
    TEST_ASSERT_FALSE(t.maySend(true, 100));
    TEST_ASSERT_FALSE(t.maySend(true, 100 + TrikletMspTraffic::kOtherHoldMs - 1));
    TEST_ASSERT_TRUE(t.maySend(true, 100 + TrikletMspTraffic::kOtherHoldMs));
}

void test_its_reply_ends_the_hold_after_a_quiet_gap()
{
    TrikletMspTraffic t = heardFc();
    t.observe(CRSF_FRAMETYPE_MSP_REQ, kFc, kWifi, 100);
    t.observe(CRSF_FRAMETYPE_MSP_RESP, kWifi, kFc, 110);
    TEST_ASSERT_FALSE(t.maySend(true, 110 + TrikletMspTraffic::kOtherQuietMs - 1));
    TEST_ASSERT_TRUE(t.maySend(true, 110 + TrikletMspTraffic::kOtherQuietMs));
}

void test_each_reply_chunk_extends_the_gap()
{
    TrikletMspTraffic t = heardFc();
    t.observe(CRSF_FRAMETYPE_MSP_REQ, kFc, kHandset, 100);
    t.observe(CRSF_FRAMETYPE_MSP_RESP, kHandset, kFc, 110);
    t.observe(CRSF_FRAMETYPE_MSP_RESP, kHandset, kFc, 140);
    TEST_ASSERT_FALSE(t.maySend(true, 110 + TrikletMspTraffic::kOtherQuietMs));
    TEST_ASSERT_TRUE(t.maySend(true, 140 + TrikletMspTraffic::kOtherQuietMs));
}

void test_own_traffic_never_holds()
{
    TrikletMspTraffic t = heardFc();
    t.observe(CRSF_FRAMETYPE_MSP_REQ, kFc, kOrigin, 100);
    t.observe(CRSF_FRAMETYPE_MSP_RESP, kOrigin, kFc, 105);
    TEST_ASSERT_TRUE(t.maySend(true, 105));
}

void test_a_request_to_another_device_does_not_hold()
{
    TrikletMspTraffic t = heardFc();
    t.observe(CRSF_FRAMETYPE_MSP_REQ, CRSF_ADDRESS_CRSF_RECEIVER, kHandset, 100);
    TEST_ASSERT_TRUE(t.maySend(true, 100));
}

void test_another_write_holds()
{
    TrikletMspTraffic t = heardFc();
    t.observe(CRSF_FRAMETYPE_MSP_WRITE, kFc, kHandset, 100);
    TEST_ASSERT_FALSE(t.maySend(true, 100));
    TEST_ASSERT_TRUE(t.maySend(true, 100 + TrikletMspTraffic::kOtherHoldMs));
}

void test_a_request_taken_by_another_goes_again_once()
{
    TrikletMspTraffic t(kOrigin);
    t.sent(100);
    t.observe(CRSF_FRAMETYPE_MSP_REQ, kFc, kHandset, 110);
    TEST_ASSERT_TRUE(t.takeResend(150));
    TEST_ASSERT_FALSE(t.takeResend(160));

    t.observe(CRSF_FRAMETYPE_MSP_REQ, kFc, kHandset, 170);
    TEST_ASSERT_FALSE(t.takeResend(180));
}

void test_an_answered_request_never_goes_again()
{
    TrikletMspTraffic t(kOrigin);
    t.sent(100);
    t.observe(CRSF_FRAMETYPE_MSP_WRITE, kFc, kWifi, 110);
    t.answered();
    TEST_ASSERT_FALSE(t.takeResend(150));
}

void test_no_resend_past_the_window()
{
    TrikletMspTraffic t(kOrigin);
    t.sent(100);
    t.observe(CRSF_FRAMETYPE_MSP_REQ, kFc, kHandset, 110);
    TEST_ASSERT_FALSE(t.takeResend(100 + TrikletMspTraffic::kResendWindowMs));
}

void test_another_request_while_idle_is_no_collision()
{
    TrikletMspTraffic t(kOrigin);
    t.sent(100);
    t.answered();
    t.observe(CRSF_FRAMETYPE_MSP_REQ, kFc, kHandset, 110);
    TEST_ASSERT_FALSE(t.takeResend(120));
}

void test_a_reply_to_another_is_no_collision()
{
    TrikletMspTraffic t(kOrigin);
    t.sent(100);
    t.observe(CRSF_FRAMETYPE_MSP_RESP, kHandset, kFc, 120);
    TEST_ASSERT_FALSE(t.takeResend(130));
}

static void sendUnanswered(TrikletMspTraffic &t, uint32_t now)
{
    TEST_ASSERT_TRUE(t.maySend(true, now));
    t.sent(now);
}

static uint32_t spendTheAttempts(TrikletMspTraffic &t)
{
    const uint32_t last = 100 + 300 * (TrikletMspTraffic::kUnansweredAttempts - 1);
    for (uint32_t now = 100; now <= last; now += 300)
    {
        sendUnanswered(t, now);
    }
    return last;
}

void test_unanswered_requests_back_off_after_the_attempts()
{
    TrikletMspTraffic t = heardFc();
    const uint32_t last = spendTheAttempts(t);
    TEST_ASSERT_FALSE(t.maySend(true, last + TrikletMspTraffic::kBackoffMs - 1));
    TEST_ASSERT_TRUE(t.maySend(true, last + TrikletMspTraffic::kBackoffMs));
}

void test_the_back_off_doubles_up_to_its_cap()
{
    TrikletMspTraffic t = heardFc();
    uint32_t now = spendTheAttempts(t);
    const uint32_t waits[] = {1000, 2000, 4000, 8000, 16000, 30000, 30000};
    for (uint32_t wait : waits)
    {
        TEST_ASSERT_FALSE(t.maySend(true, now + wait - 1));
        now += wait;
        sendUnanswered(t, now);
    }
}

void test_answered_requests_never_back_off()
{
    TrikletMspTraffic t = heardFc();
    for (uint32_t now = 100; now < 100 + 10 * TrikletMspTraffic::kUnansweredAttempts; now += 10)
    {
        sendUnanswered(t, now);
        t.answered();
    }
}

void test_an_answer_renews_the_attempts()
{
    TrikletMspTraffic t = heardFc();
    const uint32_t last = spendTheAttempts(t);
    t.answered();
    TEST_ASSERT_TRUE(t.maySend(true, last + 10));
}

void test_an_answer_taken_by_another_renews_the_attempts()
{
    TrikletMspTraffic t = heardFc();
    const uint32_t last = spendTheAttempts(t);
    t.observe(CRSF_FRAMETYPE_MSP_REQ, kFc, kHandset, last + 10);
    TEST_ASSERT_TRUE(t.maySend(true, last + 10 + TrikletMspTraffic::kOtherHoldMs));
}

void test_a_reply_to_another_alone_does_not_renew_the_attempts()
{
    TrikletMspTraffic t = heardFc();
    const uint32_t last = spendTheAttempts(t);
    t.observe(CRSF_FRAMETYPE_MSP_RESP, kHandset, kFc, last + 10);
    TEST_ASSERT_FALSE(t.maySend(true, last + 10 + TrikletMspTraffic::kOtherQuietMs));
}

void test_the_fc_heard_again_renews_the_attempts()
{
    TrikletMspTraffic t = heardFc();
    const uint32_t last = spendTheAttempts(t);
    t.fcHeard(false);
    t.fcHeard(true);
    TEST_ASSERT_TRUE(t.maySend(true, last + 1));
}

void test_the_fc_still_heard_does_not_renew_the_attempts()
{
    TrikletMspTraffic t = heardFc();
    const uint32_t last = spendTheAttempts(t);
    t.fcHeard(true);
    TEST_ASSERT_FALSE(t.maySend(true, last + 1));
}

int main(int argc, char **argv)
{
    UNITY_BEGIN();
    RUN_TEST(test_silent_until_the_fc_is_heard);
    RUN_TEST(test_silent_without_a_team_race_match);
    RUN_TEST(test_another_request_holds);
    RUN_TEST(test_its_reply_ends_the_hold_after_a_quiet_gap);
    RUN_TEST(test_each_reply_chunk_extends_the_gap);
    RUN_TEST(test_own_traffic_never_holds);
    RUN_TEST(test_a_request_to_another_device_does_not_hold);
    RUN_TEST(test_another_write_holds);
    RUN_TEST(test_a_request_taken_by_another_goes_again_once);
    RUN_TEST(test_an_answered_request_never_goes_again);
    RUN_TEST(test_no_resend_past_the_window);
    RUN_TEST(test_another_request_while_idle_is_no_collision);
    RUN_TEST(test_a_reply_to_another_is_no_collision);
    RUN_TEST(test_unanswered_requests_back_off_after_the_attempts);
    RUN_TEST(test_the_back_off_doubles_up_to_its_cap);
    RUN_TEST(test_answered_requests_never_back_off);
    RUN_TEST(test_an_answer_renews_the_attempts);
    RUN_TEST(test_an_answer_taken_by_another_renews_the_attempts);
    RUN_TEST(test_a_reply_to_another_alone_does_not_renew_the_attempts);
    RUN_TEST(test_the_fc_heard_again_renews_the_attempts);
    RUN_TEST(test_the_fc_still_heard_does_not_renew_the_attempts);
    UNITY_END();
    return 0;
}
