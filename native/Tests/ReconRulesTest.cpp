#include "NightfallInputRules.h"
#include "ReconRules.h"

#include <algorithm>
#include <array>
#include <cassert>
#include <limits>

int main()
{
    using Nightfall::Input::ApplyStickDeadZone;
    assert(ApplyStickDeadZone(.12f, .12f) == 0.f);
    assert(ApplyStickDeadZone(-.12f, .12f) == 0.f);
    assert(std::abs(ApplyStickDeadZone(.6f, .2f) - .5f) < 1e-6f);
    assert(std::abs(ApplyStickDeadZone(-.6f, .2f) + .5f) < 1e-6f);
    assert(ApplyStickDeadZone(2.f, .12f) == 1.f);
    assert(ApplyStickDeadZone(-1.f, 1.f) == -1.f);
    assert(ApplyStickDeadZone(.5f, -1.f) == .5f);
    assert(ApplyStickDeadZone(.1f, std::numeric_limits<float>::quiet_NaN()) == 0.f);
    assert(ApplyStickDeadZone(std::numeric_limits<float>::infinity(), .12f) == 0.f);

    using namespace Nightfall::Recon;
    std::array<std::uint8_t, 3> Order{0, 1, 2};
    int Playthroughs = 0;
    do
    {
        Progress Party;
        assert(Party.IsValid());
        assert(!Party.CanExtract());
        assert(!Party.Extract());
        assert(!Party.Survey(SiteCount));
        assert(!Party.Recover(CacheCount));
        for (auto Site : Order)
        {
            assert(Party.Survey(Site));
            assert(!Party.Survey(Site));
        }
        assert(Party.Reports() == 3 && Party.Experience() == 300 && Party.CanExtract());
        assert(Party.Recover(1) && !Party.Recover(1));
        const Progress Checkpoint = Party;
        Party = Checkpoint;
        assert(Party.IsValid() && Party.Recover(0) && Party.Experience() == 380);
        assert(Party.Extract());
        assert(Party.Complete && Party.Experience() == 530);
        assert(!Party.CanExtract() && !Party.Extract() && !Party.Survey(0) && !Party.Recover(0));
        ++Playthroughs;
    } while (std::next_permutation(Order.begin(), Order.end()));
    assert(Playthroughs == 6);

    assert(!(Progress{0xff, 0, false}.IsValid()));
    assert(!(Progress{0, 0xff, false}.IsValid()));
    assert(!(Progress{0b011, 0, true}.IsValid()));
    assert(InReach(260.0 * 260.0, 260.0));
    assert(!InReach(260.0 * 260.0 + 1, 260.0));
    assert(!InReach(-1., 260.0));
    assert(!InReach(std::numeric_limits<double>::quiet_NaN(), 260.0));
    assert(!InReach(1., std::numeric_limits<double>::infinity()));

    // NF-GAME-001: a completed checkpoint must start a new expedition on load.
    {
        Progress Restored;
        const Progress Completed{AllSites, AllCaches, true};
        assert(Completed.IsValid());
        assert(RestoreFromCheckpoint(Completed, Restored));
        assert(Restored.Surveyed == 0 && Restored.Supplies == 0 && !Restored.Complete);
        assert(Restored.IsValid() && !Restored.CanExtract());
        const Progress CompletedNoSupplies{AllSites, 0, true};
        assert(RestoreFromCheckpoint(CompletedNoSupplies, Restored));
        assert(Restored.Surveyed == 0 && Restored.Supplies == 0 && !Restored.Complete);

        // An incomplete valid checkpoint is kept exactly.
        for (const Progress Incomplete : {Progress{}, Progress{0b011, 0b01, false}, Progress{AllSites, AllCaches, false}})
        {
            assert(Incomplete.IsValid() && !Incomplete.Complete);
            Restored = Progress{0xff, 0xff, true};
            assert(RestoreFromCheckpoint(Incomplete, Restored));
            assert(Restored.Surveyed == Incomplete.Surveyed && Restored.Supplies == Incomplete.Supplies
                && Restored.Complete == Incomplete.Complete);
        }

        // An invalid checkpoint is rejected and leaves the output untouched.
        for (const Progress Invalid : {Progress{0xff, 0, false}, Progress{0, 0xff, false}, Progress{0b011, 0, true}})
        {
            assert(!Invalid.IsValid());
            Restored = Progress{0b001, 0b10, false};
            assert(!RestoreFromCheckpoint(Invalid, Restored));
            assert(Restored.Surveyed == 0b001 && Restored.Supplies == 0b10 && !Restored.Complete);
        }
    }

    const auto Recruit = GetTuning(Difficulty::Recruit);
    const auto Veteran = GetTuning(Difficulty::Veteran);
    const auto Nightmare = GetTuning(Difficulty::Nightmare);
    assert(Recruit.EnemyDamage < Veteran.EnemyDamage && Veteran.EnemyDamage < Nightmare.EnemyDamage);
    assert(Recruit.EnemySpeed < Veteran.EnemySpeed && Veteran.EnemySpeed < Nightmare.EnemySpeed);
    assert(Recruit.EnemyHealth < Veteran.EnemyHealth && Veteran.EnemyHealth < Nightmare.EnemyHealth);
    assert(Nightmare.ExtraPatrols > Recruit.ExtraPatrols);
}
