#if defined(USE_TRIKLET)

#include "TrikletCamera.h"

#include "esp_bt.h"
#include "esp_phy_init.h"

#include "BleBinding.h"
#include "CameraDetails.h"
#include "CameraSlots.h"
#include "CameraStack.h"

static CameraDetails details[kCameraSlots];

bool cameraStoredDetails(const CameraRecord &record, CameraDetails &out)
{
    BleBond b;
    if (record.slot == 0 || record.slot > kCameraSlots || !BleBond::unpack(record, b))
    {
        return false;
    }
    const CameraDetails &d = details[record.slot - 1];
    if (!d.known() || !(d.of == b))
    {
        return false;
    }
    out = d;
    return true;
}

void cameraLearnedDetails(uint8_t slot, const CameraDetails &learned)
{
    if (slot != 0 && slot <= kCameraSlots && learned.known())
    {
        details[slot - 1] = learned;
    }
}

void cameraDetailsEnterSetup() {}

static bool allReleased = false;

static void releaseAllBluetoothMemory()
{
    if (!allReleased)
    {
        allReleased = esp_bt_controller_mem_release(ESP_BT_MODE_BTDM) == ESP_OK;
    }
}

static void releaseBluetoothMemory()
{
    if (cameraFunctionGated())
    {
        releaseAllBluetoothMemory();
        return;
    }
#if CONFIG_IDF_TARGET_ESP32
    (void)esp_bt_controller_mem_release(ESP_BT_MODE_CLASSIC_BT);
#endif
}

void trikletCameraPrepare(ConfigRuntime &loaded)
{
    cameraStackStoreWritesOnlyInSetup();
    cameraStackRadioWhenNeeded(CB_BLE_TX_POWER_LEVEL, CB_BLE_TX_POWER_SETUP_LEVEL);
    cameraStackBegin(loaded);
    releaseBluetoothMemory();
    if (cameraFunctionGated() || cameraSet().count() == 0)
    {
        return;
    }
    esp_wifi_bt_power_domain_on();
    esp_phy_enable();
    esp_phy_disable();
}

bool trikletCameraStop(uint32_t boundMs)
{
    if (!cameraStackStop(boundMs))
    {
        return false;
    }
    releaseAllBluetoothMemory();
    return true;
}

#endif
