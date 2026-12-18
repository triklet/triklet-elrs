#include <unity.h>

#include "TrikletHostMode.h"

void setUp() {}

void tearDown() {}

void test_the_link_is_run()
{
    TEST_ASSERT_TRUE(trikletHostModeNext(TrikletHostMode::Run, false, false) == TrikletHostMode::Run);
}

void test_binding_is_bind_and_leaving_it_is_run()
{
    TEST_ASSERT_TRUE(trikletHostModeNext(TrikletHostMode::Run, false, true) == TrikletHostMode::Bind);
    TEST_ASSERT_TRUE(trikletHostModeNext(TrikletHostMode::Bind, false, false) == TrikletHostMode::Run);
}

void test_wifi_wins_over_binding()
{
    TEST_ASSERT_TRUE(trikletHostModeNext(TrikletHostMode::Bind, true, true) == TrikletHostMode::WifiMode);
}

void test_wifi_mode_is_never_left()
{
    TEST_ASSERT_TRUE(trikletHostModeNext(TrikletHostMode::WifiMode, false, false) == TrikletHostMode::WifiMode);
    TEST_ASSERT_TRUE(trikletHostModeNext(TrikletHostMode::WifiMode, false, true) == TrikletHostMode::WifiMode);
}

void test_the_link_runs_and_is_not_quiet()
{
    const TrikletPassFacts f = trikletPassFacts(TrikletHostMode::Run);
    TEST_ASSERT_TRUE(f.mode == BridgeMode::Run);
    TEST_ASSERT_FALSE(f.quiet);
}

void test_binding_runs_quiet()
{
    const TrikletPassFacts f = trikletPassFacts(TrikletHostMode::Bind);
    TEST_ASSERT_TRUE(f.mode == BridgeMode::Run);
    TEST_ASSERT_TRUE(f.quiet);
}

void test_wifi_mode_is_setup_and_is_not_quiet()
{
    const TrikletPassFacts f = trikletPassFacts(TrikletHostMode::WifiMode);
    TEST_ASSERT_TRUE(f.mode == BridgeMode::Setup);
    TEST_ASSERT_FALSE(f.quiet);
}

int main(int argc, char **argv)
{
    UNITY_BEGIN();
    RUN_TEST(test_the_link_is_run);
    RUN_TEST(test_binding_is_bind_and_leaving_it_is_run);
    RUN_TEST(test_wifi_wins_over_binding);
    RUN_TEST(test_wifi_mode_is_never_left);
    RUN_TEST(test_the_link_runs_and_is_not_quiet);
    RUN_TEST(test_binding_runs_quiet);
    RUN_TEST(test_wifi_mode_is_setup_and_is_not_quiet);
    UNITY_END();
    return 0;
}
