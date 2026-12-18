#pragma once

#include <stdint.h>

class TrikletMspTraffic
{
public:
    static const uint32_t kOtherHoldMs = 250;

    static const uint32_t kOtherQuietMs = 50;

    static const uint32_t kResendWindowMs = 200;

    static const uint32_t kUnansweredAttempts = 3;

    static const uint32_t kBackoffMs = 1000;
    static const uint32_t kBackoffMaxMs = 30000;

    explicit TrikletMspTraffic(uint8_t origin)
        : origin_(origin) {}

    void observe(uint8_t type, uint8_t dest, uint8_t orig, uint32_t now);

    void fcHeard(bool heard);

    bool maySend(bool teamraceMatch, uint32_t now) const;

    void sent(uint32_t now);
    void answered();

    bool takeResend(uint32_t now);

private:
    uint8_t origin_;
    bool holding_ = false;
    uint32_t heldUntil_ = 0;
    bool resendable_ = false;
    bool collided_ = false;
    uint32_t sentAt_ = 0;
    bool fcHeard_ = false;
    uint32_t unanswered_ = 0;

    uint32_t backoffMs() const;
    void renew();
};
