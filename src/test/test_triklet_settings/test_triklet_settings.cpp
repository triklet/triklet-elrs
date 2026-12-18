#include <unity.h>

#include "BlobStore.h"
#include "ConfigGates.h"
#include "MemoryBlobStore.h"
#include "StoreSeed.h"
#include "TrikletSettings.h"

void setUp()
{
    blobs = MemoryBlobStore();
}

void tearDown() {}

static BridgeConfig recordOn(uint8_t aux)
{
    TrikletSettings s;
    (void)s.load();
    BridgeConfig b = s.saved().bridge;
    b.record.aux = aux;
    return b;
}

void test_a_blank_store_loads_valid_defaults()
{
    TrikletSettings s;
    TEST_ASSERT_EQUAL((int)LoadResult::Blank, (int)s.load());
    TEST_ASSERT_TRUE(ConfigValidate::checkDocument(s.saved()).ok);
    TEST_ASSERT_TRUE(ConfigValidate::check(s.saved(), PairSet()).ok);
    TEST_ASSERT_TRUE(s.saved().bridge.cameraFunction);
    TEST_ASSERT_TRUE(s.saved().bridge.osdSend);
    TEST_ASSERT_FALSE(s.saved().bridge.record.assigned());
    TEST_ASSERT_EQUAL_UINT32(0, s.generation());
}

void test_loading_writes_nothing()
{
    TrikletSettings s;
    (void)s.load();
    TEST_ASSERT_EQUAL_UINT16(0, blobs.rawLength(kConfigKeyA));
    TEST_ASSERT_EQUAL_UINT16(0, blobs.rawLength(kConfigKeyB));
}

void test_a_commit_round_trips_through_a_reload()
{
    TrikletSettings s;
    (void)s.load();
    const CommitResult r = s.commit(recordOn(5));
    TEST_ASSERT_TRUE(r.ok());
    TEST_ASSERT_EQUAL_UINT8(5, s.saved().bridge.record.aux);

    TrikletSettings again;
    TEST_ASSERT_EQUAL((int)LoadResult::Ok, (int)again.load());
    TEST_ASSERT_EQUAL_UINT8(5, again.saved().bridge.record.aux);
    TEST_ASSERT_EQUAL_UINT32(s.generation(), again.generation());
}

void test_the_first_commit_fills_both_keys()
{
    TrikletSettings s;
    (void)s.load();
    TEST_ASSERT_TRUE(s.commit(recordOn(3)).ok());
    TEST_ASSERT_TRUE(blobs.rawLength(kConfigKeyA) > 0);
    TEST_ASSERT_TRUE(blobs.rawLength(kConfigKeyB) > 0);
}

void test_a_failed_write_changes_nothing()
{
    TrikletSettings s;
    (void)s.load();
    TEST_ASSERT_TRUE(s.commit(recordOn(3)).ok());
    const uint32_t gen = s.generation();

    blobs.failNextWrite(kConfigKeyA);
    blobs.failNextWrite(kConfigKeyB);
    const CommitResult r = s.commit(recordOn(7));
    TEST_ASSERT_EQUAL((int)CommitStatus::StorageError, (int)r.status);
    TEST_ASSERT_EQUAL_UINT8(3, s.saved().bridge.record.aux);
    TEST_ASSERT_EQUAL_UINT32(gen, s.generation());

    TrikletSettings again;
    (void)again.load();
    TEST_ASSERT_EQUAL_UINT8(3, again.saved().bridge.record.aux);
}

void test_an_invalid_document_is_refused_and_nothing_changes()
{
    TrikletSettings s;
    (void)s.load();
    BridgeConfig b = s.saved().bridge;
    b.enabledModes = 0;
    const CommitResult r = s.commit(b);
    TEST_ASSERT_EQUAL((int)CommitStatus::Invalid, (int)r.status);
    TEST_ASSERT_EQUAL((int)ConfigField::EnabledModes, (int)r.verdict.field);
    TEST_ASSERT_EQUAL_UINT16(0, blobs.rawLength(kConfigKeyA));
    TEST_ASSERT_TRUE(s.saved().bridge.enabledModes != 0);
}

