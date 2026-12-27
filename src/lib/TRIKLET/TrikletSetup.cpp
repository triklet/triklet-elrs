#if defined(USE_TRIKLET)

#include "TrikletSetup.h"

#include "options.h"

#include "CameraStack.h"
#include "Diagnostics.h"
#include "Identity.h"
#include "PairPersist.h"
#include "RtosWord.h"
#include "SetupApply.h"
#include "SetupStage.h"
#include "Store.h"
#include "TrikletLoop.h"
#include "TrikletSnapshot.h"
#include "TrikletWebEdits.h"

namespace
{

TrikletSettings *settings = nullptr;
RtosWord<bool> webUp(false);
bool storeOpen = false;
bool reconciled = false;

const Diagnostics kNoConditions;

} // namespace

void trikletSetupPrepare(TrikletSettings &s)
{
    settings = &s;
    SetupStageCut cut;
    cut.sections = kTrikletSections;
    cut.filter = trikletWebFilter;
    setupStageBegin(s.runtime(), cut);
}

void trikletSetupWebUp()
{
    webUp.set(true);
}

bool trikletSetupWebIsUp()
{
    return webUp.get();
}

void trikletSetupOpen()
{
    if (!storeOpen && webUp.get())
    {
        storeWritesAllow(true);
        storeOpen = true;
    }
    if (storeOpen && !reconciled)
    {
        reconciled = cameraStackReconcileBonds();
    }
}

void trikletSetupPublish(uint32_t now, const FcLinkFacts &fc)
{
    if (setupStageDue(now))
    {
        SnapshotSources src;
        src.mode = BridgeMode::Setup;
        src.link = fc;
        src.target = product_name;
        src.firmware = version;
        src.maxAux = trikletLinkAux();
        (void)setupStagePublish(now, src, kNoConditions);
    }
}

bool setupFactoryErase()
{
    return identityFactoryReset();
}

bool cameraPersistPaired(CameraRecord &record)
{
    return settings->runtime().persistPaired(record);
}

void cameraReleaseBond(const CameraRecord &record)
{
    settings->runtime().releaseBond(record);
}

bool cameraMakeRoomForBond(const CameraRecord &record)
{
    return settings->runtime().makeRoomForBond(record);
}

bool cameraPairingWouldReplaceSet()
{
    return settings->runtime().pairingWouldReplaceStoredSet();
}

#endif
