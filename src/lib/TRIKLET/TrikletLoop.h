#pragma once

#include "TrikletIdentify.h"
#include "TrikletSave.h"
#include "TrikletStagedEdits.h"

bool trikletActive();

bool trikletTaskFailed();

void trikletLuaRetitle();

uint32_t trikletFcSeenWord();

void trikletLuaFcRefresh();

uint8_t trikletLinkAux();

void trikletLuaChannelsRefresh();

TrikletStagedEdits &trikletStaged();

TrikletIdentify &trikletIdentify();

TrikletSaveReply trikletSaveCommand(TrikletStep step, uint32_t now);
