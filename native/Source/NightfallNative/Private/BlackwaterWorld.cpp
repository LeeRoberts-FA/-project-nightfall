#include "BlackwaterWorld.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/SkyAtmosphere.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"
#include "ChunkActivationRules.h"

#include <cstddef>
#include <vector>

namespace
{
const FName Cube(TEXT("Cube"));
const FName Asphalt(TEXT("Asphalt"));
const FName Road(TEXT("RoadMark"));
const FName Concrete(TEXT("Concrete"));
const FName Brick(TEXT("Brick"));
const FName Steel(TEXT("Steel"));
const FName Rust(TEXT("Rust"));
const FName Hazard(TEXT("Hazard"));
const FName Glass(TEXT("Windows"));
const FName WarmGlass(TEXT("WarmWindows"));
const FName Water(TEXT("Water"));

const FLinearColor QuietBlue(.18f, .46f, 1.f);
const FLinearColor WarmAmber(1.f, .50f, .16f);
const FLinearColor SignalGold(1.f, .73f, .27f);
const FLinearColor SignalGreen(.15f, 1.f, .65f);
}

ABlackwaterWorld::ABlackwaterWorld()
{
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("DistrictRoot"));
    RootComponent->SetMobility(EComponentMobility::Static);
    bReplicates = false;
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.TickInterval = .25f;
}

void ABlackwaterWorld::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    TSet<FString> DesiredIds;
    const TSet<FString> NoInstalledDLCs;
    bool bHasPlayer = false;
    for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
    {
        const APlayerController* Controller = It->Get();
        const APawn* Pawn = Controller ? Controller->GetPawn() : nullptr;
        if (!Pawn)
        {
            continue;
        }
        bHasPlayer = true;
        const double X = Pawn->GetActorLocation().X;
        for (const FBlackwaterChunk* Candidate : ChunkData.ChunksToActivate(X, NoInstalledDLCs))
        {
            DesiredIds.Add(Candidate->Id);
        }
    }
    if (!bHasPlayer)
    {
        return;
    }
    TArray<const FBlackwaterChunk*> Desired;
    for (const FBlackwaterChunk& Chunk : ChunkData.Chunks)
    {
        if (DesiredIds.Contains(Chunk.Id))
        {
            Desired.Add(&Chunk);
        }
    }
    ApplyChunkActivation(Desired);
}

UStaticMesh* ABlackwaterWorld::MeshFor(FName Name)
{
    if (const TObjectPtr<UStaticMesh>* Found = Meshes.Find(Name))
    {
        return Found->Get();
    }
    FString Reference;
    if (Name == Cube)
    {
        Reference = TEXT("/Engine/BasicShapes/Cube.Cube");
    }
    else
    {
        const FString Asset = TEXT("SM_") + Name.ToString();
        Reference = FString::Printf(TEXT("/Game/Nightfall/Kit/%s.%s"), *Asset, *Asset);
    }
    UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *Reference);
    Meshes.Add(Name, Mesh);
    return Mesh;
}

UMaterialInterface* ABlackwaterWorld::MaterialFor(FName Name)
{
    if (const TObjectPtr<UMaterialInterface>* Found = Materials.Find(Name))
    {
        return Found->Get();
    }
    const FString Asset = TEXT("M_") + Name.ToString();
    const FString Reference = FString::Printf(TEXT("/Game/Nightfall/Materials/%s.%s"), *Asset, *Asset);
    UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, *Reference);
    Materials.Add(Name, Material);
    return Material;
}