void test_the_flags_round_trip()
{
    TrikletSettings s;
    (void)s.load();
    BridgeConfig b = s.saved().bridge;
    b.cameraFunction = false;
    b.osdSend = false;
    TEST_ASSERT_TRUE(s.commit(b).ok());

    TrikletSettings again;
    (void)again.load();
    TEST_ASSERT_FALSE(again.saved().bridge.cameraFunction);
    TEST_ASSERT_FALSE(again.saved().bridge.osdSend);
}

void test_check_agrees_with_commit_and_writes_nothing()
{
    TrikletSettings s;
    (void)s.load();
    BridgeConfig b = s.saved().bridge;
    b.enabledModes = 0;
    const Verdict v = s.check(b);
    TEST_ASSERT_FALSE(v.ok);
    TEST_ASSERT_EQUAL((int)ConfigField::EnabledModes, (int)v.field);
    TEST_ASSERT_TRUE(s.check(recordOn(4)).ok);
    TEST_ASSERT_EQUAL_UINT16(0, blobs.rawLength(kConfigKeyA));
}

static void storePairedDocument()
{
    PairSet paired;
    paired.records[0].slot = 1;
    paired.records[0].model = CameraModel::GoPro;
    paired.records[0].bondLen = 1;
    ConfigDocument doc = ConfigDefaults::make(paired);
    doc.bridge.record.aux = 6;
    TEST_ASSERT_TRUE(doc.cameras[0].used());
    TEST_ASSERT_TRUE(seedInService(paired, doc));
}

void test_a_paired_camera_loads_with_its_entry_and_the_controls()
{
    storePairedDocument();
    TrikletSettings s;
    TEST_ASSERT_EQUAL((int)LoadResult::Ok, (int)s.load());
    TEST_ASSERT_TRUE(s.pairs().records[0].used());
    TEST_ASSERT_TRUE(s.saved().cameras[0].used());
    TEST_ASSERT_EQUAL_UINT8(6, s.saved().bridge.record.aux);
}

void test_a_camera_no_pair_record_backs_is_dropped()
{
    storePairedDocument();
    TEST_ASSERT_TRUE(blobErase(kPairKeyA));
    TEST_ASSERT_TRUE(blobErase(kPairKeyB));
    TrikletSettings s;
    (void)s.load();
    for (uint8_t i = 0; i < kCameraSlots; i++)
    {
        TEST_ASSERT_FALSE(s.saved().cameras[i].used());
    }
    TEST_ASSERT_EQUAL_UINT8(6, s.saved().bridge.record.aux);
}

void test_a_save_with_a_camera_paired_lands_and_keeps_the_camera()
{
    storePairedDocument();
    TrikletSettings s;
    (void)s.load();
    BridgeConfig b = s.saved().bridge;
    b.osdSend = false;
    TEST_ASSERT_TRUE(s.check(b).ok);
    TEST_ASSERT_TRUE(s.commit(b).ok());

    TrikletSettings again;
    (void)again.load();
    TEST_ASSERT_FALSE(again.saved().bridge.osdSend);
    TEST_ASSERT_TRUE(again.saved().cameras[0].used());
    TEST_ASSERT_TRUE(again.pairs().records[0].used());
}

int main()
{
    UNITY_BEGIN();
    RUN_TEST(test_a_blank_store_loads_valid_defaults);
    RUN_TEST(test_loading_writes_nothing);
    RUN_TEST(test_a_commit_round_trips_through_a_reload);
    RUN_TEST(test_the_first_commit_fills_both_keys);
    RUN_TEST(test_a_failed_write_changes_nothing);
    RUN_TEST(test_an_invalid_document_is_refused_and_nothing_changes);
    RUN_TEST(test_the_flags_round_trip);
    RUN_TEST(test_check_agrees_with_commit_and_writes_nothing);
    RUN_TEST(test_a_paired_camera_loads_with_its_entry_and_the_controls);
    RUN_TEST(test_a_camera_no_pair_record_backs_is_dropped);
    RUN_TEST(test_a_save_with_a_camera_paired_lands_and_keeps_the_camera);
    return UNITY_END();
}
