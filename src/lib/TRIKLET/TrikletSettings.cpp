#if defined(USE_TRIKLET) || defined(UNIT_TEST)

#include "TrikletSettings.h"

LoadResult TrikletSettings::load()
{
    runtime_.load();
    return runtime_.configResult();
}

static ConfigDocument doc;

static const ConfigDocument &with(const ConfigDocument &saved, const BridgeConfig &next)
{
    doc = saved;
    doc.bridge = next;
    return doc;
}

Verdict TrikletSettings::check(const BridgeConfig &next) const
{
    return runtime_.check(with(runtime_.document(), next));
}

CommitResult TrikletSettings::commit(const BridgeConfig &next)
{
    return runtime_.commit(with(runtime_.document(), next));
}

#endif
