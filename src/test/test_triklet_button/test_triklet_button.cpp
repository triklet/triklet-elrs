#define TARGET_RX 1
#define USE_TRIKLET

#include "common.h"
#include "unity.h"

static uint32_t nowMs;
static int pinLevel = 1;
#define millis() (nowMs)
static int digitalRead(int) { return pinLevel; }
static void pinMode(int, int) {}
#define INPUT 0
#define INPUT_PULLUP 1
#define GPIO_PIN_BUTTON 0
#define GPIO_PIN_BUTTON2 UNDEF_PIN

static bool windowOpen;
bool trikletSetupWindowOpen() { return windowOpen; }
connectionState_e connectionState;

#include "../../lib/BUTTON/devButton.cpp"

static unsigned setupCount;
static unsigned bindCount;

static void hold(int level, uint32_t ms)
{
    pinLevel = level;
    for (uint32_t t = 0; t < ms; t += 25)
    {
        nowMs += 25;
        Button_device.timeout();
    }
}

static void press(uint32_t ms)
{
    hold(0, ms);
    hold(1, 100);
}

void setUp()
{
    windowOpen = false;
    connectionState = disconnected;
    hold(1, 1000);
    setupCount = 0;
    bindCount = 0;
}

void tearDown() {}

void test_short_press_runs_the_setup_action()
{
    press(100);
    TEST_ASSERT_EQUAL(1, setupCount);
    TEST_ASSERT_EQUAL(0, bindCount);
}

void test_linked_hold_is_ignored()
{
    connectionState = connected;
    press(1700);
    TEST_ASSERT_EQUAL(0, bindCount);
    TEST_ASSERT_EQUAL(0, setupCount);
}

void test_unlinked_hold_binds()
{
    press(1700);
    TEST_ASSERT_EQUAL(1, bindCount);
    TEST_ASSERT_EQUAL(0, setupCount);
}

void test_linked_button_is_read_only_while_the_window_is_open()
{
    connectionState = connected;
    windowOpen = true;
    TEST_ASSERT_EQUAL(DURATION_IMMEDIATELY, Button_device.event());
    TEST_ASSERT_TRUE(Button_device.subscribe & EVENT_TRIKLET_WINDOW_CLOSED);
    windowOpen = false;
    TEST_ASSERT_EQUAL(DURATION_NEVER, Button_device.event());
    connectionState = disconnected;
    TEST_ASSERT_EQUAL(DURATION_IMMEDIATELY, Button_device.event());
}

int main(int argc, char **argv)
{
    registerButtonFunction(ACTION_TRIKLET_SETUP, []() { setupCount++; });
    registerButtonFunction(ACTION_BIND, []() { bindCount++; });
    Button_device.start();

    UNITY_BEGIN();
    RUN_TEST(test_short_press_runs_the_setup_action);
    RUN_TEST(test_linked_hold_is_ignored);
    RUN_TEST(test_unlinked_hold_binds);
    RUN_TEST(test_linked_button_is_read_only_while_the_window_is_open);
    UNITY_END();
    return 0;
}
