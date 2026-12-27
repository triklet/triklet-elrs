#include <unity.h>

#include <string>
#include <vector>

#include "BlobStore.h"
#include "MemoryBlobStore.h"
#include "StoreSeed.h"
#include "TrikletRxLoop.h"

static const uint32_t kPassMs = 20;
static const uint16_t kLow = 1000;
static const uint16_t kMid = 1500;
static const RxMap kAetr = {{0, 1, 3, 2}};

static std::vector<std::string> calls;
static bool armedNow = false;
static TrikletSettings settings;

static bool armed(TrikletFc, bool elrsArmBit, uint32_t)
{
    return armedNow || elrsArmBit;
}

static void enterWifi()
{
    calls.push_back("enterWifi");
}

static void windowClosed()
{
    calls.push_back("windowClosed");
}

static CommitResult commit(const BridgeConfig &next)
{
    calls.push_back("commit");
    return settings.commit(next);
}

static void configSaved(const BridgeConfig &)
{
    calls.push_back("configSaved");
}

static void outcome(const SetupOutcome &o)
{
    calls.push_back(o.accepted ? "outcome:accepted" : "outcome:rejected");
}

static const TrikletRxActs acts = {armed, enterWifi, windowClosed, commit, configSaved, outcome};

static int count(const char *name)
{
    int n = 0;
    for (const std::string &c : calls)
    {
        n += c == name ? 1 : 0;
    }
    return n;
}

static TrikletRxFacts linkDropped()
{
    TrikletRxFacts f = {};
    f.disconnected = true;
    return f;
}

struct Rig
{
    TrikletStagedEdits edits;
    TrikletRxLoop loop;
    uint32_t t = 0;

    Rig()
        : loop(settings, edits, acts)
    {
        blobs = MemoryBlobStore();
        calls.clear();
        armedNow = false;
        (void)settings.load();
        edits.reset(settings.saved().bridge);
        loop.begin(0);
    }

    void pass(const ControlSample &s)
    {
        ControlSample taken = s;
        loop.expireSave(false, t);
        loop.sample(taken, 8, t);
        loop.windowUpdate(false, t);
        loop.feedbackPublish();
        t += kPassMs;
    }

    void hold(uint16_t pitch, uint32_t ms)
    {
        ControlSample s;
        s.valid = true;
        s.count = 8;
        for (uint8_t i = 0; i < s.count; i++)
        {
            s.values[i] = kMid;
        }
        s.values[1] = pitch;
        s.values[2] = kLow;
        for (uint32_t end = t + ms; t < end;)
        {
            pass(s);
        }
    }

    void pumps(int n)
    {
        hold(kMid, 400);
        for (int i = 0; i < n; i++)
        {
            hold(kLow, 400);
            hold(kMid, 400);
        }
    }

    void gesture()
    {
        pumps(3);
        hold(kMid, 400);
    }

    void fcReady()
    {
        loop.setFc(TrikletFc::Betaflight);
        loop.setRxMap(kAetr);
    }

    void confirmSave()
    {
        edits.stageOsd(!settings.saved().bridge.osdSend);
        TEST_ASSERT_EQUAL((int)TrikletStep::AskConfirm, (int)loop.saveCommand(TrikletStep::Click, false, t).step);
        TEST_ASSERT_EQUAL_STRING("Saving", loop.saveCommand(TrikletStep::Confirmed, false, t).text);
    }

    const char *saveText() { return loop.saveCommand(TrikletStep::Query, false, t).text; }

    void event(const TrikletRxFacts &f) { loop.hostEvent(f, t); }

    void wifi()
    {
        TrikletRxFacts f = {};
        f.wifi = true;
        event(f);
    }

    void binding(bool on)
    {
        TrikletRxFacts f = {};
        f.binding = on;
        f.disconnected = true;
        event(f);
    }
};

static bool hostWindow(Rig &r, bool binding, std::vector<std::string> &order)
{
    if (!r.loop.savePending(false, r.t) || binding)
    {
        return false;
    }
    order.push_back("dropLink");
    order.push_back("elrsCommit");
    const size_t before = calls.size();
    r.loop.saveInWindow(linkDropped(), false, r.t);
    order.push_back("saveInWindow");
    order.insert(order.end(), calls.begin() + before, calls.end());
    return true;
}