void ABlackwaterWorld::Place(FName Name, FName Material, const FVector& Center, const FVector& Size,
    const FRotator& Rotation, bool bCollision)
{
    const FBlackwaterChunk* OwnerChunk = bBuildingPersistent ? nullptr : ChunkAt(Center.X);
    if (!bBuildingPersistent && !OwnerChunk)
    {
        UE_LOG(LogTemp, Error, TEXT("Blackwater geometry at X=%.1f has no chunk owner"), Center.X);
        return;
    }
    if (OwnerChunk && OwnerChunk->Id != BuildingChunkId)
    {
        return;
    }
    UStaticMesh* Mesh = MeshFor(Name);
    if (!Mesh)
    {
        return;
    }
    const FString ChunkId = OwnerChunk ? OwnerChunk->Id : FString(TEXT("persistent"));
    const FName Bucket(*FString::Printf(TEXT("%s_%s_%d_%s"), *Name.ToString(), *Material.ToString(),
        bCollision, *ChunkId));
    TObjectPtr<UHierarchicalInstancedStaticMeshComponent>& Batch = Instances.FindOrAdd(Bucket);
    if (!Batch)
    {
        Batch = NewObject<UHierarchicalInstancedStaticMeshComponent>(this);
        AddInstanceComponent(Batch);
        Batch->SetupAttachment(RootComponent);
        Batch->SetMobility(EComponentMobility::Static);
        Batch->SetStaticMesh(Mesh);
        Batch->SetCollisionProfileName(bCollision ? FName(TEXT("BlockAll")) : FName(TEXT("NoCollision")));
        Batch->SetCanEverAffectNavigation(false);
        if (OwnerChunk)
        {
            AddChunkComponent(ChunkId, Batch);
            Batch->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        }
        if (!Material.IsNone())
        {
            Batch->SetMaterial(0, MaterialFor(Material));
        }
        InstanceChunkIds.Add(Bucket, ChunkId);
        InstanceCollision.Add(Bucket, bCollision);
    }
    const FBoxSphereBounds Bounds = Mesh->GetBounds();
    const FVector Extents = Bounds.BoxExtent * 2;
    const FVector Scale(Size.X / FMath::Max(Extents.X, 1.), Size.Y / FMath::Max(Extents.Y, 1.),
        Size.Z / FMath::Max(Extents.Z, 1.));
    const FVector AdjustedCenter = Center - Rotation.RotateVector(Bounds.Origin * Scale);
    Batch->AddInstance(FTransform(Rotation, AdjustedCenter, Scale));
}

void ABlackwaterWorld::Box(FName Material, const FVector& Center, const FVector& Size, bool bCollision, double Yaw)
{
    Place(Cube, Material, Center, Size, FRotator(0, Yaw, 0), bCollision);
}

void ABlackwaterWorld::Kit(FName Asset, const FVector& Base, const FVector& Size, double Yaw, bool bCollision)
{
    Place(Asset, NAME_None, Base + FVector(0, 0, Size.Z * .5), Size, FRotator(0, Yaw, 0), bCollision);
}

UPointLightComponent* ABlackwaterWorld::Lamp(const FVector& Position, const FLinearColor& Color,
    float Intensity, float Radius, bool bShadows)
{
    if (GetNetMode() == NM_DedicatedServer)
    {
        return nullptr;
    }
    const FBlackwaterChunk* OwnerChunk = bBuildingPersistent ? nullptr : ChunkAt(Position.X);
    if (!bBuildingPersistent && !OwnerChunk)
    {
        UE_LOG(LogTemp, Error, TEXT("Blackwater light at X=%.1f has no chunk owner"), Position.X);
        return nullptr;
    }
    if (OwnerChunk && OwnerChunk->Id != BuildingChunkId)
    {
        return nullptr;
    }
    UPointLightComponent* Light = NewObject<UPointLightComponent>(this);
    AddInstanceComponent(Light);
    Light->SetupAttachment(RootComponent);
    Light->SetRelativeLocation(Position);
    if (OwnerChunk)
    {
        AddChunkComponent(OwnerChunk->Id, Light);
    }
    Light->SetIntensityUnits(ELightUnits::Lumens);
    Light->SetIntensity(Intensity);
    Light->SetLightColor(Color);
    Light->SetAttenuationRadius(Radius);
    Light->SetSourceRadius(26);
    Light->SetCastShadows(bShadows);
    Light->RegisterComponent();
    return Light;
}

