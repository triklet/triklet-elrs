#include <string.h>
#include <unity.h>

#include "TrikletIdentify.h"

void setUp() {}

void tearDown() {}

static const uint8_t kAux = 12;
static const uint32_t kSampleMs = 20;

struct Rig
{
    TrikletIdentify id;
    uint32_t t = 0;
    uint16_t aux[kAux];

    Rig()
    {
        for (uint8_t i = 0; i < kAux; i++)
            aux[i] = 1000;
    }

    ControlSample sample() const
    {
        ControlSample s;
        s.valid = true;
        s.epoch = 1;
        s.count = (uint8_t)(ControlSample::kFirstAuxIndex + kAux);
        for (uint8_t i = 0; i < ControlSample::kFirstAuxIndex; i++)
            s.values[i] = 1500;
        for (uint8_t i = 0; i < kAux; i++)
            s.values[ControlSample::kFirstAuxIndex + i] = aux[i];
        return s;
    }

    void run(uint32_t ms, bool ask = true, ControlAction a = ControlAction::Record)
    {
        const uint32_t end = t + ms;
        while (t < end)
        {
            t += kSampleMs;
            id.update(sample(), t);
            if (ask && t % TrikletIdentify::kPollMs == 0)
                (void)id.onCommand(a, TrikletStep::Query, t);
        }
    }

    TrikletSaveReply ask(ControlAction a = ControlAction::Record)
    {
        return id.onCommand(a, TrikletStep::Query, t);
    }
};

void test_a_click_counts_down_from_fifteen()
{
    Rig r;
    TrikletSaveReply rep = r.id.onCommand(ControlAction::Record, TrikletStep::Click, 0);
    TEST_ASSERT_EQUAL((int)TrikletStep::Executing, (int)rep.step);
    TEST_ASSERT_EQUAL_STRING("Move switch 15s", rep.text);
    TEST_ASSERT_TRUE(r.id.active());
    r.run(2000);
    TEST_ASSERT_EQUAL_STRING("Move switch 13s", r.ask().text);
}

void test_a_moved_switch_is_found_and_named()
{
    Rig r;
    (void)r.id.onCommand(ControlAction::Mode, TrikletStep::Click, 0);
    r.run(1000, true, ControlAction::Mode);
    r.aux[2] = 2000;
    r.run(1000, true, ControlAction::Mode);
    const TrikletSaveReply rep = r.ask(ControlAction::Mode);
    TEST_ASSERT_EQUAL((int)TrikletStep::Executing, (int)rep.step);
    TEST_ASSERT_EQUAL_STRING("Found AUX3", rep.text);
    TEST_ASSERT_FALSE(r.id.active());

    r.run(4000, true, ControlAction::Mode);
    TEST_ASSERT_EQUAL_STRING("Found AUX3", r.ask(ControlAction::Mode).text);
    TEST_ASSERT_EQUAL((int)TrikletStep::Idle, (int)r.id.onCommand(ControlAction::Mode, TrikletStep::Cancel, r.t).step);
    TEST_ASSERT_EQUAL((int)TrikletStep::Idle, (int)r.ask(ControlAction::Mode).step);
}

void test_the_lease_survives_two_lost_asks_and_ends_on_the_third()
{
    Rig r;
    (void)r.id.onCommand(ControlAction::Record, TrikletStep::Click, 0);
    r.run(TrikletIdentify::kLeaseMs, false);
    TEST_ASSERT_TRUE(r.id.active());
    TEST_ASSERT_EQUAL((int)TrikletStep::Executing, (int)r.ask().step);

    r.run(TrikletIdentify::kLeaseMs, false);
    TEST_ASSERT_TRUE(r.id.active());
    r.run(kSampleMs, false);
    TEST_ASSERT_FALSE(r.id.active());
    TEST_ASSERT_EQUAL((int)TrikletStep::Idle, (int)r.ask().step);
}

void test_nothing_moved_in_fifteen_seconds_is_no_movement()
{
    Rig r;
    (void)r.id.onCommand(ControlAction::Record, TrikletStep::Click, 0);
    r.run(14000);
    TEST_ASSERT_TRUE(r.id.active());
    r.run(2000);
    TEST_ASSERT_EQUAL_STRING("No movement", r.ask().text);
}

void test_two_moved_are_named_and_nothing_is_found()
{
    Rig r;
    (void)r.id.onCommand(ControlAction::Record, TrikletStep::Click, 0);
    r.run(1000);
    r.aux[1] = 2000;
    r.aux[4] = 2000;
    r.run(100, false);
    TEST_ASSERT_EQUAL_STRING("Moved AUX2,5", r.ask().text);
}

void test_another_actions_ask_is_not_answered()
{
    Rig r;
    (void)r.id.onCommand(ControlAction::Record, TrikletStep::Click, 0);
    TEST_ASSERT_EQUAL((int)TrikletStep::Idle, (int)r.ask(ControlAction::SwitchCamera).step);
    TEST_ASSERT_TRUE(r.id.active());
}

void test_a_click_on_another_action_restarts_for_it()
{
    Rig r;
    (void)r.id.onCommand(ControlAction::Record, TrikletStep::Click, 0);
    r.run(4000);
    (void)r.id.onCommand(ControlAction::Mode, TrikletStep::Click, r.t);
    TEST_ASSERT_EQUAL_STRING("Move switch 15s", r.ask(ControlAction::Mode).text);
    TEST_ASSERT_EQUAL((int)TrikletStep::Idle, (int)r.ask(ControlAction::Record).step);
}

void test_every_text_fits()
{
    Rig r;
    (void)r.id.onCommand(ControlAction::Record, TrikletStep::Click, 0);
    r.run(1000);
    for (uint8_t i = 0; i < kAux; i++)
        r.aux[i] = 2000;
    r.run(100, false);
    const TrikletSaveReply rep = r.ask();
    TEST_ASSERT_TRUE(strlen(rep.text) <= TrikletSave::kTextChars);
    TEST_ASSERT_EQUAL(0, strncmp(rep.text, "Moved AUX1,2,3", 14));

    Rig f;
    (void)f.id.onCommand(ControlAction::Record, TrikletStep::Click, 0);
    f.run(1000);
    f.aux[11] = 2000;
    f.run(1000);
    TEST_ASSERT_EQUAL_STRING("Found AUX12", f.ask().text);
    TEST_ASSERT_TRUE(strlen(f.ask().text) <= TrikletSave::kTextChars);
}

int main()
{
    UNITY_BEGIN();
    RUN_TEST(test_a_click_counts_down_from_fifteen);
    RUN_TEST(test_a_moved_switch_is_found_and_named);
    RUN_TEST(test_the_lease_survives_two_lost_asks_and_ends_on_the_third);
    RUN_TEST(test_nothing_moved_in_fifteen_seconds_is_no_movement);
    RUN_TEST(test_two_moved_are_named_and_nothing_is_found);
    RUN_TEST(test_another_actions_ask_is_not_answered);
    RUN_TEST(test_a_click_on_another_action_restarts_for_it);
    RUN_TEST(test_every_text_fits);
    return UNITY_END();
}
