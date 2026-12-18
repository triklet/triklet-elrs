#pragma once

#include <stdint.h>

#include "TrikletArmedNow.h"
#include "TrikletFcFrames.h"

void trikletMspBegin(void (*onReply)());

void trikletMspPump(uint32_t now);

bool trikletTakeFlightMode(TrikletFlightMode &out);
uint32_t trikletFcFrames();

bool trikletArmedOnLoop(TrikletFc fc, bool elrsArmBit, uint32_t now);
