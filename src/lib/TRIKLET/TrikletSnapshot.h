#pragma once

#include <stdint.h>

#include "SnapshotJson.h"

static const uint16_t kTrikletSections =
    SnapshotSection::All & ~(SnapshotSection::Fc | SnapshotSection::Rc | SnapshotSection::Entry |
                             SnapshotSection::Identify | SnapshotSection::Monitor | SnapshotSection::FcSupported |
                             SnapshotSection::Osd | SnapshotSection::Network | SnapshotSection::Update);

static const uint16_t kTrikletJsonBytes = 4096;