void setUp() {}

void tearDown() {}

void test_the_window_opens_at_begin()
{
    Rig r;
    TEST_ASSERT_TRUE(r.loop.windowOpen());
    TEST_ASSERT_EQUAL((int)TrikletHostMode::Run, (int)r.loop.hostMode());
}

static void closesOn(TrikletRxFacts f)
{
    Rig r;
    r.fcReady();
    r.hold(kMid, 100);
    TEST_ASSERT_TRUE(r.loop.rxMapWanted());
    r.event(f);
    TEST_ASSERT_FALSE(r.loop.windowOpen());
    TEST_ASSERT_FALSE(r.loop.rxMapWanted());
    r.loop.press();
    r.hold(kMid, 100);
    TEST_ASSERT_EQUAL(0, count("enterWifi"));
    TEST_ASSERT_EQUAL(0, count("windowClosed"));
}

void test_the_window_closes_on_wifi()
{
    TrikletRxFacts f = {};
    f.wifi = true;
    closesOn(f);
}

void test_the_window_closes_on_a_serial_update()
{
    TrikletRxFacts f = {};
    f.serialUpdate = true;
    closesOn(f);
}

void test_the_window_pauses_while_binding()
{
    TrikletRxFacts f = {};
    f.binding = true;
    closesOn(f);
}

void test_a_press_during_binding_is_not_taken_after_it()
{
    Rig r;
    r.fcReady();
    r.binding(true);
    r.loop.press();
    r.hold(kMid, 100);
    r.binding(false);
    r.hold(kMid, 200);
    TEST_ASSERT_TRUE(r.loop.windowOpen());
    TEST_ASSERT_EQUAL(0, count("enterWifi"));
    TEST_ASSERT_EQUAL(0, count("outcome:rejected"));
}

void test_a_gesture_in_progress_is_abandoned_at_bind()
{
    Rig r;
    r.fcReady();
    r.pumps(2);
    TEST_ASSERT_EQUAL(2, r.loop.gestureProgress());
    r.binding(true);
    r.hold(kMid, 100);
    TEST_ASSERT_EQUAL(0, r.loop.gestureProgress());
    r.binding(false);
    r.pumps(1);
    TEST_ASSERT_EQUAL(0, count("enterWifi"));
    TEST_ASSERT_EQUAL(1, r.loop.gestureProgress());
}

static void reopensAfterBinding(uint32_t bindMs)
{
    Rig r;
    r.fcReady();
    r.hold(kMid, 10000);
    r.binding(true);
    r.hold(kMid, bindMs);
    TEST_ASSERT_FALSE(r.loop.windowOpen());
    r.binding(false);
    const uint32_t ended = r.t;
    TEST_ASSERT_TRUE(r.loop.windowOpen());
    r.hold(kMid, 100);
    TEST_ASSERT_TRUE(r.loop.rxMapWanted());
    r.hold(kMid, SetupEntry::kWindowMs - (r.t - ended));
    TEST_ASSERT_TRUE(r.loop.windowOpen());
    TEST_ASSERT_EQUAL(0, count("windowClosed"));
    r.hold(kMid, kPassMs);
    TEST_ASSERT_FALSE(r.loop.windowOpen());
    TEST_ASSERT_EQUAL(1, count("windowClosed"));
}

void test_the_window_reopens_fresh_after_a_short_bind()
{
    reopensAfterBinding(5000);
}

void test_the_window_reopens_after_a_bind_longer_than_the_window()
{
    reopensAfterBinding(SetupEntry::kWindowMs + 10000);
}

void test_a_press_after_binding_is_taken()
{
    Rig r;
    r.fcReady();
    r.binding(true);
    r.hold(kMid, SetupEntry::kWindowMs);
    r.binding(false);
    r.hold(kMid, SetupEntry::kWindowMs - 1000);
    r.loop.press();
    r.hold(kMid, 200);
    TEST_ASSERT_EQUAL(1, count("enterWifi"));
    TEST_ASSERT_EQUAL(1, count("outcome:accepted"));
}

