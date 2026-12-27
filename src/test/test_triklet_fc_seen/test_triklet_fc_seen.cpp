#include <unity.h>

#include <string.h>

#include "TrikletFcSeen.h"

void setUp() {}

void tearDown() {}

namespace
{

FcLinkFacts facts(FcState state, FcVariant variant, uint8_t major, uint8_t minor, uint8_t patch)
{
    FcLinkFacts f;
    f.state = state;
    f.variant = variant;
    f.version = {major, minor, patch};
    return f;
}

const char *text(const FcLinkFacts &f)
{
    static char out[kTrikletFcTextChars + 1];
    trikletFcText(trikletFcWord(f), out, sizeof out);
    return out;
}

} // namespace

void test_nothing_identified_yet_shows_the_live_facts()
{
    TrikletFcSeen seen;
    FcLinkFacts live = facts(FcState::Identifying, FcVariant::Unknown, 0, 0, 0);
    live.floors = kStandaloneFcFloors;
    seen.update(live);
    TEST_ASSERT_TRUE(seen.facts().state == FcState::Identifying);
    TEST_ASSERT_TRUE(seen.facts().floors.betaflight);
}

void test_an_outcome_is_kept_while_the_fc_is_identified_again()
{
    TrikletFcSeen seen;
    seen.update(facts(FcState::UnsupportedVersion, FcVariant::Betaflight, 4, 5, 1));
    seen.update(facts(FcState::Identifying, FcVariant::Unknown, 0, 0, 0));
    TEST_ASSERT_TRUE(seen.facts().state == FcState::UnsupportedVersion);
    TEST_ASSERT_TRUE(seen.facts().variant == FcVariant::Betaflight);
    TEST_ASSERT_EQUAL_UINT8(4, seen.facts().version.major);
    TEST_ASSERT_EQUAL_UINT8(1, seen.facts().version.patch);
}

void test_a_new_outcome_replaces_the_last()
{
    TrikletFcSeen seen;
    seen.update(facts(FcState::Supported, FcVariant::Inav, 9, 0, 1));
    seen.update(facts(FcState::Identifying, FcVariant::Unknown, 0, 0, 0));
    seen.update(facts(FcState::UnsupportedVersion, FcVariant::Betaflight, 4, 5, 1));
    TEST_ASSERT_TRUE(seen.facts().state == FcState::UnsupportedVersion);
    TEST_ASSERT_TRUE(seen.facts().variant == FcVariant::Betaflight);
}

void test_no_fc_answering_is_an_outcome()
{
    TrikletFcSeen seen;
    seen.update(facts(FcState::Identifying, FcVariant::Unknown, 0, 0, 0));
    seen.update(facts(FcState::NotIdentified, FcVariant::Unknown, 0, 0, 0));
    seen.update(facts(FcState::Identifying, FcVariant::Unknown, 0, 0, 0));
    TEST_ASSERT_TRUE(seen.facts().state == FcState::NotIdentified);
    TEST_ASSERT_EQUAL_STRING("not found", text(seen.facts()));
}

static void goQuiet(TrikletFcSeen &seen)
{
    seen.update(facts(FcState::Identifying, FcVariant::Unknown, 0, 0, 0));
    seen.update(facts(FcState::NotIdentified, FcVariant::Unknown, 0, 0, 0));
}

void test_a_supported_fc_gone_quiet_is_kept()
{
    TrikletFcSeen seen;
    seen.update(facts(FcState::Supported, FcVariant::Inav, 9, 0, 1));
    goQuiet(seen);
    TEST_ASSERT_TRUE(seen.facts().state == FcState::Supported);
    TEST_ASSERT_EQUAL_STRING("INAV 9.0.1", text(seen.facts()));
}

