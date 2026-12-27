#include <stdio.h>
#include <string.h>
#include <unity.h>

#include "CameraMode.h"
#include "ConfigDefaults.h"
#include "MemoryBlobStore.h"
#include "ScriptedKeyStore.h"
#include "TrikletSetup.h"
#include "TrikletSnapshot.h"

void setUp() {}

void tearDown() {}

static CameraTruth reportingTruth(uint32_t now, uint32_t big)
{
    CameraTruth t;
    t.observeLink(1, CameraLinkState::Connected, now);
    const CameraTelemetry::Field fields[] = {
        CameraTelemetry::Field::Recording,
        CameraTelemetry::Field::RecordingSeconds,
        CameraTelemetry::Field::BatteryPercent,
        CameraTelemetry::Field::RemainingVideoSeconds,
        CameraTelemetry::Field::RemainingPhotos,
        CameraTelemetry::Field::Mode,
    };
    for (CameraTelemetry::Field f : fields)
    {
        CameraTelemetry m;
        m.field = f;
        m.value = f == CameraTelemetry::Field::Recording        ? 1
                  : f == CameraTelemetry::Field::BatteryPercent ? 100
                  : f == CameraTelemetry::Field::Mode           ? (uint32_t)CameraMode::Video
                                                                : big;
        t.apply(m, now);
    }
    t.update(now);
    return t;
}

static bool has(const char *doc, const char *fragment)
{
    return strstr(doc, fragment) != nullptr;
}

void test_a_maximal_receiver_document_fits_with_room_to_spare()
{
    SetupSnapshot s;
    s.mode = BridgeMode::Setup;
    s.uptimeMs = 4294967295u;
    s.bridge = ConfigDefaults::make(PairSet()).bridge;
    s.target = "a display name as long as the target model allows it to be";
    s.firmware = "10.10.10-triklet-10.10.10";
    s.fc = FcState::UnsupportedVariant;
    s.variant = FcVariant::Betaflight;
    s.version = {255, 255, 255};
    s.floors = {true, {255, 255, 255}, true, {255, 255, 255}};
    s.apiMajor = 255;
    s.apiMinor = 255;
    s.haveActive = true;
    s.active.slot = 8;
    memset(s.active.cameraName, 'N', kCameraNameChars);
    memset(s.active.osdName, 'O', kCameraOsdNameChars);
    s.active.model = CameraModel::OsmoNano;
    s.activePriority = 8;
    s.truth = reportingTruth(5000, 4294967295u);
    s.scan = DiscoveryState::Complete;
    s.scanElapsedMs = 4294967295u;
    s.scanTruncated = true;
    s.candidateCount = Discovery::kCandidates;
    for (uint8_t i = 0; i < Discovery::kCandidates; i++)
    {
        DiscoveryCandidate &c = s.candidates[i];
        c.bond.addr[0] = i;
        c.bond.type = 1;
        memset(c.name, '"', kCameraNameChars);
        c.rssi = -128;
        c.awakeKnown = true;
        c.identity = AdvertIdentity(CameraMaker::Dji, CameraModel::OsmoAction5Pro);
    }
    s.pairOutcome = PairingOutcome::BindTimeout;
    s.pairedSlot = 8;
    s.releasedSlot = 8;
    s.cameraRowCount = kCameraSlots;
    for (uint8_t i = 0; i < kCameraSlots; i++)
    {
        CameraRecord &r = s.cameraRows[i];
        r.slot = (uint8_t)(i + 1);
        r.model = CameraModel::OsmoNano;
        memset(r.cameraName, '"', kCameraNameChars);
        memset(r.osdName, 'O', kCameraOsdNameChars);
        s.cameraPresence[i] = CameraPresence::DetectedAsleep;
    }

    static char buf[kTrikletJsonBytes];
    const uint16_t n = writeSnapshotJson(s, buf, sizeof buf, nullptr, kTrikletSections);
    printf("maximal receiver document %u bytes of %u\n", (unsigned)n, (unsigned)kTrikletJsonBytes);
    TEST_ASSERT_TRUE_MESSAGE(n > 0, "the maximal receiver document did not fit");
    TEST_ASSERT_TRUE_MESSAGE(n < kTrikletJsonBytes - 256, "less than 256 bytes of headroom");
    TEST_ASSERT_TRUE(has(buf, "\"fc\":{\"state\":\"UnsupportedVariant\""));
    TEST_ASSERT_TRUE(has(buf, "\"minVersion\":\"2255.255.255\""));
    TEST_ASSERT_TRUE(has(buf, "\"fcSupported\":[\"Betaflight\",\"INAV\"]"));
    TEST_ASSERT_FALSE(has(buf, "\"rc\":"));
    TEST_ASSERT_FALSE(has(buf, "\"monitor\":"));
    TEST_ASSERT_FALSE(has(buf, "\"network\":"));
    TEST_ASSERT_TRUE(has(buf, "\"cameras\":{"));
    TEST_ASSERT_TRUE(has(buf, "\"pair\":{"));
    TEST_ASSERT_TRUE(has(buf, "\"lazyStart\":{"));
}

int main()
{
    UNITY_BEGIN();
    RUN_TEST(test_a_maximal_receiver_document_fits_with_room_to_spare);
    return UNITY_END();
}
