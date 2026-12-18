#pragma once

#include <stdint.h>
#include <string.h>

#include "ConfigDocument.h"
#include "SetupForms.h"
#include "SetupRequest.h"

class TrikletConfigForm : public ConfigForm
{
public:
    TrikletConfigForm() { ConfigForm::set("name", ""); }

    bool set(const char *key, const char *value)
    {
        return key != nullptr && strcmp(key, "name") != 0 && ConfigForm::set(key, value);
    }
};

void trikletWebFilter(SetupRequest &req, const BridgeConfig &saved);
