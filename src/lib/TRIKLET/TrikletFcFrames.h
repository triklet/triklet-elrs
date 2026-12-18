#pragma once

#include <stdint.h>

#include "crsf_protocol.h"

bool trikletFromFc(const crsf_header_t *frame);

struct TrikletFlightMode
{
    bool betaflightDisarmed;
    bool inavDisarmed;
};

bool trikletReadFlightMode(const crsf_header_t *frame, TrikletFlightMode &out);

bool trikletBetaflightDisarmed(const char *mode, uint8_t len);

bool trikletInavDisarmed(const char *mode, uint8_t len);
