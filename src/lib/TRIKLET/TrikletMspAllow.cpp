#if defined(USE_TRIKLET) || defined(UNIT_TEST)

#include "TrikletMspAllow.h"

#include <string.h>

static const uint8_t kHeaderBytes = 8;
static const uint8_t kCrcBytes = 1;

static const uint8_t kBfFirstCustomMsg = 7;
static const uint8_t kBfCustomMsgs = 4;
static const uint8_t kBfCustomMsgChars = 16;

static const uint8_t kInavElements = 8;
static const uint8_t kInavElementPayload = 28;
static const uint8_t kInavTextElement[] = {1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};

enum class Shape : uint8_t
{
    Read,
    BfCustomMsg,
    InavElement,
};

struct Allowed
{
    uint16_t command;
    Shape shape;
};

static const Allowed kAllowed[] = {
    {1, Shape::Read},
    {2, Shape::Read},
    {3, Shape::Read},
    {64, Shape::Read},
    {0x2100, Shape::Read},
    {0x2102, Shape::InavElement},
    {0x3007, Shape::BfCustomMsg},
};

static bool payloadFits(Shape shape, const uint8_t *payload, uint16_t size)
{
    switch (shape)
    {
    case Shape::Read:
        return size == 0;
    case Shape::BfCustomMsg:
        return size >= 2 && payload[0] >= kBfFirstCustomMsg && payload[0] < kBfFirstCustomMsg + kBfCustomMsgs &&
               payload[1] >= 1 && payload[1] <= kBfCustomMsgChars && size == 2 + payload[1];
    case Shape::InavElement:
        return size == kInavElementPayload && payload[0] < kInavElements &&
               memcmp(payload + 1, kInavTextElement, sizeof(kInavTextElement)) == 0;
    }
    return false;
}

bool trikletMspAllowed(const uint8_t *frame, uint8_t len)
{
    if (len < kHeaderBytes + kCrcBytes || frame[0] != '$' || frame[1] != 'X' || frame[2] != '<' || frame[3] != 0)
    {
        return false;
    }

    const uint16_t size = (uint16_t)(frame[6] | (frame[7] << 8));
    if (len != kHeaderBytes + size + kCrcBytes)
    {
        return false;
    }

    const uint16_t command = (uint16_t)(frame[4] | (frame[5] << 8));
    for (const Allowed &allowed : kAllowed)
    {
        if (command == allowed.command)
        {
            return payloadFits(allowed.shape, frame + kHeaderBytes, size);
        }
    }
    return false;
}

#endif
