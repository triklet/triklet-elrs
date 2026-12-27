#pragma once

#include <stddef.h>
#include <stdint.h>

#include "FcState.h"

class TrikletFcSeen
{
public:
    void update(const FcLinkFacts &live);

    const FcLinkFacts &facts() const { return facts_; }

private:
    FcLinkFacts facts_;
};

uint32_t trikletFcWord(const FcLinkFacts &f);

static const size_t kTrikletFcTextChars = 27;
void trikletFcText(uint32_t word, char *out, size_t cap);
