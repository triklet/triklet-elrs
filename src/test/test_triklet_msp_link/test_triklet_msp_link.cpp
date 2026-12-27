#include <unity.h>

#include <string.h>

#include "TrikletMspLink.h"
#include "crsf_protocol.h"
#include "msp_ids.h"

CRSFRouter crsfRouter;

static const crsf_addr_e kOrigin = TrikletMspLink::kOrigin;
static const crsf_addr_e kFc = CRSF_ADDRESS_FLIGHT_CONTROLLER;
static const crsf_addr_e kHandset = CRSF_ADDRESS_RADIO_TRANSMITTER;

class MockConnector final : public CRSFConnector
{
public:
    uint32_t forwarded = 0;
    crsf_ext_header_t last{};

    explicit MockConnector(crsf_addr_e forwardsTo) { addDevice(forwardsTo); }

    void forwardMessage(const crsf_header_t *message) override
    {
        if (message->type >= CRSF_FRAMETYPE_DEVICE_PING)
        {
            forwarded++;
            memcpy(&last, message, sizeof(last));
        }
    }
};

static uint32_t clockMs;

static uint32_t fakeNow()
{
    return clockMs;
}

static uint32_t replies;

static void onReply()
{
    replies++;
}

static TrikletMspLink *mspLink;
static MockConnector *fc;
static MockConnector *handset;
static MSP2CROSSFIRE toCrsf;

void setUp()
{
    crsfRouter = CRSFRouter();
    clockMs = 1000;
    replies = 0;
    mspLink = new TrikletMspLink(fakeNow);
    fc = new MockConnector(kFc);
    handset = new MockConnector(kHandset);
    crsfRouter.addConnector(fc);
    crsfRouter.addConnector(handset);
    mspLink->begin(crsfRouter, onReply);
}

void tearDown()
{
    delete mspLink;
    delete fc;
    delete handset;
}

static uint16_t mspFrame(uint8_t *out, char dir, uint16_t command, uint16_t payloadLen)
{
    uint16_t n = 0;
    out[n++] = '$';
    out[n++] = 'X';
    out[n++] = (uint8_t)dir;
    out[n++] = 0;
    out[n++] = (uint8_t)(command & 0xFF);
    out[n++] = (uint8_t)(command >> 8);
    out[n++] = (uint8_t)(payloadLen & 0xFF);
    out[n++] = (uint8_t)(payloadLen >> 8);
    for (uint16_t i = 0; i < payloadLen; i++)
    {
        out[n++] = (uint8_t)(i + 1);
    }
    out[n++] = 0;
    return n;
}

static void flightMode(const char *mode)
{
    uint8_t buf[CRSF_MAX_PACKET_LEN] = {};
    auto *frame = (crsf_header_t *)buf;
    const uint8_t len = (uint8_t)(strlen(mode) + 1);
    memcpy(frame->payload, mode, len);
    crsfRouter.SetHeaderAndCrc(frame, CRSF_FRAMETYPE_FLIGHT_MODE, CRSF_FRAME_SIZE(len));
    crsfRouter.processMessage(fc, frame);
}

static void openLink()
{
    flightMode("ACRO");
    mspLink->pump(clockMs, true);
}

static bool writeRequest(uint16_t command)
{
    uint8_t buf[16];
    return mspLink->write(buf, (uint8_t)mspFrame(buf, '<', command, 0));
}

static void handsetRequest()
{
    uint8_t buf[16];
    toCrsf.parse(handset, buf, mspFrame(buf, '<', MSP_API_VERSION, 0), kHandset, kFc);
}

static void fcReply(crsf_addr_e to, uint16_t payloadLen)
{
    uint8_t buf[512];
    toCrsf.parse(fc, buf, mspFrame(buf, '>', MSP_API_VERSION, payloadLen), kFc, to);
}

void test_a_write_while_closed_is_refused()
{
    TEST_ASSERT_FALSE(writeRequest(MSP_API_VERSION));
    mspLink->pump(clockMs, true);
    TEST_ASSERT_FALSE(writeRequest(MSP_API_VERSION));
    TEST_ASSERT_EQUAL_UINT32(0, fc->forwarded);
}

void test_a_write_without_team_race_match_is_refused()
{
    flightMode("ACRO");
    mspLink->pump(clockMs, false);
    TEST_ASSERT_FALSE(writeRequest(MSP_API_VERSION));
}

void test_a_frame_off_the_allow_list_is_refused()
{
    openLink();
    TEST_ASSERT_FALSE(writeRequest(100));
    mspLink->pump(clockMs, true);
    TEST_ASSERT_EQUAL_UINT32(0, fc->forwarded);
}