void test_a_bind_after_the_window_does_not_reopen_it()
{
    Rig r;
    r.fcReady();
    r.hold(kMid, SetupEntry::kWindowMs + kPassMs);
    TEST_ASSERT_FALSE(r.loop.windowOpen());
    r.binding(true);
    r.binding(false);
    TEST_ASSERT_FALSE(r.loop.windowOpen());
    r.loop.press();
    r.hold(kMid, 200);
    TEST_ASSERT_EQUAL(0, count("enterWifi"));
}

void test_wifi_after_binding_closes_the_window_for_good()
{
    Rig r;
    r.fcReady();
    r.binding(true);
    r.binding(false);
    TEST_ASSERT_TRUE(r.loop.windowOpen());
    r.wifi();
    TEST_ASSERT_FALSE(r.loop.windowOpen());
    r.binding(true);
    r.binding(false);
    TEST_ASSERT_FALSE(r.loop.windowOpen());
}

void test_wifi_during_binding_closes_the_window_for_good()
{
    Rig r;
    r.binding(true);
    TrikletRxFacts f = {};
    f.wifi = true;
    f.binding = true;
    r.event(f);
    r.binding(false);
    TEST_ASSERT_FALSE(r.loop.windowOpen());
}

void test_a_serial_update_leaves_the_host_mode()
{
    Rig r;
    TrikletRxFacts f = {};
    f.serialUpdate = true;
    f.wifi = true;
    r.event(f);
    TEST_ASSERT_EQUAL((int)TrikletHostMode::Run, (int)r.loop.hostMode());
}

void test_a_press_in_the_window_enters_wifi_once()
{
    Rig r;
    r.fcReady();
    r.loop.press();
    for (int i = 0; i < 10; i++)
    {
        r.hold(kMid, kPassMs);
    }
    TEST_ASSERT_EQUAL(1, count("enterWifi"));
    TEST_ASSERT_EQUAL(1, count("windowClosed"));
    TEST_ASSERT_EQUAL(1, count("outcome:accepted"));
    TEST_ASSERT_FALSE(r.loop.windowOpen());
}

void test_a_press_after_the_window_is_not_taken()
{
    Rig r;
    r.fcReady();
    r.hold(kMid, SetupEntry::kWindowMs + kPassMs);
    TEST_ASSERT_FALSE(r.loop.windowOpen());
    TEST_ASSERT_EQUAL(1, count("windowClosed"));
    r.loop.press();
    r.hold(kMid, 200);
    TEST_ASSERT_EQUAL(0, count("enterWifi"));
    TEST_ASSERT_EQUAL(1, count("windowClosed"));
}

void test_an_accepted_gesture_enters_wifi_once()
{
    Rig r;
    r.fcReady();
    r.gesture();
    TEST_ASSERT_EQUAL(1, count("enterWifi"));
    TEST_ASSERT_EQUAL(1, count("windowClosed"));
    TEST_ASSERT_EQUAL(0, r.loop.gestureProgress());
    r.gesture();
    TEST_ASSERT_EQUAL(1, count("enterWifi"));
}

void test_a_gesture_shows_its_progress()
{
    Rig r;
    r.fcReady();
    r.hold(kMid, 400);
    r.hold(kLow, 400);
    r.hold(kMid, 400);
    TEST_ASSERT_EQUAL(1, r.loop.gestureProgress());
}

void test_the_map_is_wanted_only_with_an_fc_disarmed()
{
    Rig r;
    r.hold(kMid, 100);
    TEST_ASSERT_FALSE(r.loop.rxMapWanted());
    r.loop.setFc(TrikletFc::Inav);
    r.hold(kMid, 100);
    TEST_ASSERT_TRUE(r.loop.rxMapWanted());
    armedNow = true;
    r.hold(kMid, 100);
    TEST_ASSERT_FALSE(r.loop.rxMapWanted());
}

void test_the_carried_aux_follows_valid_samples_only()
{
    Rig r;
    TEST_ASSERT_EQUAL_UINT8(kTrikletMaxAux, r.loop.carriedAux());
    ControlSample s;
    s.valid = false;
    r.loop.sample(s, 8, 0);
    TEST_ASSERT_EQUAL_UINT8(kTrikletMaxAux, r.loop.carriedAux());
    s.valid = true;
    s.count = 8;
    r.loop.sample(s, 12, 0);
    TEST_ASSERT_EQUAL_UINT8(12, r.loop.carriedAux());
}

