#if defined(USE_TRIKLET)

#include <ESPAsyncWebServer.h>
#include <esp_wifi.h>

#include "CamerasForm.h"
#include "ControlsForm.h"
#include "SetupForms.h"
#include "SetupPage.h"
#include "WifiPage.h"
#include "WifiPageForms.h"
#include "common.h"

#include "TrikletLoop.h"
#include "TrikletSetup.h"
#include "TrikletWebEdits.h"
#include "generated/TrikletWebAssets.h"

namespace
{
const char kPagePath[] = "/triklet";

const WifiPageAsset kAssets[] = {
    {kPagePath, "text/html", kTrikletWebIndexHtmlGz, kTrikletWebIndexHtmlGzLen},
    {"/licence", "text/plain; charset=utf-8", kTrikletWebLicenceTxtGz, kTrikletWebLicenceTxtGzLen},
};

const WifiPageGuard kGuard = {24 * 1024, 6 * 1024};

} // namespace

const WifiRoute kWifiRoutes[] = {
    {"/api/controls", wifiPostForm<ControlsForm>},
    {"/api/discovery/start", wifiPostKind<SetupRequest::Kind::DiscoveryStart>},
    {"/api/discovery/close", wifiPostKind<SetupRequest::Kind::DiscoveryClose>},
    {"/api/pair", wifiPostForm<PairForm>},
    {"/api/cameras/remove", wifiPostForm<RemoveForm>},
    {"/api/cameras", wifiPostForm<CamerasForm>},
    {"/api/config", wifiPostForm<TrikletConfigForm>},
    {"/api/factory-reset", wifiPostKind<SetupRequest::Kind::FactoryReset>},
};
const size_t kWifiRouteCount = sizeof kWifiRoutes / sizeof kWifiRoutes[0];

bool wifiPostRequest(const SetupRequest &req)
{
    return setupStageReceive(req);
}

bool wifiTakeReply(SetupReply &rep)
{
    return setupTakeReply(rep);
}

WifiDocument wifiDocument()
{
    const SetupDocument d = setupDocument();
    return {d.length, d.seq, d.generation, d.why};
}

uint16_t wifiDocumentRead(uint32_t generation, uint16_t from, char *out, uint16_t cap)
{
    return setupDocumentRead(generation, from, out, cap);
}

void wifiDocumentHold(bool held)
{
    setupDocumentHold(held);
}

static void releaseStation()
{
    (void)esp_wifi_deauth_sta(0);
}

void trikletRegisterRoutes(AsyncWebServer &server)
{
    if (!trikletActive() || trikletTaskFailed() || connectionState != wifiUpdate)
    {
        return;
    }
    wifiPageRegister(server, kAssets, sizeof kAssets / sizeof kAssets[0], kGuard);
    wifiPageOnStreamLost(releaseStation);
    trikletSetupWebUp();
}

static bool pageServes()
{
    return trikletSetupWebIsUp() && wifiPageOpen();
}

const char *trikletWebRoot()
{
    return pageServes() ? kPagePath : nullptr;
}

bool trikletSendContent(AsyncWebServerRequest *request, const char *type, const uint8_t *data, size_t len)
{
    if (!pageServes())
    {
        return false;
    }
    wifiPageSendAsset(request, {request->url().c_str(), type, data, len});
    return true;
}

void trikletWebUpdate()
{
    wifiPageUpdate();
}

#endif
