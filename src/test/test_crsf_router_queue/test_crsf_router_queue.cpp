#include <vector>

#include "unity.h"

#include "CRSFRouter.h"
#include "crsf_protocol.h"

CRSFRouter crsfRouter;

extern void *crsfRouterTestTask;

static int routerTask;
static int otherTask;

static void runOn(int *task)
{
    crsfRouterTestTask = task;
}

class RecordingConnector final : public CRSFConnector
{
public:
    std::vector<uint8_t> seen;

    void forwardMessage(const crsf_header_t *message) override
    {
        seen.push_back(message->payload[0]);
    }
};

static void assertSeen(const std::vector<uint8_t> &expected, const RecordingConnector &connector)
{
    TEST_ASSERT_EQUAL(expected.size(), connector.seen.size());
    if (!expected.empty())
    {
        TEST_ASSERT_EQUAL_UINT8_ARRAY(expected.data(), connector.seen.data(), expected.size());
    }
}

struct TaggedFrame
{
    uint8_t bytes[CRSF_MAX_PACKET_LEN + 2] = {};

    explicit TaggedFrame(const uint8_t tag, const uint8_t frameSize = 4)
    {
        header()->payload[0] = tag;
        crsfRouter.SetHeaderAndCrc(header(), CRSF_FRAMETYPE_BATTERY_SENSOR, frameSize);
    }

    crsf_header_t *header() { return (crsf_header_t *)bytes; }
};

struct Rig
{
    CRSFRouter router;
    RecordingConnector source, sink;

    explicit Rig(const bool bound = true)
    {
        runOn(&routerTask);
        if (bound)
        {
            router.bindToCurrentTask();
        }
        router.addConnector(&source);
        router.addConnector(&sink);
    }

    void process(const uint8_t tag, const uint8_t frameSize = 4)
    {
        router.processMessage(&source, TaggedFrame(tag, frameSize).header());
    }

    void broadcast(const uint8_t tag)
    {
        router.deliverMessageTo(CRSF_ADDRESS_BROADCAST, TaggedFrame(tag).header());
    }
};

void setUp()
{
    runOn(nullptr);
}

void tearDown() {}

void test_unbound_router_delivers_at_once()
{
    Rig rig(false);
    runOn(&otherTask);
    rig.process(1);
    rig.broadcast(2);
    assertSeen({1, 2}, rig.sink);
}

void test_bound_router_delivers_at_once_on_its_own_task()
{
    Rig rig;
    rig.process(1);
    rig.broadcast(2);
    assertSeen({1, 2}, rig.sink);
}

void test_other_task_waits_for_handle_queued()
{
    Rig rig;
    RecordingConnector late;
    runOn(&otherTask);
    rig.process(1);
    rig.broadcast(2);
    rig.router.addConnector(&late);
    assertSeen({}, rig.sink);

    runOn(&routerTask);
    rig.broadcast(3);
    assertSeen({3}, rig.sink);
    assertSeen({}, late);

    rig.router.handleQueued();
    assertSeen({3, 1, 2}, rig.sink);
}

void test_handle_queued_keeps_the_order_and_copies_the_frame()
{
    Rig rig;
    RecordingConnector late;
    runOn(&otherTask);
    TaggedFrame reused(1);
    rig.router.processMessage(&rig.source, reused.header());
    reused.header()->payload[0] = 9;
    rig.broadcast(2);
    rig.router.addConnector(&late);
    rig.process(3);
    rig.broadcast(4);

    runOn(&routerTask);
    rig.router.handleQueued();
    assertSeen({1, 2, 3, 4}, rig.sink);
    assertSeen({3, 4}, late);
    assertSeen({2, 4}, rig.source);
}

void test_oversize_frame_is_dropped()
{
    Rig rig;
    runOn(&otherTask);
    TaggedFrame oversize(1, CRSF_PAYLOAD_SIZE_MAX + 1);
    rig.router.processMessage(&rig.source, oversize.header());
    rig.router.deliverMessageTo(CRSF_ADDRESS_BROADCAST, oversize.header());
    rig.process(2, CRSF_PAYLOAD_SIZE_MAX);

    runOn(&routerTask);
    rig.router.handleQueued();
    assertSeen({2}, rig.sink);
}

void test_full_queue_drops_the_new_entry()
{
    Rig rig;
    constexpr uint8_t pushed = 40;
    runOn(&otherTask);
    for (uint8_t tag = 0; tag < pushed; tag++)
    {
        rig.process(tag, CRSF_PAYLOAD_SIZE_MAX);
    }

    runOn(&routerTask);
    rig.router.handleQueued();
    const size_t kept = rig.sink.seen.size();
    TEST_ASSERT_TRUE(kept > 0);
    TEST_ASSERT_TRUE(kept < pushed);
    for (size_t i = 0; i < kept; i++)
    {
        TEST_ASSERT_EQUAL_UINT8(i, rig.sink.seen[i]);
    }

    runOn(&otherTask);
    rig.process(pushed);
    runOn(&routerTask);
    rig.router.handleQueued();
    TEST_ASSERT_EQUAL(kept + 1, rig.sink.seen.size());
    TEST_ASSERT_EQUAL_UINT8(pushed, rig.sink.seen[kept]);
}

int main()
{
    UNITY_BEGIN();
    RUN_TEST(test_unbound_router_delivers_at_once);
    RUN_TEST(test_bound_router_delivers_at_once_on_its_own_task);
    RUN_TEST(test_other_task_waits_for_handle_queued);
    RUN_TEST(test_handle_queued_keeps_the_order_and_copies_the_frame);
    RUN_TEST(test_oversize_frame_is_dropped);
    RUN_TEST(test_full_queue_drops_the_new_entry);
    return UNITY_END();
}