void test_an_allowed_write_goes_to_the_fc_once()
{
    openLink();
    TEST_ASSERT_TRUE(writeRequest(MSP_API_VERSION));
    TEST_ASSERT_FALSE(writeRequest(MSP_API_VERSION));
    mspLink->pump(clockMs, true);
    TEST_ASSERT_EQUAL_UINT32(1, fc->forwarded);
    TEST_ASSERT_EQUAL_UINT8(CRSF_FRAMETYPE_MSP_REQ, fc->last.type);
    TEST_ASSERT_EQUAL_UINT8(kOrigin, fc->last.orig_addr);
    TEST_ASSERT_EQUAL_UINT8(kFc, fc->last.dest_addr);
    TEST_ASSERT_EQUAL_UINT32(0, handset->forwarded);

    mspLink->pump(clockMs, true);
    TEST_ASSERT_EQUAL_UINT32(1, fc->forwarded);
}

void test_a_request_queued_before_the_traffic_closed_is_dropped()
{
    openLink();
    TEST_ASSERT_TRUE(writeRequest(MSP_API_VERSION));
    mspLink->pump(clockMs, false);
    TEST_ASSERT_EQUAL_UINT32(0, fc->forwarded);
    mspLink->pump(clockMs, true);
    TEST_ASSERT_EQUAL_UINT32(0, fc->forwarded);
}

void test_a_request_taken_by_another_goes_again_once_its_reply_is_quiet()
{
    openLink();
    TEST_ASSERT_TRUE(writeRequest(MSP_API_VERSION));
    mspLink->pump(clockMs, true);
    TEST_ASSERT_EQUAL_UINT32(1, fc->forwarded);

    clockMs += 10;
    handsetRequest();
    clockMs += 10;
    fcReply(kHandset, 0);
    TEST_ASSERT_EQUAL_UINT32(1, handset->forwarded);

    clockMs += TrikletMspTraffic::kOtherQuietMs - 1;
    mspLink->pump(clockMs, true);
    TEST_ASSERT_EQUAL_UINT32(2, fc->forwarded);

    clockMs += 1;
    mspLink->pump(clockMs, true);
    TEST_ASSERT_EQUAL_UINT32(3, fc->forwarded);
    TEST_ASSERT_EQUAL_UINT8(kOrigin, fc->last.orig_addr);

    mspLink->pump(clockMs, true);
    TEST_ASSERT_EQUAL_UINT32(3, fc->forwarded);
    TEST_ASSERT_EQUAL_UINT32(0, replies);
}

void test_no_resend_once_the_window_has_passed()
{
    openLink();
    TEST_ASSERT_TRUE(writeRequest(MSP_API_VERSION));
    mspLink->pump(clockMs, true);
    handsetRequest();
    TEST_ASSERT_EQUAL_UINT32(2, fc->forwarded);

    clockMs += TrikletMspTraffic::kOtherHoldMs;
    flightMode("ACRO");
    mspLink->pump(clockMs, true);
    TEST_ASSERT_EQUAL_UINT32(2, fc->forwarded);
}

void test_a_reply_reaches_read_in_chunks()
{
    openLink();
    TEST_ASSERT_TRUE(writeRequest(MSP_API_VERSION));
    mspLink->pump(clockMs, true);

    const uint16_t payloadLen = 100;
    fcReply(kOrigin, payloadLen);
    TEST_ASSERT_EQUAL_UINT32(1, replies);
    TEST_ASSERT_EQUAL_UINT32(0, handset->forwarded);

    uint8_t expected[512];
    const uint16_t frameLen = mspFrame(expected, '>', MSP_API_VERSION, payloadLen);
    uint8_t got[512];
    uint16_t n = 0;
    uint8_t chunk;
    while ((chunk = mspLink->read(got + n, 7)) != 0)
    {
        n += chunk;
    }
    TEST_ASSERT_EQUAL_UINT16(frameLen, n);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(expected, got, frameLen - 1);
    TEST_ASSERT_EQUAL_UINT8(0, mspLink->read(got, 7));
}

void test_a_reply_longer_than_255_bytes_is_dropped()
{
    openLink();
    fcReply(kOrigin, 300);
    TEST_ASSERT_EQUAL_UINT32(0, replies);
    uint8_t got[16];
    TEST_ASSERT_EQUAL_UINT8(0, mspLink->read(got, sizeof(got)));
}

