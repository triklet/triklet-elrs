#pragma once

#include "TrikletIdentify.h"
#include "TrikletSave.h"
#include "TrikletStagedEdits.h"

bool trikletActive();

bool trikletTaskFailed();

void trikletLuaRetitle();

TrikletStagedEdits &trikletStaged();

TrikletIdentify &trikletIdentify();

TrikletSaveReply trikletSaveCommand(TrikletStep step, uint32_t now);
