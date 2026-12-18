#include <unity.h>

#include "TrikletMark.h"

void setUp() {}

void tearDown() {}

void test_the_hardware_mark_is_T_and_the_version()
{
    TEST_ASSERT_EQUAL_HEX32(0x54000000, trikletHardwareMark(0, 0, 0));
    TEST_ASSERT_EQUAL_HEX32(0x54000100, trikletHardwareMark(0, 1, 0));
    TEST_ASSERT_EQUAL_HEX32(0x54010203, trikletHardwareMark(1, 2, 3));
    TEST_ASSERT_EQUAL_HEX32(0x54FFFFFF, trikletHardwareMark(255, 255, 255));
}

void test_an_untagged_image_marks_0_0_0()
{
    TEST_ASSERT_EQUAL_HEX32(0x54000000, trikletHardwareVer());
}

int main()
{
    UNITY_BEGIN();
    RUN_TEST(test_the_hardware_mark_is_T_and_the_version);
    RUN_TEST(test_an_untagged_image_marks_0_0_0);
    return UNITY_END();
}
