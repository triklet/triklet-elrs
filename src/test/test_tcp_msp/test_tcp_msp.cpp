#include <functional>
#include <mutex>
#include <set>
#include <vector>

#include "unity.h"

#include "AsyncTCP.h"
#include "CRSFRouter.h"
#include "crsf2msp.h"
#include "logging.h"
#include "msp2crsf.h"

CRSFRouter crsfRouter;

#define TARGET_RX
#define PLATFORM_ESP32
#define private public
#include "../../lib/WIFI/TcpMspConnector.cpp"
#undef private

static std::set<const AsyncClient *> destroyed;
static std::function<void()> beforeDisconnect;
static bool lockHeldInClose;
static bool usedAfterDelete;
static std::vector<const AsyncClient *> written;

class FcConnector final : public CRSFConnector
{
public:
    FcConnector() { addDevice(CRSF_ADDRESS_FLIGHT_CONTROLLER); }
    void forwardMessage(const crsf_header_t *message) override
    {
        memcpy(frame, message, message->frame_size + CRSF_FRAME_NOT_COUNTED_BYTES);
        count++;
    }
    crsf_header_t *last() { return (crsf_header_t *)frame; }

    uint8_t frame[CRSF_MAX_PACKET_LEN];
    unsigned count = 0;
};
static FcConnector fc;

static const uint8_t MSP_IDENT[] = {0x24, 0x58, 0x3c, 0x00, 0x64, 0x00, 0x00, 0x00, 0x8f};

AsyncClient::AsyncClient() { destroyed.erase(this); }

AsyncClient::~AsyncClient() { destroyed.insert(this); }

size_t AsyncClient::write(const char *, size_t len)
{
    if (destroyed.count(this))
        usedAfterDelete = true;
    written.push_back(this);
    return len;
}

void AsyncClient::close(bool)
{
    if (!open)
        return;
    open = false;
    if (beforeDisconnect)
        beforeDisconnect();
    if (lockHeldInClose)
        return;
    if (discardCb)
        discardCb(discardArg, this);
}

void AsyncClient::fail(int8_t err)
{
    open = false;
    if (errorCb)
        errorCb(errorArg, this, err);
    if (destroyed.count(this))
    {
        usedAfterDelete = true;
        return;
    }
    if (discardCb)
        discardCb(discardArg, this);
}

void setUp()
{
    destroyed.clear();
    beforeDisconnect = nullptr;
    lockHeldInClose = false;
    usedAfterDelete = false;
    written.clear();
    memset(fc.frame, 0, sizeof(fc.frame));
    fc.count = 0;
}

void tearDown() {}

void test_new_client_closes_the_old_without_the_lock()
{
    TcpMspConnector connector;
    beforeDisconnect = [&connector]() {
        if (connector.mutex.try_lock())
            connector.mutex.unlock();
        else
            lockHeldInClose = true;
    };
    AsyncClient *first = new AsyncClient();
    connector.clientConnect(first);
    connector.TCPclient = first;

    AsyncClient *second = new AsyncClient();
    connector.clientConnect(second);

    TEST_ASSERT_FALSE(lockHeldInClose);
    TEST_ASSERT_TRUE(destroyed.count(first));
    TEST_ASSERT_EQUAL_PTR(second, connector.TCPclient);
    second->close();
    TEST_ASSERT_NULL(connector.TCPclient);
}

void test_error_deletes_the_client_once()
{
    TcpMspConnector connector;
    AsyncClient *client = new AsyncClient();
    connector.clientConnect(client);
    connector.TCPclient = client;

    client->fail(-14);

    TEST_ASSERT_FALSE(usedAfterDelete);
    TEST_ASSERT_TRUE(destroyed.count(client));
    TEST_ASSERT_NULL(connector.TCPclient);
}

static AsyncClient *adoptClient(TcpMspConnector &connector)
{
    AsyncClient *client = new AsyncClient();
    connector.clientConnect(client);
    connector.processData(client, (void *)MSP_IDENT, sizeof(MSP_IDENT));
    return client;
}

void test_first_data_adopts_the_client()
{
    TcpMspConnector connector;
    AsyncClient *client = new AsyncClient();
    connector.clientConnect(client);
    TEST_ASSERT_NULL(connector.TCPclient);

    connector.processData(client, (void *)MSP_IDENT, sizeof(MSP_IDENT));

    TEST_ASSERT_EQUAL_PTR(client, connector.TCPclient);
    TEST_ASSERT_EQUAL(1, fc.count);
    TEST_ASSERT_EQUAL(CRSF_FRAMETYPE_MSP_REQ, fc.last()->type);
    client->close();
}

void test_forward_after_disconnect_writes_nothing()
{
    TcpMspConnector connector;
    AsyncClient *client = adoptClient(connector);
    connector.forwardMessage(fc.last());
    TEST_ASSERT_EQUAL(1, written.size());
    TEST_ASSERT_EQUAL_PTR(client, written[0]);

    client->close();
    written.clear();
    connector.forwardMessage(fc.last());

    TEST_ASSERT_TRUE(destroyed.count(client));
    TEST_ASSERT_EQUAL(0, written.size());
    TEST_ASSERT_FALSE(usedAfterDelete);
}

void test_non_msp_frame_is_not_forwarded()
{
    TcpMspConnector connector;
    AsyncClient *client = adoptClient(connector);

    crsf_header_t *header = fc.last();
    header->type = CRSF_FRAMETYPE_DEVICE_PING;
    connector.forwardMessage(header);
    header->type = CRSF_FRAMETYPE_LINK_STATISTICS;
    connector.forwardMessage(header);

    TEST_ASSERT_EQUAL(0, written.size());
    client->close();
}

int main(int argc, char **argv)
{
    crsfRouter.addConnector(&fc);
    UNITY_BEGIN();
    RUN_TEST(test_new_client_closes_the_old_without_the_lock);
    RUN_TEST(test_error_deletes_the_client_once);
    RUN_TEST(test_first_data_adopts_the_client);
    RUN_TEST(test_forward_after_disconnect_writes_nothing);
    RUN_TEST(test_non_msp_frame_is_not_forwarded);
    UNITY_END();
    return 0;
}
