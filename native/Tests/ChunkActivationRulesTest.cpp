#include "ChunkActivationRules.h"

#include <cassert>
#include <string>
#include <vector>

int main()
{
    using Nightfall::Chunks::Reconcile;
    using Ids = std::vector<std::string>;

    const auto Initial = Reconcile(Ids{}, Ids{"quarantine-row", "east-floodworks"});
    assert((Initial.Active == Ids{"quarantine-row", "east-floodworks"}));
    assert((Initial.Activated == Ids{"quarantine-row", "east-floodworks"}));
    assert(Initial.Deactivated.empty());

    const auto Stable = Reconcile(Initial.Active, Ids{"quarantine-row", "east-floodworks"});
    assert(Stable.Activated.empty());
    assert(Stable.Deactivated.empty());

    const auto Moved = Reconcile(Stable.Active, Ids{"east-floodworks", "signal-railway"});
    assert((Moved.Active == Ids{"east-floodworks", "signal-railway"}));
    assert((Moved.Activated == Ids{"signal-railway"}));
    assert((Moved.Deactivated == Ids{"quarantine-row"}));

    const auto Duplicate = Reconcile(Moved.Active,
        Ids{"signal-railway", "signal-railway", "east-floodworks"});
    assert((Duplicate.Active == Ids{"signal-railway", "east-floodworks"}));
    assert(Duplicate.Activated.empty());
    assert(Duplicate.Deactivated.empty());

    const auto Unloaded = Reconcile(Duplicate.Active, Ids{});
    assert(Unloaded.Active.empty());
    assert(Unloaded.Activated.empty());
    assert((Unloaded.Deactivated == Ids{"signal-railway", "east-floodworks"}));
}