void test_a_reply_renews_the_attempts()
{
    openLink();
    for (uint32_t i = 0; i < TrikletMspTraffic::kUnansweredAttempts; i++)
    {
        TEST_ASSERT_TRUE(writeRequest(MSP_API_VERSION));
        mspLink->pump(clockMs, true);
    }
    TEST_ASSERT_EQUAL_UINT32(TrikletMspTraffic::kUnansweredAttempts, fc->forwarded);
    mspLink->pump(clockMs, true);
    TEST_ASSERT_FALSE(writeRequest(MSP_API_VERSION));

    fcReply(kOrigin, 4);
    mspLink->pump(clockMs, true);
    TEST_ASSERT_TRUE(writeRequest(MSP_API_VERSION));
}

void test_flight_mode_frames_are_counted_and_taken_once()
{
    TrikletFlightMode mode;
    TEST_ASSERT_FALSE(mspLink->takeFlightMode(mode));
    TEST_ASSERT_EQUAL_UINT32(0, mspLink->fcFrames());

    flightMode("ACRO*");
    TEST_ASSERT_EQUAL_UINT32(1, mspLink->fcFrames());
    TEST_ASSERT_TRUE(mspLink->takeFlightMode(mode));
    TEST_ASSERT_TRUE(mode.betaflightDisarmed);
    TEST_ASSERT_FALSE(mode.inavDisarmed);
    TEST_ASSERT_FALSE(mspLink->takeFlightMode(mode));

    flightMode("OK");
    TEST_ASSERT_EQUAL_UINT32(2, mspLink->fcFrames());
    TEST_ASSERT_TRUE(mspLink->takeFlightMode(mode));
    TEST_ASSERT_FALSE(mode.betaflightDisarmed);
    TEST_ASSERT_TRUE(mode.inavDisarmed);
    TEST_ASSERT_FALSE(mspLink->takeFlightMode(mode));

    flightMode("ACRO");
    flightMode("ANGL*");
    TEST_ASSERT_TRUE(mspLink->takeFlightMode(mode));
    TEST_ASSERT_TRUE(mode.betaflightDisarmed);
    TEST_ASSERT_FALSE(mspLink->takeFlightMode(mode));
}

void test_other_fc_frames_count_without_a_flight_mode()
{
    fcReply(kHandset, 0);
    TEST_ASSERT_EQUAL_UINT32(1, mspLink->fcFrames());
    TrikletFlightMode mode;
    TEST_ASSERT_FALSE(mspLink->takeFlightMode(mode));

    handsetRequest();
    TEST_ASSERT_EQUAL_UINT32(1, mspLink->fcFrames());
}

void test_armed_on_loop_follows_the_flight_mode()
{
    TEST_ASSERT_TRUE(mspLink->armedOnLoop(TrikletFc::Betaflight, false, clockMs));
    TEST_ASSERT_FALSE(mspLink->armedOnLoop(TrikletFc::None, false, clockMs));

    flightMode("ACRO*");
    TEST_ASSERT_FALSE(mspLink->armedOnLoop(TrikletFc::Betaflight, true, clockMs));
    TEST_ASSERT_TRUE(mspLink->armedOnLoop(TrikletFc::Inav, false, clockMs));
    TEST_ASSERT_TRUE(mspLink->armedOnLoop(TrikletFc::None, true, clockMs));

    TEST_ASSERT_FALSE(mspLink->armedOnLoop(TrikletFc::Betaflight, false, clockMs + TrikletArmedNow::kStaleMs));
    TEST_ASSERT_TRUE(mspLink->armedOnLoop(TrikletFc::Betaflight, false, clockMs + TrikletArmedNow::kStaleMs + 1));
}

int main(int, char **)
{
    UNITY_BEGIN();
    RUN_TEST(test_a_write_while_closed_is_refused);
    RUN_TEST(test_a_write_without_team_race_match_is_refused);
    RUN_TEST(test_a_frame_off_the_allow_list_is_refused);
    RUN_TEST(test_an_allowed_write_goes_to_the_fc_once);
    RUN_TEST(test_a_request_queued_before_the_traffic_closed_is_dropped);
    RUN_TEST(test_a_request_taken_by_another_goes_again_once_its_reply_is_quiet);
    RUN_TEST(test_no_resend_once_the_window_has_passed);
    RUN_TEST(test_a_reply_reaches_read_in_chunks);
    RUN_TEST(test_a_reply_longer_than_255_bytes_is_dropped);
    RUN_TEST(test_a_reply_renews_the_attempts);
    RUN_TEST(test_flight_mode_frames_are_counted_and_taken_once);
    RUN_TEST(test_other_fc_frames_count_without_a_flight_mode);
    RUN_TEST(test_armed_on_loop_follows_the_flight_mode);
    return UNITY_END();
}
