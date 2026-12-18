#pragma once

#include <stdint.h>

#include "ConfigRuntime.h"

void trikletCameraPrepare(ConfigRuntime &runtime);

bool trikletCameraStop(uint32_t boundMs);
