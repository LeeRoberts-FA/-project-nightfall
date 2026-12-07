#include "BlackwaterData.h"
#include "ReconRules.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Animation/AnimSequence.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNightfallBlackwaterDataTest, "Nightfall.Blackwater.District",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNightfallBlackwaterDataTest::RunTest(const FString& Parameters)
{
    FBlackwaterData Data;
    if (!TestTrue(TEXT("The published district manifest resolves"), FBlackwaterData::Load(Data)))
    {
        return false;
    }
    TestEqual(TEXT("Recon has three survey sites"), Data.Sites.Num(), int32(Nightfall::Recon::SiteCount));
    TestEqual(TEXT("The east railway has a district name"), Data.DistrictAt(9240), FString(TEXT("Signal Railway")));
    TestEqual(TEXT("The map catalog loads its base map"), Data.Maps.Num(), 1);
    TestEqual(TEXT("The DLC catalog loads its expansion"), Data.DLCs.Num(), 1);
    TestEqual(TEXT("The province catalog resolves the Blackwater world"), Data.Provinces.Num(), 1);
    const FBlackwaterProvince* Province = Data.ProvinceForMap(Data.Id);
    TestNotNull(TEXT("The base map has a province record"), Province);
    if (Province)
    {
        TestTrue(TEXT("The west boundary is included"), Province->Contains(FVector2D(-13500, -7300)));
        TestFalse(TEXT("The east boundary is exclusive"), Province->Contains(FVector2D(13500, 0)));
        TestEqual(TEXT("The world exposes three biome definitions"), Province->Biomes.Num(), 3);
        const FBlackwaterBiome* RailwayBiome = Data.BiomeAt(Province->Id, FVector2D(9240, 0));
        TestNotNull(TEXT("The east chunk resolves a biome"), RailwayBiome);
        if (RailwayBiome)
        {
            TestEqual(TEXT("The railway biome has a stable ID"), RailwayBiome->Id, FString(TEXT("railway-yard")));
        }
        TestEqual(TEXT("The base world exposes two spawn clusters"), Province->SpawnClusters.Num(), 2);
    }
    const TSet<FString> NoDLCs;
    const TSet<FString> AftershockInstalled{TEXT("blackwater-aftershock")};
    const TSet<FString> UnknownDLCInstalled{TEXT("unlisted-expansion")};
    TestTrue(TEXT("An empty installed-DLC set is valid"), Data.IsAvailabilityValid(NoDLCs));
    TestTrue(TEXT("A catalogued installed DLC is valid"), Data.IsAvailabilityValid(AftershockInstalled));
    TestFalse(TEXT("Unknown installed DLC IDs are rejected"), Data.IsAvailabilityValid(UnknownDLCInstalled));
    TestTrue(TEXT("The base map is available without DLC"), Data.IsMapAvailable(Data.Id, NoDLCs));
    TestTrue(TEXT("The base province is available without DLC"),
        Data.IsProvinceAvailable(TEXT("blackwater-province"), NoDLCs));
    FBlackwaterData GatedProvince = Data;
    GatedProvince.Provinces[0].Availability.RequiredDLCIds.Add(TEXT("blackwater-aftershock"));
    TestFalse(TEXT("A province requiring DLC is unavailable before installation"),
        GatedProvince.IsProvinceAvailable(TEXT("blackwater-province"), NoDLCs));
    TestTrue(TEXT("A province requiring DLC is available after installation"),
        GatedProvince.IsProvinceAvailable(TEXT("blackwater-province"), AftershockInstalled));
    TestTrue(TEXT("The base spawn cluster is available"),
        Data.IsSpawnClusterAvailable(TEXT("blackwater-province"), TEXT("west-shelter"), NoDLCs));
    TestFalse(TEXT("An expansion spawn cluster requires its DLC"),
        Data.IsSpawnClusterAvailable(TEXT("blackwater-province"), TEXT("aftershock-overlook"), NoDLCs));
    TestTrue(TEXT("The expansion spawn cluster activates when installed"),
        Data.IsSpawnClusterAvailable(TEXT("blackwater-province"), TEXT("aftershock-overlook"), AftershockInstalled));
    TestFalse(TEXT("Unknown provinces are unavailable"), Data.IsProvinceAvailable(TEXT("missing"), NoDLCs));
    TestNull(TEXT("Coordinates outside biomes resolve no biome"), Data.BiomeAt(TEXT("blackwater-province"), FVector2D(13500, 0)));
    TestFalse(TEXT("Unknown maps are unavailable"), Data.IsMapAvailable(TEXT("missing-map"), NoDLCs));
    FBlackwaterData DLCMap = Data;
    DLCMap.Maps[0].DLCId = TEXT("blackwater-aftershock");
    TestFalse(TEXT("A DLC map is unavailable until installed"), DLCMap.IsMapAvailable(Data.Id, NoDLCs));
    TestTrue(TEXT("A DLC map is available when installed"), DLCMap.IsMapAvailable(Data.Id, AftershockInstalled));
    const FBlackwaterChunk* Railway = Data.ChunkAt(9240);
    TestNotNull(TEXT("The railway chunk owns its matching location"), Railway);
    if (Railway)
    {
        TestEqual(TEXT("The railway chunk has a stable ID"), Railway->Id, FString(TEXT("signal-railway")));
    }
    const FBlackwaterChunk* Floodworks = Data.ChunkAt(-900);
    TestNotNull(TEXT("The boundary belongs to the eastern chunk"), Floodworks);
    if (Floodworks)
    {
        TestEqual(TEXT("Chunk boundaries select the next owner"), Floodworks->Id,
            FString(TEXT("east-floodworks")));
    }
    const TArray<const FBlackwaterChunk*> MidpointCandidates = Data.ChunksToActivate(2500, NoDLCs);
    TestEqual(TEXT("A chunk midpoint activates only its owner"), MidpointCandidates.Num(), 1);
    const TArray<const FBlackwaterChunk*> PlayerAndPatrolCandidates =
        Data.ChunksToActivate(TArray<double>{9000, 6800}, NoDLCs);
    TestEqual(TEXT("A patrol retains its chunk when all players move beyond the preload range"),
        PlayerAndPatrolCandidates.Num(), 2);
    if (PlayerAndPatrolCandidates.Num() == 2)
    {
        TestEqual(TEXT("A distant player's chunk remains active"),
            PlayerAndPatrolCandidates[1]->Id, FString(TEXT("signal-railway")));
        TestEqual(TEXT("The patrol's chunk remains active"),
            PlayerAndPatrolCandidates[0]->Id, FString(TEXT("east-floodworks")));
    }
    const TArray<const FBlackwaterChunk*> SplitSquadCandidates =
        Data.ChunksToActivate(TArray<double>{-10000, 9000}, NoDLCs);
    TestEqual(TEXT("Chunks occupied by both co-op players are retained"), SplitSquadCandidates.Num(), 2);
    const TArray<const FBlackwaterChunk*> BoundaryCandidates = Data.ChunksToActivate(-1000, NoDLCs);
    TestEqual(TEXT("The preload window includes the adjacent chunk"), BoundaryCandidates.Num(), 2);
    if (BoundaryCandidates.Num() == 2)
    {
        TestEqual(TEXT("Adjacent activation candidates stay in world order"),
            BoundaryCandidates[0]->Id, FString(TEXT("quarantine-row")));
        TestEqual(TEXT("The current chunk remains a candidate"),
            BoundaryCandidates[1]->Id, FString(TEXT("east-floodworks")));
    }
    FBlackwaterData WithOptionalDLC = Data;
    WithOptionalDLC.Chunks[1].DLCId = TEXT("blackwater-aftershock");
    WithOptionalDLC.Chunks[1].LevelPackage =
        TEXT("/Game/Nightfall/DLC/Blackwater/Maps/Chunks/Aftershock/L_EastFloodworks");
    TestEqual(TEXT("A DLC chunk is omitted when its DLC is unavailable"),
        WithOptionalDLC.ChunksToActivate(-1000, NoDLCs).Num(), 1);
    TestEqual(TEXT("A DLC chunk activates when its package is installed"),
        WithOptionalDLC.ChunksToActivate(-1000, AftershockInstalled).Num(), 2);
    TestEqual(TEXT("Invalid availability metadata prevents activation"),
        Data.ChunksToActivate(-1000, UnknownDLCInstalled).Num(), 0);
    TestEqual(TEXT("Coordinates outside the world have no activation candidates"),
        Data.ChunksToActivate(13500, NoDLCs).Num(), 0);
    TestNull(TEXT("The chunk manifest rejects coordinates outside the map"), Data.ChunkAt(13500));
    Nightfall::Recon::Progress Squad;
    TestFalse(TEXT("Evacuation begins locked"), Squad.Extract());
    for (uint8 Index : {uint8(2), uint8(0), uint8(1)})
    {
        TestTrue(TEXT("Independent survey accepted"), Squad.Survey(Index));
        TestFalse(TEXT("Duplicate survey rejected"), Squad.Survey(Index));
    }
    TestTrue(TEXT("The last survey opens extraction"), Squad.Extract());
    TestTrue(TEXT("A completed checkpoint is valid"), Squad.IsValid());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNightfallBlackwaterArtTest, "Nightfall.Blackwater.ImportedArt",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNightfallBlackwaterArtTest::RunTest(const FString& Parameters)
{
    const USkeletalMesh* Operative = LoadObject<USkeletalMesh>(
        nullptr, TEXT("/Game/Nightfall/Characters/SK_Operative.SK_Operative"));
    const USkeletalMesh* Infected = LoadObject<USkeletalMesh>(
        nullptr, TEXT("/Game/Nightfall/Characters/SK_Infected.SK_Infected"));
    const UAnimSequence* Walk = LoadObject<UAnimSequence>(
        nullptr, TEXT("/Game/Nightfall/Characters/AN_Walk.AN_Walk"));
    const UStaticMesh* PumpStation = LoadObject<UStaticMesh>(
        nullptr, TEXT("/Game/Nightfall/Kit/SM_PumpStation.SM_PumpStation"));
    TestNotNull(TEXT("The operative mesh loaded"), Operative);
    TestNotNull(TEXT("The infected mesh loaded"), Infected);
    TestNotNull(TEXT("The walking animation loaded"), Walk);
    TestNotNull(TEXT("The pump station mesh loaded"), PumpStation);
    if (Operative && Infected && Walk)
    {
        TestTrue(TEXT("Both bodies use the exported rig"), Operative->GetSkeleton() == Infected->GetSkeleton());
        TestTrue(TEXT("The motion uses that same rig"), Walk->GetSkeleton() == Operative->GetSkeleton());
        TestTrue(TEXT("Walking has an actual duration"), Walk->GetPlayLength() > .75f);
    }
    return true;
}
#endif