void ABlackwaterWorld::Sign(const FText& Text, const FVector& Position, double Yaw, float Height, const FColor& Color)
{
    if (GetNetMode() == NM_DedicatedServer)
    {
        return;
    }
    const FBlackwaterChunk* OwnerChunk = bBuildingPersistent ? nullptr : ChunkAt(Position.X);
    if (!bBuildingPersistent && !OwnerChunk)
    {
        UE_LOG(LogTemp, Error, TEXT("Blackwater sign at X=%.1f has no chunk owner"), Position.X);
        return;
    }
    if (OwnerChunk && OwnerChunk->Id != BuildingChunkId)
    {
        return;
    }
    UTextRenderComponent* Lettering = NewObject<UTextRenderComponent>(this);
    AddInstanceComponent(Lettering);
    Lettering->SetupAttachment(RootComponent);
    Lettering->SetRelativeLocation(Position);
    if (OwnerChunk)
    {
        AddChunkComponent(OwnerChunk->Id, Lettering);
    }
    Lettering->SetRelativeRotation(FRotator(0, Yaw, 0));
    Lettering->SetText(Text);
    Lettering->SetHorizontalAlignment(EHTA_Center);
    Lettering->SetWorldSize(Height);
    Lettering->SetTextRenderColor(Color);
    Lettering->RegisterComponent();
}

void ABlackwaterWorld::Build(const FBlackwaterData& Data)
{
    if (bBuilt)
    {
        return;
    }
    bBuilt = true;
    ChunkData = Data;
    bBuildingPersistent = true;
    GroundAndRoads(Data);
    bBuildingPersistent = false;
    for (const auto& [Key, Batch] : Instances)
    {
        Batch->RegisterComponent();
    }
    UpdateChunkActivation(Data.Spawn.X, {});
    Lighting();
}

const FBlackwaterChunk* ABlackwaterWorld::ChunkAt(double X) const
{
    return ChunkData.ChunkAt(X);
}

void ABlackwaterWorld::AddChunkComponent(const FString& ChunkId, USceneComponent* Component)
{
    Component->SetVisibility(false, true);
    Component->SetHiddenInGame(true, true);
    ChunkComponents.FindOrAdd(ChunkId).Add(Component);
}

void ABlackwaterWorld::BuildChunk(const FString& ChunkId)
{
    if (ChunkComponents.Contains(ChunkId))
    {
        return;
    }
    if (!ChunkData.Chunks.ContainsByPredicate([&ChunkId](const FBlackwaterChunk& Chunk)
        { return Chunk.Id == ChunkId; }))
    {
        UE_LOG(LogTemp, Error, TEXT("Cannot build unknown Blackwater chunk '%s'"), *ChunkId);
        return;
    }

    BuildingChunkId = ChunkId;
    Quarantine(ChunkData);
    IndustrialYard(ChunkData);
    RailDistrict(ChunkData);
    Landmarks(ChunkData);
    BuildingChunkId.Empty();
    for (const auto& [Bucket, Batch] : Instances)
    {
        if (InstanceChunkIds.FindRef(Bucket) == ChunkId)
        {
            Batch->RegisterComponent();
        }
    }
    UpdateSignals(SignalProgress);
}

void ABlackwaterWorld::UnloadChunk(const FString& ChunkId)
{
    if (TArray<TObjectPtr<USceneComponent>>* Components = ChunkComponents.Find(ChunkId))
    {
        for (USceneComponent* Component : *Components)
        {
            if (Component)
            {
                Component->DestroyComponent();
            }
        }
    }
    ChunkComponents.Remove(ChunkId);

    TArray<FName> BucketsToRemove;
    for (const TPair<FName, FString>& Instance : InstanceChunkIds)
    {
        if (Instance.Value == ChunkId)
        {
            BucketsToRemove.Add(Instance.Key);
        }
    }
    for (const FName& Bucket : BucketsToRemove)
    {
        Instances.Remove(Bucket);
        InstanceChunkIds.Remove(Bucket);
        InstanceCollision.Remove(Bucket);
    }

    for (int32 Index = 0; Index < ChunkData.Sites.Num(); ++Index)
    {
        const FBlackwaterChunk* Owner = ChunkAt(ChunkData.Sites[Index].Location.X);
        if (Owner && Owner->Id == ChunkId)
        {
            SurveyLights.Remove(Index);
        }
    }
    const FBlackwaterChunk* ExtractionOwner = ChunkAt(ChunkData.Extraction.Location.X);
    if (ExtractionOwner && ExtractionOwner->Id == ChunkId)
    {
        ExtractionLight = nullptr;
    }
}

