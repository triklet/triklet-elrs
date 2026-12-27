#include "TrikletMsp.h"

#if defined(USE_TRIKLET)

#include <Arduino.h>

#include "common.h"

#include "MspPort.h"
#include "TrikletMspLink.h"

static uint32_t nowMs()
{
    return millis();
}

static TrikletMspLink mspLink(nowMs);

void trikletMspBegin(void (*onReply)())
{
    mspLink.begin(crsfRouter, onReply);
}

void trikletMspPump(uint32_t now)
{
    mspLink.pump(now, teamraceHasModelMatch);
}

bool trikletTakeFlightMode(TrikletFlightMode &out)
{
    return mspLink.takeFlightMode(out);
}

uint32_t trikletFcFrames()
{
    return mspLink.fcFrames();
}

bool trikletArmedOnLoop(TrikletFc fc, bool elrsArmBit, uint32_t now)
{
    return mspLink.armedOnLoop(fc, elrsArmBit, now);
}

bool mspPortWrite(const uint8_t *data, uint8_t len)
{
    return mspLink.write(data, len);
}

uint8_t mspPortRead(uint8_t *dst, uint8_t max)
{
    return mspLink.read(dst, max);
}

#endif
