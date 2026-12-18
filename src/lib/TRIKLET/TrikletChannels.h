#pragma once

#include <stdint.h>

uint8_t trikletCopyChannels(const uint32_t *channels, uint8_t max, uint16_t *us);

static const uint32_t kTrikletChannelsStaleMs = 250;

bool trikletChannelsFresh(uint32_t now, uint32_t lastValidPacket);