void ABlackwaterWorld::SetChunkActive(const FString& ChunkId, bool bActive)
{
    if (bActive)
    {
        BuildChunk(ChunkId);
    }
    else
    {
        UnloadChunk(ChunkId);
        return;
    }
    if (TArray<TObjectPtr<USceneComponent>>* Components = ChunkComponents.Find(ChunkId))
    {
        for (USceneComponent* Component : *Components)
        {
            if (Component)
            {
                Component->SetVisibility(bActive, true);
                Component->SetHiddenInGame(!bActive, true);
            }
        }
    }
    for (const TPair<FName, FString>& Instance : InstanceChunkIds)
    {
        if (Instance.Value != ChunkId)
        {
            continue;
        }
        if (TObjectPtr<UHierarchicalInstancedStaticMeshComponent>* Batch = Instances.Find(Instance.Key))
        {
            const bool bCollision = InstanceCollision.FindRef(Instance.Key);
            (*Batch)->SetCollisionEnabled(bActive && bCollision
                ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
        }
    }
}

void ABlackwaterWorld::ApplyChunkActivation(const TArray<const FBlackwaterChunk*>& Candidates)
{
    std::vector<FString> Current;
    std::vector<FString> Desired;
    Current.reserve(static_cast<std::size_t>(ActiveChunkIds.Num()));
    Desired.reserve(static_cast<std::size_t>(Candidates.Num()));
    for (const FString& ChunkId : ActiveChunkIds)
    {
        Current.push_back(ChunkId);
    }
    for (const FBlackwaterChunk* Candidate : Candidates)
    {
        if (Candidate)
        {
            Desired.push_back(Candidate->Id);
        }
    }
    const auto Delta = Nightfall::Chunks::Reconcile(Current, Desired);
    for (const FString& ChunkId : Delta.Deactivated)
    {
        SetChunkActive(ChunkId, false);
    }
    for (const FString& ChunkId : Delta.Activated)
    {
        SetChunkActive(ChunkId, true);
    }
    ActiveChunkIds.Reset();
    for (const FString& ChunkId : Delta.Active)
    {
        ActiveChunkIds.Add(ChunkId);
    }
}

void ABlackwaterWorld::UpdateChunkActivation(double X, const TSet<FString>& InstalledDLCIds)
{
    ApplyChunkActivation(ChunkData.ChunksToActivate(X, InstalledDLCIds));
}

void ABlackwaterWorld::GroundAndRoads(const FBlackwaterData& Data)
{
    const double HalfX = Data.Bounds.X * .5;
    const double HalfY = Data.Bounds.Y * .5;
    Box(Asphalt, FVector(0, 0, -65), FVector(Data.Bounds.X, Data.Bounds.Y, 130));
    for (int32 Index = 0; Index < 35; ++Index)
    {
        const double X = -12300 + Index * 720;
        Box(Road, FVector(X, -220, 1), FVector(370, 22, 2), false);
    }
    for (double Side : {-1., 1.})
    {
        Box(Concrete, FVector(0, Side * (HalfY - 105), 170), FVector(Data.Bounds.X, 210, 340));
        Box(Concrete, FVector(Side * (HalfX - 105), 0, 170), FVector(210, Data.Bounds.Y, 340));
        Box(Steel, FVector(0, Side * (HalfY - 105), 375), FVector(Data.Bounds.X, 152, 75), false);
        Box(Steel, FVector(Side * (HalfX - 105), 0, 375), FVector(152, Data.Bounds.Y, 75), false);
        Box(Concrete, FVector(-6200, Side * 6640, 21), FVector(14140, 880, 42));
        for (int32 I = 0; I < 14; ++I)
        {
            const double X = -12350 + I * 1890;
            Box(Concrete, FVector(X, Side * 7190, 355), FVector(210, 250, 710), false);
        }
    }
    for (int32 I = 0; I < 5; ++I)
    {
        Box(Road, FVector(-10140 + I * 122, 720, 1.5), FVector(62, 620, 3), false);
    }
}

void ABlackwaterWorld::Quarantine(const FBlackwaterData& Data)
{
    for (double Side : {-1., 1.})
    {
        for (int32 I = 0; I < 7; ++I)
        {
            const double X = -12200 + I * 1800;
            const double Y = Side * 5960;
            const double Height = 830 + ((I * 19) % 5) * 164;
            Box(I % 3 ? Brick : Concrete, FVector(X, Y, Height * .5), FVector(1680, 1410, Height));
            Box(Concrete, FVector(X, Y, Height + 20), FVector(1755, 1473, 40), false);
            Box(Steel, FVector(X, Y - Side * 712, 230), FVector(1680, 48, 112), false);
            const double Front = Y - Side * 733;
            for (int32 Floor = 0; Floor < FMath::FloorToInt(Height / 222) - 1; ++Floor)
            {
                for (int32 Bay = 0; Bay < 5; ++Bay)
                {
                    const double WX = X - 680 + Bay * 340;
                    const double Z = 350 + Floor * 215;
                    Box(Concrete, FVector(WX, Front, Z), FVector(192, 25, 150), false);
                    Box((I * 5 + Floor * 3 + Bay) % 11 == 0 ? WarmGlass : Glass,
                        FVector(WX, Front - Side * 15, Z), FVector(167, 12, 124), false);
                    Box(Steel, FVector(WX, Front - Side * 23, Z), FVector(8, 9, 130), false);
                }
            }
            if (I % 2 == 0)
            {
                Kit(TEXT("StreetLamp"), FVector(X - 510, Side * 4570, 0), FVector(320, 190, 620), Side * 90);
                Lamp(FVector(X - 510, Side * 4400, 570), WarmAmber, 3600, 920);
            }
        }
    }
    for (const FVector& Car : {FVector(-9510, -1530, 0), FVector(-2340, 1270, 0), FVector(4800, -3720, 0)})
    {
        Kit(TEXT("Wreck"), Car, FVector(495, 208, 141), 18, true);
    }
    Kit(TEXT("StreetLamp"), Data.Spawn + FVector(-240, 365, -20), FVector(320, 190, 620));
    Lamp(Data.Spawn + FVector(-280, 300, 460), QuietBlue, 1950, 925);
    Sign(NSLOCTEXT("Nightfall", "WestShelter", "WEST SHELTER"), Data.Spawn + FVector(340, -730, 235),
        90, 66, FColor(213, 228, 219));
}

void ABlackwaterWorld::IndustrialYard(const FBlackwaterData& Data)
{
    Box(Concrete, FVector(2790, 3550, 14), FVector(5300, 3540, 28));
    for (double Side : {-1., 1.})
    {
        Box(Concrete, FVector(2850, Side * 5270, 435), FVector(6480, 980, 870));
        Box(Rust, FVector(2850, Side * 4769, 830), FVector(6510, 53, 99), false);
        for (int32 I = 0; I < 11; ++I)
        {
            const double X = -151 + I * 594;
            Box(Steel, FVector(X, Side * 4728, 330), FVector(71, 135, 670), false);
            Box((I % 6 == 0) ? WarmGlass : Glass, FVector(X + 285, Side * 4756, 645),
                FVector(404, 20, 132), false);
        }
    }
    Box(Water, FVector(3250, -5765, 3), FVector(7180, 702, 8), false);
    Box(Concrete, FVector(3240, -5380, 76), FVector(7240, 125, 152));
    for (int32 I = 0; I < 6; ++I)
    {
        const double X = 690 + I * 845;
        Kit(TEXT("ValveTank"), FVector(X, 5680, 0), FVector(530, 532, 850), I * 19, true);
        Lamp(FVector(X, 4960, 397), I % 2 ? QuietBlue : WarmAmber, 1150, 660);
    }
    Kit(TEXT("Barrier"), FVector(1330, 1010, 0), FVector(465, 116, 97), 28, true);
    Kit(TEXT("Barrier"), FVector(4670, 1150, 0), FVector(465, 116, 97), -18, true);
    Kit(TEXT("Container"), FVector(5090, 6110, 0), FVector(605, 242, 256), 6, true);
    Kit(TEXT("Container"), FVector(5780, 6090, 0), FVector(605, 242, 256), -3, true);
    Lamp(Data.Sites[1].Location + FVector(-180, 160, 350), QuietBlue, 3300, 1100, true);
}

void ABlackwaterWorld::RailDistrict(const FBlackwaterData& Data)
{
    const double Start = 5290;
    const double End = 13100;
    const double Length = End - Start;
    const double Center = (Start + End) * .5;
    for (double Y : {-4950., -4060.})
    {
        Box(Rust, FVector(Center, Y, 6), FVector(Length, 263, 12), false);
        for (double Gauge : {-72., 72.})
        {
            Box(Steel, FVector(Center, Y + Gauge, 19), FVector(Length, 15, 21), false);
        }
        for (int32 I = 0; I < 94; ++I)
        {
            Box(Concrete, FVector(Start + I * 83, Y, 12), FVector(25, 206, 17), false);
        }
    }
    Kit(TEXT("Container"), FVector(8030, -6350, 0), FVector(1090, 249, 278), 0, true);
    Kit(TEXT("Container"), FVector(9260, -6350, 0), FVector(1090, 249, 278), 0, true);
    Kit(TEXT("Container"), FVector(11900, -5070, 0), FVector(1090, 249, 278), 0, true);
    for (int32 I = 0; I < 4; ++I)
    {
        const double X = 6730 + I * 1910;
        Kit(TEXT("StreetLamp"), FVector(X, 6630, 0), FVector(320, 190, 620), -90);
        Lamp(FVector(X, 6520, 510), I % 2 == 0 ? QuietBlue : WarmAmber, 2950, 1050);
    }
    Lamp(Data.Sites[2].Location + FVector(-260, -55, 850), SignalGold, 4800, 2000, true);
}

void ABlackwaterWorld::Landmarks(const FBlackwaterData& Data)
{
    const FVector Triage = Data.Sites[0].Location;
    Kit(TEXT("Triage"), Triage + FVector(0, -174, -20), FVector(900, 744, 454));
    Box(Concrete, Triage + FVector(0, -533, 180), FVector(878, 48, 330));
    for (double Side : {-1., 1.})
    {
        Box(Concrete, Triage + FVector(Side * 434, -174, 164), FVector(46, 710, 345));
    }
    Sign(NSLOCTEXT("Nightfall", "TriageName", "TRIAGE CHECKPOINT"), Triage + FVector(0, 214, 327),
        90, 54, FColor(236, 228, 210));
    Lamp(Triage + FVector(0, 40, 264), WarmAmber, 1600, 720, true);

    const FVector Pump = Data.Sites[1].Location;
    Kit(TEXT("PumpStation"), Pump + FVector(0, 495, 9), FVector(1240, 702, 548));
    Box(Concrete, Pump + FVector(0, 762, 163), FVector(1010, 445, 306));
    Sign(NSLOCTEXT("Nightfall", "PumpName", "FLOOD PUMP STATION"), Pump + FVector(0, 119, 306),
        -90, 59, FColor(239, 226, 191));

    const FVector Relay = Data.Sites[2].Location;
    Kit(TEXT("SignalTower"), Relay + FVector(0, -405, -20), FVector(1040, 930, 2280));
    Box(Concrete, Relay + FVector(0, -535, 97), FVector(620, 390, 185));
    Sign(NSLOCTEXT("Nightfall", "RelayName", "RAIL SIGNAL TOWER"), Relay + FVector(0, -175, 290),
        90, 59, FColor(245, 229, 190));

    for (int32 Index = 0; Index < Data.Sites.Num(); ++Index)
    {
        const FVector Origin = Data.Sites[Index].Location;
        const FBlackwaterChunk* OwnerChunk = ChunkAt(Origin.X);
        if (OwnerChunk && OwnerChunk->Id == BuildingChunkId)
        {
            Kit(TEXT("SurveyTerminal"), Origin + FVector(0, 0, -11), FVector(130, 90, 135),
                Index == 1 ? -90 : 90);
            SurveyLights.Add(Index, Lamp(Origin + FVector(0, 0, 146), SignalGold, 1650, 520));
        }
    }
    for (const FBlackwaterSite& Cache : Data.Caches)
    {
        Kit(TEXT("SupplyLocker"), Cache.Location + FVector(0, 0, -20), FVector(177, 82, 136), 90);
        Lamp(Cache.Location + FVector(0, 0, 133), QuietBlue, 750, 370);
    }

    const FVector Pad = Data.Extraction.Location;
    const FBlackwaterChunk* ExtractionOwner = ChunkAt(Pad.X);
    if (ExtractionOwner && ExtractionOwner->Id == BuildingChunkId)
    {
        Box(Concrete, Pad + FVector(0, 0, -25), FVector(850, 840, 53));
        Kit(TEXT("EvacPad"), Pad + FVector(0, 0, -16), FVector(816, 813, 83));
        Sign(NSLOCTEXT("Nightfall", "EvacName", "EVACUATION PAD"), Pad + FVector(0, -445, 219),
            -90, 61, FColor(218, 241, 225));
        ExtractionLight = Lamp(Pad + FVector(0, 0, 365), QuietBlue, 4600, 1420, true);
    }
}

void ABlackwaterWorld::Lighting()
{
    if (GetNetMode() == NM_DedicatedServer)
    {
        return;
    }
    GetWorld()->SpawnActor<ASkyAtmosphere>();
    ADirectionalLight* Moon = GetWorld()->SpawnActor<ADirectionalLight>(
        FVector(0, 0, 1800), FRotator(-24, -38, 0));
    if (Moon)
    {
        UDirectionalLightComponent* Light = CastChecked<UDirectionalLightComponent>(Moon->GetLightComponent());
        Light->SetMobility(EComponentMobility::Movable);
        Light->SetLightColor(FLinearColor(.52, .67, 1.0));
        Light->SetIntensity(3.4f);
        Light->SetAtmosphereSunLight(true);
        Light->SetCastShadows(true);
    }
    ASkyLight* Sky = GetWorld()->SpawnActor<ASkyLight>();
    if (Sky)
    {
        USkyLightComponent* Component = Sky->GetLightComponent();
        Component->SetMobility(EComponentMobility::Movable);
        Component->SetIntensity(.62f);
        Component->SetRealTimeCaptureEnabled(true);
    }
    AExponentialHeightFog* Fog = GetWorld()->SpawnActor<AExponentialHeightFog>();
    if (Fog)
    {
        UExponentialHeightFogComponent* Component = Fog->GetComponent();
        Component->SetFogDensity(.021f);
        Component->SetFogHeightFalloff(.26f);
        Component->SetFogInscatteringColor(FLinearColor(.11, .19, .30));
        Component->SetVolumetricFog(true);
    }
    APostProcessVolume* Grade = GetWorld()->SpawnActor<APostProcessVolume>();
    if (Grade)
    {
        Grade->bUnbound = true;
        Grade->Settings.bOverride_BloomIntensity = true;
        Grade->Settings.BloomIntensity = .38f;
        Grade->Settings.bOverride_VignetteIntensity = true;
        Grade->Settings.VignetteIntensity = .26f;
        Grade->Settings.bOverride_AutoExposureBias = true;
        Grade->Settings.AutoExposureBias = 1.25f;
    }
}

void ABlackwaterWorld::UpdateSignals(const Nightfall::Recon::Progress& Progress)
{
    SignalProgress = Progress;
    for (int32 Index = 0; Index < Nightfall::Recon::SiteCount; ++Index)
    {
        if (const TObjectPtr<UPointLightComponent>* Light = SurveyLights.Find(Index); Light && *Light)
        {
            (*Light)->SetLightColor(Progress.HasSurvey(static_cast<uint8>(Index)) ? SignalGreen : SignalGold);
        }
    }
    if (ExtractionLight)
    {
        ExtractionLight->SetLightColor(Progress.CanExtract() || Progress.Complete ? SignalGreen : QuietBlue);
    }
}
