#include <unity.h>

#include "TrikletSources.h"

void setUp() {}

void tearDown() {}

static const uint32_t kBoundMs = 2000;

static ControlSample sample(bool valid)
{
    ControlSample s;
    s.valid = valid;
    s.count = valid ? 8 : 0;
    return s;
}

static TrikletFlightMode mode(bool bfDisarmed, bool inavDisarmed)
{
    TrikletFlightMode m;
    m.betaflightDisarmed = bfDisarmed;
    m.inavDisarmed = inavDisarmed;
    return m;
}

void test_the_gate_is_open_while_its_last_sample_was_valid()
{
    TrikletGate g;
    TEST_ASSERT_FALSE(g.qualified());
    g.offer(sample(true));
    TEST_ASSERT_TRUE(g.qualified());
    g.offer(sample(false));
    TEST_ASSERT_FALSE(g.qualified());
}

void test_the_gate_gives_each_sample_once()
{
    TrikletGate g;
    ControlSample s;
    TEST_ASSERT_FALSE(g.takeSample(s));
    g.offer(sample(true));
    TEST_ASSERT_TRUE(g.takeSample(s));
    TEST_ASSERT_TRUE(s.valid);
    TEST_ASSERT_FALSE(g.takeSample(s));
}

void test_a_frame_after_the_request_answers_it()
{
    TrikletArmedReader r;
    r.requestArmedReading(kBoundMs);
    r.heard(mode(true, false), false);

    ArmedReading a = ArmedReading::Unknown;
    TEST_ASSERT_TRUE(r.takeArmedReading(a));
    TEST_ASSERT_EQUAL(ArmedReading::Disarmed, a);
    TEST_ASSERT_FALSE_MESSAGE(r.takeArmedReading(a), "one request gave two readings");
}

void test_the_identified_firmwares_rule_reads_the_frame()
{
    TrikletArmedReader r;
    r.requestArmedReading(kBoundMs);
    r.heard(mode(true, false), true);

    ArmedReading a = ArmedReading::Unknown;
    TEST_ASSERT_TRUE(r.takeArmedReading(a));
    TEST_ASSERT_EQUAL(ArmedReading::Armed, a);
}

void test_a_frame_from_before_the_request_does_not_answer_it()
{
    TrikletArmedReader r;
    r.heard(mode(true, true), false);
    r.requestArmedReading(kBoundMs);
    r.update(100);

    ArmedReading a = ArmedReading::Unknown;
    TEST_ASSERT_FALSE(r.takeArmedReading(a));
}

void test_no_frame_by_the_deadline_reads_armed()
{
    TrikletArmedReader r;
    r.requestArmedReading(kBoundMs);
    r.update(kBoundMs - 1);

    ArmedReading a = ArmedReading::Unknown;
    TEST_ASSERT_FALSE(r.takeArmedReading(a));
    r.update(kBoundMs);
    TEST_ASSERT_TRUE(r.takeArmedReading(a));
    TEST_ASSERT_EQUAL(ArmedReading::Armed, a);
}

void test_a_frame_after_the_reading_does_not_change_it()
{
    TrikletArmedReader r;
    r.requestArmedReading(kBoundMs);
    r.heard(mode(true, true), false);
    r.heard(mode(false, false), false);

    ArmedReading a = ArmedReading::Unknown;
    TEST_ASSERT_TRUE(r.takeArmedReading(a));
    TEST_ASSERT_EQUAL(ArmedReading::Disarmed, a);
}

void test_a_retired_request_gives_nothing()
{
    TrikletArmedReader r;
    r.requestArmedReading(kBoundMs);
    r.heard(mode(true, true), false);
    r.retireArmedReading();

    ArmedReading a = ArmedReading::Unknown;
    TEST_ASSERT_FALSE(r.takeArmedReading(a));
    r.update(kBoundMs);
    TEST_ASSERT_FALSE(r.takeArmedReading(a));
}

void test_nothing_is_read_without_a_request()
{
    TrikletArmedReader r;
    r.heard(mode(true, true), false);
    r.update(kBoundMs);

    ArmedReading a = ArmedReading::Unknown;
    TEST_ASSERT_FALSE(r.takeArmedReading(a));
}

void test_an_fc_never_heard_is_silent_past_the_bound()
{
    TrikletPresence p;
    p.observe(0, 0);
    TEST_ASSERT_FALSE(p.silent(TrikletPresence::kSilentMs));
    p.observe(0, 10000);
    TEST_ASSERT_TRUE(p.silent(10000));
}

void test_an_fc_is_heard_only_once_a_frame_arrives()
{
    TrikletPresence p;
    p.observe(0, 0);
    p.observe(0, 500);
    TEST_ASSERT_FALSE(p.heard());
    TEST_ASSERT_FALSE(p.present(500));
    p.observe(1, 600);
    TEST_ASSERT_TRUE(p.heard());
    TEST_ASSERT_TRUE(p.present(600));
    TEST_ASSERT_FALSE(p.present(600 + TrikletPresence::kSilentMs + 1));
}

void test_a_heard_fc_is_silent_only_past_the_bound()
{
    TrikletPresence p;
    p.observe(1, 1000);
    TEST_ASSERT_FALSE(p.silent(1000));
    TEST_ASSERT_FALSE(p.silent(1000 + TrikletPresence::kSilentMs));
    TEST_ASSERT_TRUE(p.silent(1001 + TrikletPresence::kSilentMs));
}

void test_a_frame_heard_again_ends_the_silence()
{
    TrikletPresence p;
    p.observe(1, 0);
    p.observe(1, 2000);
    TEST_ASSERT_TRUE(p.silent(2000));
    p.observe(2, 3000);
    TEST_ASSERT_FALSE(p.silent(3000));
    TEST_ASSERT_TRUE(p.silent(5000));
}

void test_an_unchanged_count_is_no_frame()
{
    TrikletPresence p;
    p.observe(7, 0);
    p.observe(7, 900);
    p.observe(7, 1800);
    TEST_ASSERT_TRUE(p.silent(1800));
}

int main(int argc, char **argv)
{
    UNITY_BEGIN();
    RUN_TEST(test_the_gate_is_open_while_its_last_sample_was_valid);
    RUN_TEST(test_the_gate_gives_each_sample_once);
    RUN_TEST(test_a_frame_after_the_request_answers_it);
    RUN_TEST(test_the_identified_firmwares_rule_reads_the_frame);
    RUN_TEST(test_a_frame_from_before_the_request_does_not_answer_it);
    RUN_TEST(test_no_frame_by_the_deadline_reads_armed);
    RUN_TEST(test_a_frame_after_the_reading_does_not_change_it);
    RUN_TEST(test_a_retired_request_gives_nothing);
    RUN_TEST(test_nothing_is_read_without_a_request);
    RUN_TEST(test_an_fc_never_heard_is_silent_past_the_bound);
    RUN_TEST(test_an_fc_is_heard_only_once_a_frame_arrives);
    RUN_TEST(test_a_heard_fc_is_silent_only_past_the_bound);
    RUN_TEST(test_a_frame_heard_again_ends_the_silence);
    RUN_TEST(test_an_unchanged_count_is_no_frame);
    UNITY_END();
    return 0;
}