void test_a_confirmed_save_is_due_after_200_ms()
{
    Rig r;
    r.confirmSave();
    TEST_ASSERT_FALSE(r.loop.savePending(false, r.t + TrikletSave::kDueAfterMs - 1));
    TEST_ASSERT_TRUE(r.loop.savePending(false, r.t + TrikletSave::kDueAfterMs));
}

void test_the_window_write_is_refused_with_the_link_up()
{
    Rig r;
    r.confirmSave();
    r.t += TrikletSave::kDueAfterMs;
    TrikletRxFacts f = linkDropped();
    f.disconnected = false;
    r.loop.saveInWindow(f, false, r.t);
    TEST_ASSERT_EQUAL(0, count("commit"));
    TEST_ASSERT_EQUAL_STRING("Not saved: link", r.saveText());
}

void test_the_window_write_is_refused_with_the_timer_running()
{
    Rig r;
    r.confirmSave();
    r.t += TrikletSave::kDueAfterMs;
    TrikletRxFacts f = linkDropped();
    f.timerRunning = true;
    r.loop.saveInWindow(f, false, r.t);
    TEST_ASSERT_EQUAL(0, count("commit"));
    TEST_ASSERT_EQUAL_STRING("Not saved: link", r.saveText());
}

void test_a_good_commit_gives_the_saved_config()
{
    Rig r;
    const bool osd = settings.saved().bridge.osdSend;
    r.confirmSave();
    r.t += TrikletSave::kDueAfterMs;
    r.loop.saveInWindow(linkDropped(), false, r.t);
    TEST_ASSERT_EQUAL(1, count("commit"));
    TEST_ASSERT_EQUAL(1, count("configSaved"));
    TEST_ASSERT_EQUAL(!osd, settings.saved().bridge.osdSend);
    TEST_ASSERT_EQUAL_UINT8(0, r.edits.pendingCount());
    TEST_ASSERT_FALSE(r.loop.savePending(false, r.t));
}

void test_a_failed_commit_is_held_as_a_store_error()
{
    Rig r;
    r.confirmSave();
    r.t += TrikletSave::kDueAfterMs;
    blobs.failNextWrite(kConfigKeyA);
    blobs.failNextWrite(kConfigKeyB);
    r.loop.saveInWindow(linkDropped(), false, r.t);
    TEST_ASSERT_EQUAL(1, count("commit"));
    TEST_ASSERT_EQUAL(0, count("configSaved"));
    TEST_ASSERT_EQUAL_STRING("Not saved: store", r.saveText());
    TEST_ASSERT_EQUAL_UINT8(1, r.edits.pendingCount());
}

void test_an_armed_save_expires()
{
    Rig r;
    r.confirmSave();
    armedNow = true;
    r.loop.expireSave(false, r.t + 1);
    TEST_ASSERT_FALSE(r.loop.savePending(false, r.t + TrikletSave::kDueAfterMs));
    TEST_ASSERT_EQUAL_STRING("Refused: armed", r.saveText());
}

void test_a_save_does_nothing_in_wifi_mode()
{
    Rig r;
    r.confirmSave();
    r.wifi();
    TEST_ASSERT_EQUAL((int)TrikletHostMode::WifiMode, (int)r.loop.hostMode());
    r.t += TrikletSave::kDueAfterMs;
    TEST_ASSERT_FALSE(r.loop.savePending(false, r.t));
    r.loop.saveInWindow(linkDropped(), false, r.t);
    TEST_ASSERT_EQUAL(0, count("commit"));
    TEST_ASSERT_EQUAL((int)TrikletStep::Idle, (int)r.loop.saveCommand(TrikletStep::Click, false, r.t).step);
}

