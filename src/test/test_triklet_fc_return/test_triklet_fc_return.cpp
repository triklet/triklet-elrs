#include <unity.h>

#include "CameraMode.h"
#include "ControlCatalogue.h"
#include "ControlSet.h"
#include "FcLink.h"
#include "MspWireFc.h"
#include "TrikletSources.h"

void setUp()
{
    mspWire = MspWire();
}

void tearDown() {}

namespace
{
const uint32_t kDeadlineMs = 250;
const uint32_t kSamplePeriodMs = 20;

const uint16_t kLow = 1000;
const uint16_t kHigh = 2000;

struct Rig
{
    MspWireFc fc;
    MspClient msp;
    TrikletGate gate;
    TrikletArmedReader armed;
    FcLink link;
    ControlSet controls;
    uint32_t now;
    uint32_t presses;
    bool took;

    Rig()
        : fc(), msp(kDeadlineMs), gate(), armed(), link(msp, kSamplePeriodMs, kStandaloneFcFloors, gate, armed),
          controls(), now(0), presses(0), took(false)
    {
        fc.beBetaflight(25, 12, 5);
        BridgeConfig b;
        b.enabledModes = cameraModeBit(CameraMode::Video);
        b.record = controlKindDefaults(ControlKind::Trigger, b.enabledModes, 1);
        controls.configure(b);
    }

    void pass(uint16_t aux1, bool valid = true)
    {
        now += 1;
        if (now % kSamplePeriodMs == 0)
        {
            ControlSample s;
            s.valid = valid;
            s.count = 8;
            for (uint8_t i = 0; i < s.count; i++)
            {
                s.values[i] = 1500;
            }
            s.values[ControlSample::kFirstAuxIndex] = aux1;
            gate.offer(s);
        }
        link.update(now);
        ControlSample s;
        took = link.takeSample(s);
        if (took)
        {
            ControlEvent ev[kControlActions];
            controls.update(s, now, ev);
            if (ev[(uint8_t)ControlAction::Record].kind == ControlEventKind::Press)
            {
                presses++;
            }
        }
    }

    void run(uint16_t aux1, uint32_t ms, bool valid = true)
    {
        const uint32_t until = now + ms;
        while (now < until)
        {
            pass(aux1, valid);
        }
    }

    void identified()
    {
        run(kLow, 3000);
        TEST_ASSERT_EQUAL_MESSAGE(FcState::Supported, link.state(), "the Betaflight rig did not identify");
    }
};

} // namespace

void test_a_switch_moved_with_the_fc_there_is_a_press()
{
    Rig r;
    r.identified();
    r.run(kHigh, 1000);
    TEST_ASSERT_EQUAL_UINT32(1, r.presses);
}

void test_a_switch_moved_while_the_fc_was_away_is_not_a_press_on_its_return()
{
    Rig r;
    r.identified();

    r.link.fcAbsent();
    r.pass(kHigh);
    TEST_ASSERT_FALSE_MESSAGE(r.took, "the link gave a sample with no FC identified");
    TEST_ASSERT_NOT_EQUAL(FcState::Supported, r.link.state());

    r.run(kHigh, 3000);
    TEST_ASSERT_EQUAL_MESSAGE(FcState::Supported, r.link.state(), "the FC was not identified again");
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(0, r.presses, "the switch as the FC found it was taken for a press");
}

void test_the_controls_work_again_once_the_fc_is_back()
{
    Rig r;
    r.identified();
    r.link.fcAbsent();
    r.run(kHigh, 3000);
    TEST_ASSERT_EQUAL_UINT32(0, r.presses);

    r.run(kLow, 3000);
    r.run(kHigh, 1000);
    TEST_ASSERT_EQUAL_UINT32(1, r.presses);
}

void test_channels_that_do_not_count_move_no_control()
{
    Rig r;
    r.identified();
    r.run(kHigh, 1000, false);
    TEST_ASSERT_EQUAL_UINT32(0, r.presses);
    r.run(kLow, 3000, false);
    r.run(kHigh, 1000, false);
    TEST_ASSERT_EQUAL_UINT32(0, r.presses);
}

int main(int argc, char **argv)
{
    UNITY_BEGIN();
    RUN_TEST(test_a_switch_moved_with_the_fc_there_is_a_press);
    RUN_TEST(test_a_switch_moved_while_the_fc_was_away_is_not_a_press_on_its_return);
    RUN_TEST(test_the_controls_work_again_once_the_fc_is_back);
    RUN_TEST(test_channels_that_do_not_count_move_no_control);
    return UNITY_END();
}
