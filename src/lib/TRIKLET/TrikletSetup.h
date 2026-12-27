#pragma once

#include <stdint.h>

#include "FcState.h"
#include "TrikletSettings.h"

void trikletSetupPrepare(TrikletSettings &settings);

void trikletSetupWebUp();

bool trikletSetupWebIsUp();

bool trikletSetupWindowOpen();

void trikletSetupOpen();

void trikletSetupPublish(uint32_t now, const FcLinkFacts &fc);

void trikletWebUpdate();
