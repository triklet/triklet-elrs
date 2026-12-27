#pragma once
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>

class AsyncClient;
typedef std::function<void(void *, AsyncClient *)> AcConnectHandler;
typedef std::function<void(void *, AsyncClient *, void *, size_t)> AcDataHandler;
typedef std::function<void(void *, AsyncClient *, int8_t)> AcErrorHandler;
typedef std::function<void(void *, AsyncClient *, uint32_t)> AcTimeoutHandler;

struct FakeIP
{
    std::string toString() const { return "0.0.0.0"; }
};

class AsyncClient
{
public:
    AsyncClient();
    ~AsyncClient();

    void onData(AcDataHandler, void * = nullptr) {}
    void onError(AcErrorHandler cb, void *arg = nullptr) { errorCb = cb; errorArg = arg; }
    void onDisconnect(AcConnectHandler cb, void *arg = nullptr) { discardCb = cb; discardArg = arg; }
    void onTimeout(AcTimeoutHandler, void * = nullptr) {}
    void setRxTimeout(uint32_t) {}
    size_t write(const char *data, size_t len);
    FakeIP remoteIP() const { return FakeIP(); }
    const char *errorToString(int8_t) const { return "error"; }

    void close(bool now = false);
    void fail(int8_t err);

    bool open = true;
    AcErrorHandler errorCb;
    void *errorArg = nullptr;
    AcConnectHandler discardCb;
    void *discardArg = nullptr;
};

class AsyncServer
{
public:
    explicit AsyncServer(uint16_t) {}
    void onClient(std::function<void(void *, AsyncClient *)>, void *) {}
    void begin() {}
};
