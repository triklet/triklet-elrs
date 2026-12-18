#pragma once

#include "device.h"

extern device_t Triklet_device;

#if defined(USE_TRIKLET)
bool trikletSavePending();

void trikletSaveInWindow();
#else
inline bool trikletSavePending()
{
    return false;
}
inline void trikletSaveInWindow() {}
#endif

bool trikletStopForUpload();
