#pragma once

#include <stdint.h>

#include "TrikletSettings.h"

void trikletSetupPrepare(TrikletSettings &settings);

void trikletSetupWebUp();

bool trikletSetupWebIsUp();

bool trikletSetupWindowOpen();

bool trikletLoopRuns();

void trikletSetupOpen();

void trikletSetupPublish(uint32_t now);

void trikletWebUpdate();