void test_a_refused_fc_gone_quiet_is_kept()
{
    TrikletFcSeen old;
    old.update(facts(FcState::UnsupportedVersion, FcVariant::Betaflight, 4, 5, 1));
    goQuiet(old);
    TEST_ASSERT_EQUAL_STRING("Betaflight 4.5.1 old", text(old.facts()));

    TrikletFcSeen other;
    other.update(facts(FcState::UnsupportedVariant, FcVariant::Other, 1, 2, 3));
    goQuiet(other);
    TEST_ASSERT_TRUE(other.facts().state == FcState::UnsupportedVariant);
}

void test_another_fc_after_a_quiet_one_replaces_it()
{
    TrikletFcSeen seen;
    seen.update(facts(FcState::Supported, FcVariant::Inav, 9, 0, 1));
    goQuiet(seen);
    seen.update(facts(FcState::Identifying, FcVariant::Unknown, 0, 0, 0));
    seen.update(facts(FcState::UnsupportedVersion, FcVariant::Betaflight, 4, 5, 1));
    TEST_ASSERT_TRUE(seen.facts().state == FcState::UnsupportedVersion);
    TEST_ASSERT_TRUE(seen.facts().variant == FcVariant::Betaflight);
}

void test_the_lua_line_names_a_supported_fc_and_its_version()
{
    TEST_ASSERT_EQUAL_STRING("Betaflight 2025.12.5", text(facts(FcState::Supported, FcVariant::Betaflight, 25, 12, 5)));
    TEST_ASSERT_EQUAL_STRING("INAV 9.0.1", text(facts(FcState::Supported, FcVariant::Inav, 9, 0, 1)));
}

void test_the_lua_line_marks_a_version_below_the_floor_old()
{
    TEST_ASSERT_EQUAL_STRING("Betaflight 4.5.1 old",
                             text(facts(FcState::UnsupportedVersion, FcVariant::Betaflight, 4, 5, 1)));
}

void test_the_lua_line_for_the_other_states()
{
    TEST_ASSERT_EQUAL_STRING("unsupported", text(facts(FcState::UnsupportedVariant, FcVariant::Other, 1, 2, 3)));
    TEST_ASSERT_EQUAL_STRING("not found", text(facts(FcState::NotIdentified, FcVariant::Unknown, 0, 0, 0)));
    TEST_ASSERT_EQUAL_STRING("identifying", text(facts(FcState::Identifying, FcVariant::Unknown, 0, 0, 0)));
}

void test_the_nothing_known_word_reads_identifying()
{
    TEST_ASSERT_EQUAL_UINT32(0, trikletFcWord(FcLinkFacts()));
    char out[kTrikletFcTextChars + 1];
    trikletFcText(0, out, sizeof out);
    TEST_ASSERT_EQUAL_STRING("identifying", out);
}

void test_the_longest_line_fits()
{
    const char *t = text(facts(FcState::UnsupportedVersion, FcVariant::Betaflight, 255, 255, 255));
    TEST_ASSERT_EQUAL_STRING("Betaflight 2255.255.255 old", t);
    TEST_ASSERT_EQUAL_UINT32(kTrikletFcTextChars, strlen(t));
}

int main()
{
    UNITY_BEGIN();
    RUN_TEST(test_nothing_identified_yet_shows_the_live_facts);
    RUN_TEST(test_an_outcome_is_kept_while_the_fc_is_identified_again);
    RUN_TEST(test_a_new_outcome_replaces_the_last);
    RUN_TEST(test_no_fc_answering_is_an_outcome);
    RUN_TEST(test_a_supported_fc_gone_quiet_is_kept);
    RUN_TEST(test_a_refused_fc_gone_quiet_is_kept);
    RUN_TEST(test_another_fc_after_a_quiet_one_replaces_it);
    RUN_TEST(test_the_lua_line_names_a_supported_fc_and_its_version);
    RUN_TEST(test_the_lua_line_marks_a_version_below_the_floor_old);
    RUN_TEST(test_the_lua_line_for_the_other_states);
    RUN_TEST(test_the_nothing_known_word_reads_identifying);
    RUN_TEST(test_the_longest_line_fits);
    return UNITY_END();
}
