#include <unity.h>

#include "TrikletStop.h"

static uint32_t clockMs;
static uint32_t parkAtMs;
static bool parkRequested;
static bool centralParks;
static uint32_t centralGivenMs;
static int centralCalls;

static void requestPark()
{
    parkRequested = true;
}
static bool loopParked()
{
    return parkRequested && clockMs >= parkAtMs;
}
static uint32_t nowMs()
{
    return clockMs;
}
static void pause()
{
    clockMs++;
}
static bool stopCentral(uint32_t leftMs)
{
    centralCalls++;
    centralGivenMs = leftMs;
    return centralParks;
}

static const TrikletStopActs acts = {requestPark, loopParked, nowMs, pause, stopCentral};

void setUp()
{
    clockMs = 1000;
    parkAtMs = 0;
    parkRequested = false;
    centralParks = true;
    centralGivenMs = 0;
    centralCalls = 0;
}

void tearDown() {}

void test_both_parked_stops_the_stack()
{
    TrikletStopper s(acts);
    TEST_ASSERT_TRUE(s.stop(500) == TrikletStopResult::Stopped);
    TEST_ASSERT_TRUE(parkRequested);
    TEST_ASSERT_EQUAL_INT(1, centralCalls);
}

void test_the_central_gets_what_is_left_of_the_bound()
{
    parkAtMs = 1100;
    TrikletStopper s(acts);
    TEST_ASSERT_TRUE(s.stop(500) == TrikletStopResult::Stopped);
    TEST_ASSERT_EQUAL_UINT32(400, centralGivenMs);
}

void test_a_loop_that_does_not_park_leaves_the_stack_up()
{
    parkAtMs = 5000;
    TrikletStopper s(acts);
    TEST_ASSERT_TRUE(s.stop(500) == TrikletStopResult::LoopNotParked);
    TEST_ASSERT_EQUAL_INT(0, centralCalls);
    TEST_ASSERT_EQUAL_UINT32(1500, clockMs);
}

void test_a_worker_that_does_not_park_is_said()
{
    centralParks = false;
    TrikletStopper s(acts);
    TEST_ASSERT_TRUE(s.stop(500) == TrikletStopResult::CentralNotParked);
}

void test_a_second_stop_answers_with_the_first_result()
{
    TrikletStopper s(acts);
    TEST_ASSERT_TRUE(s.stop(500) == TrikletStopResult::Stopped);
    centralParks = false;
    TEST_ASSERT_TRUE(s.stop(3000) == TrikletStopResult::Stopped);
    TEST_ASSERT_EQUAL_INT(1, centralCalls);
}

int main(int argc, char **argv)
{
    UNITY_BEGIN();
    RUN_TEST(test_both_parked_stops_the_stack);
    RUN_TEST(test_the_central_gets_what_is_left_of_the_bound);
    RUN_TEST(test_a_loop_that_does_not_park_leaves_the_stack_up);
    RUN_TEST(test_a_worker_that_does_not_park_is_said);
    RUN_TEST(test_a_second_stop_answers_with_the_first_result);
    UNITY_END();
    return 0;
}
