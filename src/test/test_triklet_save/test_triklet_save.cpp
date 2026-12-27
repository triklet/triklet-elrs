#include <string.h>
#include <unity.h>

#include "TrikletSave.h"
#include "TrikletStagedEdits.h"

void setUp() {}

void tearDown() {}

static TrikletSaveFacts facts(uint8_t pending, const char *item = "Rec AUX5", bool armed = false)
{
    TrikletSaveFacts f;
    f.pending = pending;
    f.firstItem = item;
    f.armed = armed;
    f.verdict = Verdict();
    return f;
}

static CommitResult ok()
{
    return CommitResult(CommitStatus::Ok, Verdict());
}

static void confirm(TrikletSave &s, uint32_t now)
{
    TEST_ASSERT_EQUAL((int)TrikletStep::AskConfirm, (int)s.onCommand(TrikletStep::Click, facts(3), now).step);
    const TrikletSaveReply r = s.onCommand(TrikletStep::Confirmed, facts(3), now);
    TEST_ASSERT_EQUAL((int)TrikletStep::Executing, (int)r.step);
    TEST_ASSERT_EQUAL_STRING("Saving", r.text);
}

void test_nothing_pending_is_held_and_never_due()
{
    TrikletSave s;
    const TrikletSaveReply r = s.onCommand(TrikletStep::Click, facts(0), 0);
    TEST_ASSERT_EQUAL((int)TrikletStep::Executing, (int)r.step);
    TEST_ASSERT_EQUAL_STRING("Nothing to save", r.text);
    TEST_ASSERT_FALSE(s.due(10000));
    TEST_ASSERT_EQUAL_STRING("Nothing to save", s.onCommand(TrikletStep::Query, facts(0), 2000).text);
}

void test_armed_at_the_click_is_refused()
{
    TrikletSave s;
    const TrikletSaveReply r = s.onCommand(TrikletStep::Click, facts(2, "Rec AUX5", true), 0);
    TEST_ASSERT_EQUAL((int)TrikletStep::Executing, (int)r.step);
    TEST_ASSERT_EQUAL_STRING("Refused: armed", r.text);
    TEST_ASSERT_FALSE(s.due(10000));
    TEST_ASSERT_EQUAL_UINT16(1, s.counts().refusedArmed);
}

void test_an_invalid_document_names_its_field()
{
    TrikletSave s;
    TrikletSaveFacts f = facts(1);
    f.verdict.ok = false;
    f.verdict.field = ConfigField::RecordControl;
    TEST_ASSERT_EQUAL_STRING("Refused: Rec", s.onCommand(TrikletStep::Click, f, 0).text);
    f.verdict.field = ConfigField::EnabledModes;
    TEST_ASSERT_EQUAL_STRING("Refused: config", s.onCommand(TrikletStep::Click, f, 0).text);
}

void test_the_confirm_names_the_count_and_the_first_item()
{
    TrikletSave s;
    TrikletSaveReply r = s.onCommand(TrikletStep::Click, facts(3, "Rec AUX5"), 0);
    TEST_ASSERT_EQUAL((int)TrikletStep::AskConfirm, (int)r.step);
    TEST_ASSERT_EQUAL_STRING("Save 3: Rec AUX5..", r.text);
    r = s.onCommand(TrikletStep::Click, facts(1, "OSD Off"), 0);
    TEST_ASSERT_EQUAL_STRING("Save 1: OSD Off", r.text);
}

void test_a_confirmed_save_is_due_after_its_delay()
{
    TrikletSave s;
    confirm(s, 1000);
    TEST_ASSERT_FALSE(s.due(1000 + TrikletSave::kDueAfterMs - 1));
    TEST_ASSERT_TRUE(s.due(1000 + TrikletSave::kDueAfterMs));
}

void test_the_window_writes_once_and_holds_the_result()
{
    TrikletSave s;
    confirm(s, 0);
    TEST_ASSERT_TRUE(s.mayWrite(false, true, false, 300));
    s.finished(ok(), false);
    TEST_ASSERT_FALSE(s.due(400));
    TEST_ASSERT_FALSE(s.mayWrite(false, true, false, 400));
    const TrikletSaveReply r = s.onCommand(TrikletStep::Query, facts(0), 2000);
    TEST_ASSERT_EQUAL((int)TrikletStep::Executing, (int)r.step);
    TEST_ASSERT_EQUAL_STRING("Saved", r.text);
    TEST_ASSERT_EQUAL_UINT16(1, s.counts().run);
}

void test_a_bridge_change_asks_for_a_power_cycle()
{
    TrikletSave s;
    confirm(s, 0);
    TEST_ASSERT_TRUE(s.mayWrite(false, true, false, 300));
    s.finished(ok(), true);
    TEST_ASSERT_EQUAL_STRING("Saved. Repower RX", s.onCommand(TrikletStep::Query, facts(0), 2000).text);
}

