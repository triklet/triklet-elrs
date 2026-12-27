#pragma once

#include <stddef.h>
#include <stdint.h>

#include "ControlSample.h"

uint8_t trikletCopyChannels(const uint32_t *channels, uint8_t max, uint16_t *us);

static const uint32_t kTrikletChannelsStaleMs = 250;

bool trikletChannelsFresh(uint32_t now, uint32_t lastValidPacket);

static const uint8_t kTrikletMaxAux = 16 - ControlSample::kFirstAuxIndex;

uint8_t trikletCarriedAux(bool fullRes, uint8_t switchMode);

void trikletChannelOptions(char *out, size_t cap, uint8_t carried, uint8_t shown);

static_assert(ControlSample::kMaxAux >= 10 && ControlSample::kMaxAux <= 99, "AUX numbers of one and two digits");
static const size_t kTrikletChannelOptionsChars = 3 + 6 * ControlSample::kMaxAux + (ControlSample::kMaxAux - 9) + 1;