void test_staged_edits_reset_on_the_first_wifi_event()
{
    Rig r;
    r.edits.stageOsd(!settings.saved().bridge.osdSend);
    r.wifi();
    TEST_ASSERT_EQUAL_UINT8(0, r.edits.pendingCount());
    r.edits.stageOsd(!settings.saved().bridge.osdSend);
    r.wifi();
    TEST_ASSERT_EQUAL_UINT8(1, r.edits.pendingCount());
}

void test_the_host_window_drops_the_link_then_writes()
{
    Rig r;
    r.confirmSave();
    r.t += TrikletSave::kDueAfterMs;
    std::vector<std::string> order;
    TEST_ASSERT_TRUE(hostWindow(r, false, order));
    const char *expected[] = {"dropLink", "elrsCommit", "saveInWindow", "commit", "configSaved"};
    TEST_ASSERT_EQUAL(5, (int)order.size());
    for (size_t i = 0; i < order.size(); i++)
    {
        TEST_ASSERT_EQUAL_STRING(expected[i], order[i].c_str());
    }
}

void test_the_host_window_waits_out_binding()
{
    Rig r;
    r.confirmSave();
    r.t += TrikletSave::kDueAfterMs;
    std::vector<std::string> order;
    TEST_ASSERT_FALSE(hostWindow(r, true, order));
    TEST_ASSERT_TRUE(order.empty());
}

void test_an_armed_due_save_keeps_the_link()
{
    Rig r;
    r.confirmSave();
    r.t += TrikletSave::kDueAfterMs;
    armedNow = true;
    std::vector<std::string> order;
    TEST_ASSERT_FALSE(hostWindow(r, false, order));
    TEST_ASSERT_TRUE(order.empty());
    r.loop.expireSave(false, r.t);
    TEST_ASSERT_EQUAL_STRING("Refused: armed", r.saveText());
    armedNow = false;
    TEST_ASSERT_FALSE(hostWindow(r, false, order));
    TEST_ASSERT_EQUAL(0, count("commit"));
}

int main(int, char **)
{
    UNITY_BEGIN();
    RUN_TEST(test_the_window_opens_at_begin);
    RUN_TEST(test_the_window_closes_on_wifi);
    RUN_TEST(test_the_window_closes_on_a_serial_update);
    RUN_TEST(test_the_window_pauses_while_binding);
    RUN_TEST(test_a_press_during_binding_is_not_taken_after_it);
    RUN_TEST(test_a_gesture_in_progress_is_abandoned_at_bind);
    RUN_TEST(test_the_window_reopens_fresh_after_a_short_bind);
    RUN_TEST(test_the_window_reopens_after_a_bind_longer_than_the_window);
    RUN_TEST(test_a_press_after_binding_is_taken);
    RUN_TEST(test_a_bind_after_the_window_does_not_reopen_it);
    RUN_TEST(test_wifi_after_binding_closes_the_window_for_good);
    RUN_TEST(test_wifi_during_binding_closes_the_window_for_good);
    RUN_TEST(test_a_serial_update_leaves_the_host_mode);
    RUN_TEST(test_a_press_in_the_window_enters_wifi_once);
    RUN_TEST(test_a_press_after_the_window_is_not_taken);
    RUN_TEST(test_an_accepted_gesture_enters_wifi_once);
    RUN_TEST(test_a_gesture_shows_its_progress);
    RUN_TEST(test_the_map_is_wanted_only_with_an_fc_disarmed);
    RUN_TEST(test_the_carried_aux_follows_valid_samples_only);
    RUN_TEST(test_a_confirmed_save_is_due_after_200_ms);
    RUN_TEST(test_the_window_write_is_refused_with_the_link_up);
    RUN_TEST(test_the_window_write_is_refused_with_the_timer_running);
    RUN_TEST(test_a_good_commit_gives_the_saved_config);
    RUN_TEST(test_a_failed_commit_is_held_as_a_store_error);
    RUN_TEST(test_an_armed_save_expires);
    RUN_TEST(test_a_save_does_nothing_in_wifi_mode);
    RUN_TEST(test_staged_edits_reset_on_the_first_wifi_event);
    RUN_TEST(test_the_host_window_drops_the_link_then_writes);
    RUN_TEST(test_the_host_window_waits_out_binding);
    RUN_TEST(test_an_armed_due_save_keeps_the_link);
    return UNITY_END();
}