void test_a_storage_error_is_shown()
{
    TrikletSave s;
    confirm(s, 0);
    TEST_ASSERT_TRUE(s.mayWrite(false, true, false, 300));
    s.finished(CommitResult(CommitStatus::StorageError, Verdict()), false);
    TEST_ASSERT_EQUAL_STRING("Not saved: store", s.onCommand(TrikletStep::Query, facts(3), 2000).text);
}

void test_arming_before_the_window_drops_the_save()
{
    TrikletSave s;
    confirm(s, 0);
    s.expire(true, 100);
    TEST_ASSERT_FALSE(s.due(300));
    TEST_ASSERT_EQUAL_STRING("Refused: armed", s.onCommand(TrikletStep::Query, facts(3), 300).text);
}

void test_an_armed_due_save_wants_no_window_and_is_refused_once()
{
    TrikletSave s;
    confirm(s, 0);
    TEST_ASSERT_TRUE(s.due(300));
    TEST_ASSERT_FALSE(s.wantsWindow(true, 300));
    TEST_ASSERT_TRUE(s.wantsWindow(false, 300));
    s.expire(true, 300);
    TEST_ASSERT_EQUAL_STRING("Refused: armed", s.onCommand(TrikletStep::Query, facts(3), 300).text);
    TEST_ASSERT_EQUAL_UINT16(1, s.counts().refusedArmed);
    TEST_ASSERT_FALSE(s.wantsWindow(false, 400));
    s.expire(true, 400);
    TEST_ASSERT_EQUAL_UINT16(1, s.counts().refusedArmed);
}

void test_arming_seen_in_the_window_refuses_the_write()
{
    TrikletSave s;
    confirm(s, 0);
    TEST_ASSERT_FALSE(s.mayWrite(true, true, false, 300));
    TEST_ASSERT_EQUAL_STRING("Refused: armed", s.onCommand(TrikletStep::Query, facts(3), 300).text);
    TEST_ASSERT_EQUAL_UINT16(0, s.counts().run);
}

void test_the_window_refuses_with_the_link_up_or_the_timer_running()
{
    TrikletSave s;
    confirm(s, 0);
    TEST_ASSERT_FALSE(s.mayWrite(false, false, false, 300));
    TEST_ASSERT_EQUAL_STRING("Not saved: link", s.onCommand(TrikletStep::Query, facts(3), 300).text);

    TrikletSave t;
    confirm(t, 0);
    TEST_ASSERT_FALSE(t.mayWrite(false, true, true, 300));
    TEST_ASSERT_EQUAL_UINT16(1, t.counts().refusedWindow);
}

void test_a_window_with_no_save_due_writes_nothing()
{
    TrikletSave s;
    TEST_ASSERT_FALSE(s.mayWrite(false, true, false, 300));
    TEST_ASSERT_EQUAL_UINT16(0, s.counts().refusedWindow);
    confirm(s, 0);
    TEST_ASSERT_FALSE(s.mayWrite(false, true, false, TrikletSave::kDueAfterMs - 1));
}

void test_a_save_no_window_takes_expires()
{
    TrikletSave s;
    confirm(s, 0);
    s.expire(false, TrikletSave::kExpireMs);
    TEST_ASSERT_TRUE(s.due(TrikletSave::kExpireMs));
    s.expire(false, TrikletSave::kExpireMs + 1);
    TEST_ASSERT_FALSE(s.due(TrikletSave::kExpireMs + 1));
    TEST_ASSERT_EQUAL_UINT16(1, s.counts().expired);
}

void test_a_confirm_rechecks_the_staging_and_the_craft()
{
    TrikletSave s;
    (void)s.onCommand(TrikletStep::Click, facts(2), 0);
    TrikletSaveReply r = s.onCommand(TrikletStep::Confirmed, facts(2, "Rec AUX5", true), 10);
    TEST_ASSERT_EQUAL_STRING("Refused: armed", r.text);
    TEST_ASSERT_FALSE(s.due(1000));

    (void)s.onCommand(TrikletStep::Click, facts(2), 0);
    r = s.onCommand(TrikletStep::Confirmed, facts(0), 10);
    TEST_ASSERT_EQUAL_STRING("Nothing to save", r.text);
    TEST_ASSERT_FALSE(s.due(1000));
}

void test_a_confirm_without_a_click_does_nothing()
{
    TrikletSave s;
    TEST_ASSERT_EQUAL((int)TrikletStep::Idle, (int)s.onCommand(TrikletStep::Confirmed, facts(2), 0).step);
    TEST_ASSERT_FALSE(s.due(1000));
}

void test_rtn_closes_an_outcome_but_not_a_confirmed_save()
{
    TrikletSave s;
    (void)s.onCommand(TrikletStep::Click, facts(0), 0);
    TEST_ASSERT_EQUAL((int)TrikletStep::Idle, (int)s.onCommand(TrikletStep::Cancel, facts(0), 0).step);
    TEST_ASSERT_EQUAL((int)TrikletStep::Idle, (int)s.onCommand(TrikletStep::Query, facts(0), 0).step);

    confirm(s, 0);
    TEST_ASSERT_EQUAL((int)TrikletStep::Idle, (int)s.onCommand(TrikletStep::Cancel, facts(3), 50).step);
    TEST_ASSERT_TRUE(s.due(300));
}

void test_a_cancelled_confirm_then_a_click_asks_again()
{
    TrikletSave s;
    (void)s.onCommand(TrikletStep::Click, facts(2), 0);
    const TrikletSaveReply r = s.onCommand(TrikletStep::Click, facts(1, "OSD On"), 5000);
    TEST_ASSERT_EQUAL((int)TrikletStep::AskConfirm, (int)r.step);
    TEST_ASSERT_EQUAL_STRING("Save 1: OSD On", r.text);
}

void test_a_click_while_saving_shows_saving()
{
    TrikletSave s;
    confirm(s, 0);
    TEST_ASSERT_EQUAL_STRING("Saving", s.onCommand(TrikletStep::Click, facts(3), 100).text);
    TEST_ASSERT_TRUE(s.due(300));
}

void test_every_text_fits()
{
    const char longest[TrikletStagedEdits::kItemChars + 1] = "Mode AUX12";
    for (uint8_t n = 1; n <= 8; n++)
    {
        TrikletSave s;
        const TrikletSaveReply r = s.onCommand(TrikletStep::Click, facts(n, longest), 0);
        TEST_ASSERT_TRUE(strlen(r.text) <= TrikletSave::kConfirmChars);
    }

    TrikletSave s;
    TrikletSaveFacts f = facts(1);
    for (int field = 0; field <= (int)ConfigField::PairBond; field++)
    {
        f.verdict.ok = false;
        f.verdict.field = (ConfigField)field;
        TEST_ASSERT_TRUE(strlen(s.onCommand(TrikletStep::Click, f, 0).text) <= TrikletSave::kTextChars);
    }
    TEST_ASSERT_TRUE(strlen(s.onCommand(TrikletStep::Click, facts(0), 0).text) <= TrikletSave::kTextChars);
    TEST_ASSERT_TRUE(strlen(s.onCommand(TrikletStep::Click, facts(1, "x", true), 0).text) <= TrikletSave::kTextChars);

    const CommitResult results[] = {ok(), CommitResult(CommitStatus::StorageError, Verdict()),
                                    CommitResult(CommitStatus::Invalid, Verdict())};
    for (const CommitResult &res : results)
    {
        for (int repower = 0; repower < 2; repower++)
        {
            TrikletSave t;
            confirm(t, 0);
            TEST_ASSERT_TRUE(t.mayWrite(false, true, false, 300));
            t.finished(res, repower != 0);
            TEST_ASSERT_TRUE(strlen(t.onCommand(TrikletStep::Query, facts(0), 400).text) <= TrikletSave::kTextChars);
        }
    }
    TrikletSave u;
    confirm(u, 0);
    u.expire(false, TrikletSave::kExpireMs + 1);
    TEST_ASSERT_TRUE(strlen(u.onCommand(TrikletStep::Query, facts(0), 0).text) <= TrikletSave::kTextChars);
    TrikletSave v;
    confirm(v, 0);
    (void)v.mayWrite(false, false, false, 300);
    TEST_ASSERT_TRUE(strlen(v.onCommand(TrikletStep::Query, facts(0), 0).text) <= TrikletSave::kTextChars);
}

int main()
{
    UNITY_BEGIN();
    RUN_TEST(test_nothing_pending_is_held_and_never_due);
    RUN_TEST(test_armed_at_the_click_is_refused);
    RUN_TEST(test_an_invalid_document_names_its_field);
    RUN_TEST(test_the_confirm_names_the_count_and_the_first_item);
    RUN_TEST(test_a_confirmed_save_is_due_after_its_delay);
    RUN_TEST(test_the_window_writes_once_and_holds_the_result);
    RUN_TEST(test_a_bridge_change_asks_for_a_power_cycle);
    RUN_TEST(test_a_storage_error_is_shown);
    RUN_TEST(test_arming_before_the_window_drops_the_save);
    RUN_TEST(test_an_armed_due_save_wants_no_window_and_is_refused_once);
    RUN_TEST(test_arming_seen_in_the_window_refuses_the_write);
    RUN_TEST(test_the_window_refuses_with_the_link_up_or_the_timer_running);
    RUN_TEST(test_a_window_with_no_save_due_writes_nothing);
    RUN_TEST(test_a_save_no_window_takes_expires);
    RUN_TEST(test_a_confirm_rechecks_the_staging_and_the_craft);
    RUN_TEST(test_a_confirm_without_a_click_does_nothing);
    RUN_TEST(test_rtn_closes_an_outcome_but_not_a_confirmed_save);
    RUN_TEST(test_a_cancelled_confirm_then_a_click_asks_again);
    RUN_TEST(test_a_click_while_saving_shows_saving);
    RUN_TEST(test_every_text_fits);
    return UNITY_END();
}
