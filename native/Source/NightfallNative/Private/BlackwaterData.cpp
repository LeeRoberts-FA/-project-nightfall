#include "BlackwaterData.h"

#include "Dom/JsonObject.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "ReconRules.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
bool ReadLocation(const FJsonObject& Object, const TCHAR* Key, FVector& Location)
{
    const TArray<TSharedPtr<FJsonValue>>* Values = nullptr;
    if (!Object.TryGetArrayField(Key, Values) || Values->Num() != 3)
    {
        return false;
    }
    return (*Values)[0]->TryGetNumber(Location.X)
        && (*Values)[1]->TryGetNumber(Location.Y)
        && (*Values)[2]->TryGetNumber(Location.Z) && !Location.ContainsNaN();
}

bool ReadSite(const FJsonObject& Object, FBlackwaterSite& Site)
{
    return Object.TryGetStringField(TEXT("id"), Site.Id) && !Site.Id.IsEmpty()
        && Object.TryGetStringField(TEXT("name"), Site.Name) && !Site.Name.IsEmpty()
        && Object.TryGetStringField(TEXT("recovery"), Site.Recovery)
        && ReadLocation(Object, TEXT("location"), Site.Location)
        && Object.TryGetNumberField(TEXT("range"), Site.Range)
        && Site.Range > 0 && Site.Range <= 600;
}

bool ReadSites(const FJsonObject& Object, const TCHAR* Key, int32 Count, TArray<FBlackwaterSite>& Sites)
{
    const TArray<TSharedPtr<FJsonValue>>* Values = nullptr;
    if (!Object.TryGetArrayField(Key, Values) || Values->Num() != Count)
    {
        return false;
    }
    for (const TSharedPtr<FJsonValue>& Value : *Values)
    {
        const TSharedPtr<FJsonObject>* Entry = nullptr;
        if (!Value->TryGetObject(Entry) || !ReadSite(**Entry, Sites.AddDefaulted_GetRef()))
        {
            return false;
        }
    }
    return true;
}

bool ReadStringArray(const FJsonObject& Object, const TCHAR* Key, TArray<FString>& Values)
{
    const TArray<TSharedPtr<FJsonValue>>* Items = nullptr;
    if (!Object.TryGetArrayField(Key, Items))
    {
        return false;
    }
    for (const TSharedPtr<FJsonValue>& Item : *Items)
    {
        FString Value;
        if (!Item->TryGetString(Value) || Value.IsEmpty())
        {
            return false;
        }
        Values.Add(MoveTemp(Value));
    }
    return true;
}

bool ReadIntArray(const FJsonObject& Object, const TCHAR* Key, TArray<int32>& Values)
{
    const TArray<TSharedPtr<FJsonValue>>* Items = nullptr;
    if (!Object.TryGetArrayField(Key, Items))
    {
        return false;
    }
    for (const TSharedPtr<FJsonValue>& Item : *Items)
    {
        double Number = -1;
        if (!Item->TryGetNumber(Number) || !FMath::IsFinite(Number)
            || Number < 0 || Number > TNumericLimits<int32>::Max()
            || FMath::FloorToDouble(Number) != Number)
        {
            return false;
        }
        Values.Add(static_cast<int32>(Number));
    }
    return true;
}

bool ReadBoundary(const FJsonObject& Object, FBlackwaterBoundary& Boundary)
{
    const TArray<TSharedPtr<FJsonValue>>* Min = nullptr;
    const TArray<TSharedPtr<FJsonValue>>* Max = nullptr;
    return Object.TryGetArrayField(TEXT("min"), Min) && Min->Num() == 2
        && Object.TryGetArrayField(TEXT("max"), Max) && Max->Num() == 2
        && (*Min)[0]->TryGetNumber(Boundary.Min.X) && (*Min)[1]->TryGetNumber(Boundary.Min.Y)
        && (*Max)[0]->TryGetNumber(Boundary.Max.X) && (*Max)[1]->TryGetNumber(Boundary.Max.Y)
        && FMath::IsFinite(Boundary.Min.X) && FMath::IsFinite(Boundary.Min.Y)
        && FMath::IsFinite(Boundary.Max.X) && FMath::IsFinite(Boundary.Max.Y)
        && Boundary.Max.X > Boundary.Min.X && Boundary.Max.Y > Boundary.Min.Y;
}

bool ReadAvailability(const FJsonObject& Object, FBlackwaterAvailability& Availability)
{
    const TSharedPtr<FJsonObject>* Entry = nullptr;
    if (!Object.TryGetObjectField(TEXT("availability"), Entry)
        || !(*Entry)->TryGetBoolField(TEXT("initiallyAvailable"), Availability.bInitiallyAvailable)
        || !ReadStringArray(**Entry, TEXT("requiredDlcIds"), Availability.RequiredDLCIds))
    {
        return false;
    }
    TSet<FString> UniqueIds;
    for (const FString& Id : Availability.RequiredDLCIds)
    {
        if (UniqueIds.Contains(Id))
        {
            return false;
        }
        UniqueIds.Add(Id);
    }
    return true;
}
}

bool FBlackwaterData::Load(FBlackwaterData& Result)
{
    FString Source;
    const FString Filename = FPaths::ProjectContentDir() / TEXT("Data/Blackwater.json");
    TSharedPtr<FJsonObject> Object;
    if (!FFileHelper::LoadFileToString(Source, *Filename)
        || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Source), Object)
        || !Object.IsValid())
    {
        UE_LOG(LogTemp, Error, TEXT("Blackwater district could not load %s"), *Filename);
        return false;
    }

    FBlackwaterData Data;
    double Schema = 0;
    const TArray<TSharedPtr<FJsonValue>>* Extents = nullptr;
    const TArray<TSharedPtr<FJsonValue>>* Regions = nullptr;
    const TArray<TSharedPtr<FJsonValue>>* Enemies = nullptr;
    const TSharedPtr<FJsonObject>* Extract = nullptr;
    FString Units;
    FString Id;
    if (!Object->TryGetNumberField(TEXT("schema"), Schema) || Schema != 1
        || !Object->TryGetStringField(TEXT("id"), Id) || Id != TEXT("blackwater-signal")
        || !Object->TryGetStringField(TEXT("units"), Units) || Units != TEXT("cm")
        || !Object->TryGetArrayField(TEXT("bounds"), Extents) || Extents->Num() != 2
        || !(*Extents)[0]->TryGetNumber(Data.Bounds.X) || !(*Extents)[1]->TryGetNumber(Data.Bounds.Y)
        || !FMath::IsFinite(Data.Bounds.X) || !FMath::IsFinite(Data.Bounds.Y)
        || Data.Bounds.X < 1000 || Data.Bounds.Y < 1000
        || !ReadLocation(*Object, TEXT("spawn"), Data.Spawn)
        || !ReadSites(*Object, TEXT("sites"), Nightfall::Recon::SiteCount, Data.Sites)
        || !ReadSites(*Object, TEXT("caches"), Nightfall::Recon::CacheCount, Data.Caches)
        || !Object->TryGetObjectField(TEXT("extraction"), Extract) || !ReadSite(**Extract, Data.Extraction)
        || !Object->TryGetArrayField(TEXT("districts"), Regions) || Regions->IsEmpty()
        || !Object->TryGetArrayField(TEXT("patrols"), Enemies))
    {
        UE_LOG(LogTemp, Error, TEXT("Blackwater district schema or required fields are invalid"));
        return false;
    }
    Data.Id = Id;

    double LastStart = -TNumericLimits<double>::Max();
    for (const TSharedPtr<FJsonValue>& Value : *Regions)
    {
        const TSharedPtr<FJsonObject>* Entry = nullptr;
        FBlackwaterDistrict& District = Data.Districts.AddDefaulted_GetRef();
        if (!Value->TryGetObject(Entry) || !(*Entry)->TryGetStringField(TEXT("name"), District.Name)
            || !(*Entry)->TryGetNumberField(TEXT("startsAt"), District.StartsAt)
            || !FMath::IsFinite(District.StartsAt) || District.StartsAt <= LastStart)
        {
            return false;
        }
        LastStart = District.StartsAt;
    }
    const auto InBounds = [&Data](const FVector& Location)
    {
        return FMath::Abs(Location.X) < Data.Bounds.X * .5 && FMath::Abs(Location.Y) < Data.Bounds.Y * .5;
    };
    if (!InBounds(Data.Spawn) || !InBounds(Data.Extraction.Location))
    {
        return false;
    }
    TSet<FString> Ids{Data.Extraction.Id};
    for (const TArray<FBlackwaterSite>* Group : { &Data.Sites, &Data.Caches })
    {
        for (const FBlackwaterSite& Site : *Group)
        {
            if (!InBounds(Site.Location) || Ids.Contains(Site.Id))
            {
                return false;
            }
            Ids.Add(Site.Id);
        }
    }
    for (const TSharedPtr<FJsonValue>& Value : *Enemies)
    {
        const TSharedPtr<FJsonObject>* Entry = nullptr;
        FBlackwaterPatrol& Patrol = Data.Patrols.AddDefaulted_GetRef();
        if (!Value->TryGetObject(Entry) || !ReadLocation(**Entry, TEXT("location"), Patrol.Location)
            || !InBounds(Patrol.Location) || !(*Entry)->TryGetStringField(TEXT("type"), Patrol.Type)
            || (Patrol.Type != TEXT("stalker") && Patrol.Type != TEXT("runner") && Patrol.Type != TEXT("warden")))
        {
            return false;
        }
    }

    FString ChunkSource;
    const FString ChunkFilename = FPaths::ProjectContentDir() / TEXT("Data/BlackwaterChunks.json");
    TSharedPtr<FJsonObject> ChunkManifest;
    const TArray<TSharedPtr<FJsonValue>>* MapValues = nullptr;
    const TArray<TSharedPtr<FJsonValue>>* DLCValues = nullptr;
    const TArray<TSharedPtr<FJsonValue>>* ChunkValues = nullptr;
    const TArray<TSharedPtr<FJsonValue>>* PersistentOwners = nullptr;
    double ChunkSchema = 0;
    double PreloadDistance = 0;
    FString ChunkDistrictId;
    FString ChunkUnits;
    FString StreamingStatus;
    const TSharedPtr<FJsonObject>* Activation = nullptr;
    const TSharedPtr<FJsonObject>* PackageRules = nullptr;
    FString BasePackageRoot;
    FString DLCPackageRoot;
    FString ManifestMapId;
    if (!FFileHelper::LoadFileToString(ChunkSource, *ChunkFilename)
        || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(ChunkSource), ChunkManifest)
        || !ChunkManifest.IsValid()
        || !ChunkManifest->TryGetNumberField(TEXT("schema"), ChunkSchema) || ChunkSchema != 3
        || !ChunkManifest->TryGetStringField(TEXT("districtId"), ChunkDistrictId) || ChunkDistrictId != Data.Id
        || !ChunkManifest->TryGetStringField(TEXT("mapId"), ManifestMapId) || ManifestMapId != Data.Id
        || !ChunkManifest->TryGetStringField(TEXT("units"), ChunkUnits) || ChunkUnits != TEXT("cm")
        || !ChunkManifest->TryGetStringField(TEXT("streamingStatus"), StreamingStatus)
        || StreamingStatus != TEXT("runtime-activated")
        || !ChunkManifest->TryGetObjectField(TEXT("activation"), Activation)
        || !(*Activation)->TryGetNumberField(TEXT("preloadDistance"), PreloadDistance)
        || !FMath::IsFinite(PreloadDistance) || PreloadDistance <= 0
        || PreloadDistance > Data.Bounds.X * .5
        || !ChunkManifest->TryGetObjectField(TEXT("packageRules"), PackageRules)
        || !(*PackageRules)->TryGetStringField(TEXT("baseRoot"), BasePackageRoot)
        || BasePackageRoot != TEXT("/Game/Nightfall/Maps/Chunks/")
        || !(*PackageRules)->TryGetStringField(TEXT("dlcRoot"), DLCPackageRoot)
        || DLCPackageRoot != TEXT("/Game/Nightfall/DLC/Blackwater/Maps/Chunks/")
        || !ChunkManifest->TryGetArrayField(TEXT("maps"), MapValues) || MapValues->IsEmpty()
        || !ChunkManifest->TryGetArrayField(TEXT("dlcs"), DLCValues)
        || !ChunkManifest->TryGetArrayField(TEXT("persistentOwners"), PersistentOwners)
        || PersistentOwners->IsEmpty()
        || !ChunkManifest->TryGetArrayField(TEXT("chunks"), ChunkValues)
        || ChunkValues->Num() != Data.Districts.Num())
    {
        UE_LOG(LogTemp, Error, TEXT("Blackwater chunk manifest schema or required fields are invalid"));
        return false;
    }
    Data.ChunkPreloadDistance = PreloadDistance;
    Data.BaseChunkPackageRoot = BasePackageRoot;
    Data.DLCChunkPackageRoot = DLCPackageRoot;

    TSet<FString> MapIds;
    TSet<FString> MapPackages;
    for (const TSharedPtr<FJsonValue>& Value : *MapValues)
    {
        const TSharedPtr<FJsonObject>* Entry = nullptr;
        FBlackwaterMap& Map = Data.Maps.AddDefaulted_GetRef();
        if (!Value->TryGetObject(Entry)
            || !(*Entry)->TryGetStringField(TEXT("id"), Map.Id) || Map.Id.IsEmpty()
            || MapIds.Contains(Map.Id)
            || !(*Entry)->TryGetStringField(TEXT("name"), Map.Name) || Map.Name.IsEmpty()
            || !(*Entry)->TryGetStringField(TEXT("levelPackage"), Map.LevelPackage)
            || !(*Entry)->TryGetStringField(TEXT("dlcId"), Map.DLCId)
            || !Map.LevelPackage.StartsWith(TEXT("/Game/Nightfall/"))
            || Map.LevelPackage.Contains(TEXT("..")) || Map.LevelPackage.Contains(TEXT("\\"))
            || Map.LevelPackage.Contains(TEXT("//"))
            || MapPackages.Contains(Map.LevelPackage))
        {
            return false;
        }
        MapIds.Add(Map.Id);
        MapPackages.Add(Map.LevelPackage);
    }

    TSet<FString> DLCIds;
    TSet<FString> DLCPackageRoots;
    TSet<FString> DLCMapPackageRoots;
    for (const TSharedPtr<FJsonValue>& Value : *DLCValues)
    {
        const TSharedPtr<FJsonObject>* Entry = nullptr;
        FBlackwaterDLC& DLC = Data.DLCs.AddDefaulted_GetRef();
        if (!Value->TryGetObject(Entry)
            || !(*Entry)->TryGetStringField(TEXT("id"), DLC.Id) || DLC.Id.IsEmpty()
            || DLCIds.Contains(DLC.Id)
            || !(*Entry)->TryGetStringField(TEXT("name"), DLC.Name) || DLC.Name.IsEmpty()
            || !(*Entry)->TryGetStringField(TEXT("packageRoot"), DLC.PackageRoot)
            || !(*Entry)->TryGetStringField(TEXT("mapPackageRoot"), DLC.MapPackageRoot)
            || !DLC.PackageRoot.StartsWith(*DLCPackageRoot)
            || DLC.PackageRoot.Len() <= DLCPackageRoot.Len()
            || !DLC.PackageRoot.EndsWith(TEXT("/"))
            || DLC.PackageRoot.Contains(TEXT("..")) || DLC.PackageRoot.Contains(TEXT("\\"))
            || DLC.PackageRoot.Contains(TEXT("//"))
            || !DLC.MapPackageRoot.StartsWith(TEXT("/Game/Nightfall/DLC/"))
            || DLC.MapPackageRoot.Len() <= FString(TEXT("/Game/Nightfall/DLC/")).Len()
            || !DLC.MapPackageRoot.EndsWith(TEXT("/"))
            || DLC.MapPackageRoot.Contains(TEXT("..")) || DLC.MapPackageRoot.Contains(TEXT("\\"))
            || DLC.MapPackageRoot.Contains(TEXT("//"))
            || DLCPackageRoots.Contains(DLC.PackageRoot)
            || DLCMapPackageRoots.Contains(DLC.MapPackageRoot)
            || !ReadStringArray(**Entry, TEXT("mapIds"), DLC.MapIds)
            || DLC.MapIds.IsEmpty())
        {
            return false;
        }
        DLCIds.Add(DLC.Id);
        DLCPackageRoots.Add(DLC.PackageRoot);
        DLCMapPackageRoots.Add(DLC.MapPackageRoot);
    }

    const FBlackwaterMap* CurrentMap = Data.Maps.FindByPredicate(
        [&Data](const FBlackwaterMap& Candidate) { return Candidate.Id == Data.Id; });
    if (!CurrentMap || !CurrentMap->DLCId.IsEmpty()
        || CurrentMap->LevelPackage != TEXT("/Game/Nightfall/Maps/Blackwater"))
    {
        return false;
    }
    for (const FBlackwaterDLC& DLC : Data.DLCs)
    {
        TSet<FString> DLCMapIds;
        for (const FString& MapId : DLC.MapIds)
        {
            if (!MapIds.Contains(MapId) || DLCMapIds.Contains(MapId))
            {
                return false;
            }
            DLCMapIds.Add(MapId);
        }
    }
    for (const FBlackwaterMap& Map : Data.Maps)
    {
        if (Map.DLCId.IsEmpty())
        {
            if (!Map.LevelPackage.StartsWith(TEXT("/Game/Nightfall/Maps/")))
            {
                return false;
            }
        }
        else
        {
            const FBlackwaterDLC* DLC = Data.DLCs.FindByPredicate(
                [&Map](const FBlackwaterDLC& Candidate) { return Candidate.Id == Map.DLCId; });
            if (!DLC || !DLC->MapIds.Contains(Map.Id)
                || !Map.LevelPackage.StartsWith(*DLC->MapPackageRoot))
            {
                return false;
            }
        }
    }

    const TArray<TSharedPtr<FJsonValue>>* ProvinceValues = nullptr;
    if (!ChunkManifest->TryGetArrayField(TEXT("provinces"), ProvinceValues)
        || ProvinceValues->Num() != Data.Maps.Num())
    {
        return false;
    }
    TSet<FString> ProvinceIds;
    TSet<FString> ProvinceMapIds;
    const auto ValidateAvailability = [&Data](const FBlackwaterAvailability& Availability)
    {
        for (const FString& RequiredDLCId : Availability.RequiredDLCIds)
        {
            if (!Data.DLCs.ContainsByPredicate([&RequiredDLCId](const FBlackwaterDLC& DLC)
                { return DLC.Id == RequiredDLCId; }))
            {
                return false;
            }
        }
        return true;
    };
    for (const TSharedPtr<FJsonValue>& Value : *ProvinceValues)
    {
        const TSharedPtr<FJsonObject>* Entry = nullptr;
        FBlackwaterProvince& Province = Data.Provinces.AddDefaulted_GetRef();
        const TSharedPtr<FJsonObject>* Boundary = nullptr;
        const TArray<TSharedPtr<FJsonValue>>* BiomeValues = nullptr;
        const TArray<TSharedPtr<FJsonValue>>* SpawnValues = nullptr;
        if (!Value->TryGetObject(Entry)
            || !(*Entry)->TryGetStringField(TEXT("id"), Province.Id) || Province.Id.IsEmpty()
            || ProvinceIds.Contains(Province.Id)
            || !(*Entry)->TryGetStringField(TEXT("name"), Province.Name) || Province.Name.IsEmpty()
            || !(*Entry)->TryGetStringField(TEXT("mapId"), Province.MapId) || !MapIds.Contains(Province.MapId)
            || ProvinceMapIds.Contains(Province.MapId)
            || !(*Entry)->TryGetObjectField(TEXT("boundary"), Boundary)
            || !ReadBoundary(**Boundary, Province.Boundary)
            || !ReadAvailability(**Entry, Province.Availability)
            || !ValidateAvailability(Province.Availability)
            || !(*Entry)->TryGetArrayField(TEXT("biomes"), BiomeValues) || BiomeValues->IsEmpty()
            || !(*Entry)->TryGetArrayField(TEXT("spawnClusters"), SpawnValues) || SpawnValues->IsEmpty())
        {
            return false;
        }
        ProvinceIds.Add(Province.Id);
        ProvinceMapIds.Add(Province.MapId);

        TSet<FString> BiomeIds;
        for (const TSharedPtr<FJsonValue>& BiomeValue : *BiomeValues)
        {
            const TSharedPtr<FJsonObject>* BiomeEntry = nullptr;
            FBlackwaterBiome& Biome = Province.Biomes.AddDefaulted_GetRef();
            const TSharedPtr<FJsonObject>* BiomeBoundary = nullptr;
            if (!BiomeValue->TryGetObject(BiomeEntry)
                || !(*BiomeEntry)->TryGetStringField(TEXT("id"), Biome.Id) || Biome.Id.IsEmpty()
                || BiomeIds.Contains(Biome.Id)
                || !(*BiomeEntry)->TryGetStringField(TEXT("name"), Biome.Name) || Biome.Name.IsEmpty()
                || !(*BiomeEntry)->TryGetStringField(TEXT("type"), Biome.Type) || Biome.Type.IsEmpty()
                || !(*BiomeEntry)->TryGetObjectField(TEXT("boundary"), BiomeBoundary)
                || !ReadBoundary(**BiomeBoundary, Biome.Boundary)
                || !ReadStringArray(**BiomeEntry, TEXT("tags"), Biome.Tags))
            {
                return false;
            }
            if (Biome.Tags.IsEmpty())
            {
                return false;
            }
            TSet<FString> UniqueTags;
            for (const FString& Tag : Biome.Tags)
            {
                if (Tag.IsEmpty() || UniqueTags.Contains(Tag))
                {
                    return false;
                }
                UniqueTags.Add(Tag);
            }
            if (!Province.Boundary.Contains(Biome.Boundary.Min)
                || Biome.Boundary.Max.X > Province.Boundary.Max.X
                || Biome.Boundary.Max.Y > Province.Boundary.Max.Y)
            {
                return false;
            }
            BiomeIds.Add(Biome.Id);
        }

        TSet<FString> SpawnClusterIds;
        for (const TSharedPtr<FJsonValue>& SpawnValue : *SpawnValues)
        {
            const TSharedPtr<FJsonObject>* SpawnEntry = nullptr;
            FBlackwaterSpawnCluster& Cluster = Province.SpawnClusters.AddDefaulted_GetRef();
            const TArray<TSharedPtr<FJsonValue>>* Spawns = nullptr;
            if (!SpawnValue->TryGetObject(SpawnEntry)
                || !(*SpawnEntry)->TryGetStringField(TEXT("id"), Cluster.Id) || Cluster.Id.IsEmpty()
                || SpawnClusterIds.Contains(Cluster.Id)
                || !(*SpawnEntry)->TryGetStringField(TEXT("name"), Cluster.Name) || Cluster.Name.IsEmpty()
                || !(*SpawnEntry)->TryGetNumberField(TEXT("radius"), Cluster.Radius)
                || !FMath::IsFinite(Cluster.Radius) || Cluster.Radius <= 0
                || !(*SpawnEntry)->TryGetArrayField(TEXT("spawns"), Spawns) || Spawns->IsEmpty()
                || !ReadAvailability(**SpawnEntry, Cluster.Availability)
                || !ValidateAvailability(Cluster.Availability))
            {
                return false;
            }
            for (const TSharedPtr<FJsonValue>& SpawnValuePoint : *Spawns)
            {
                const TArray<TSharedPtr<FJsonValue>>* Coordinates = nullptr;
                FVector Point = FVector::ZeroVector;
                if (!SpawnValuePoint->TryGetArray(Coordinates) || Coordinates->Num() != 3
                    || !(*Coordinates)[0]->TryGetNumber(Point.X)
                    || !(*Coordinates)[1]->TryGetNumber(Point.Y)
                    || !(*Coordinates)[2]->TryGetNumber(Point.Z)
                    || !FMath::IsFinite(Point.X) || !FMath::IsFinite(Point.Y) || !FMath::IsFinite(Point.Z)
                    || Point.Z < 0 || !Province.Boundary.Contains(FVector2D(Point.X, Point.Y)))
                {
                    return false;
                }
                Cluster.Spawns.Add(Point);
            }
            SpawnClusterIds.Add(Cluster.Id);
        }
    }
    for (const FBlackwaterMap& Map : Data.Maps)
    {
        if (!ProvinceMapIds.Contains(Map.Id))
        {
            return false;
        }
    }
    const FBlackwaterProvince* CurrentProvince = Data.Provinces.FindByPredicate(
        [&Data](const FBlackwaterProvince& Province) { return Province.MapId == Data.Id; });
    if (!CurrentProvince
        || CurrentProvince->Boundary.Min != FVector2D(-Data.Bounds.X * .5, -Data.Bounds.Y * .5)
        || CurrentProvince->Boundary.Max != FVector2D(Data.Bounds.X * .5, Data.Bounds.Y * .5))
    {
        return false;
    }

    TSet<FString> PersistentOwnerIds;
    for (const TSharedPtr<FJsonValue>& Value : *PersistentOwners)
    {
        FString Owner;
        if (!Value->TryGetString(Owner) || Owner.IsEmpty() || PersistentOwnerIds.Contains(Owner))
        {
            return false;
        }
        Data.PersistentOwners.Add(Owner);
        PersistentOwnerIds.Add(MoveTemp(Owner));
    }

    TSet<FString> ChunkIds;
    TSet<FString> LevelPackages;
    TSet<FString> OwnedSites;
    TSet<FString> OwnedCaches;
    TSet<FString> OwnedExtractions;
    TSet<int32> OwnedPatrols;
    const double HalfX = Data.Bounds.X * .5;
    for (int32 Index = 0; Index < ChunkValues->Num(); ++Index)
    {
        const TSharedPtr<FJsonObject>* Entry = nullptr;
        FBlackwaterChunk& Chunk = Data.Chunks.AddDefaulted_GetRef();
        if (!(*ChunkValues)[Index]->TryGetObject(Entry)
            || !(*Entry)->TryGetStringField(TEXT("id"), Chunk.Id) || Chunk.Id.IsEmpty()
            || ChunkIds.Contains(Chunk.Id)
            || !(*Entry)->TryGetStringField(TEXT("mapId"), Chunk.MapId) || Chunk.MapId != Data.Id
            || !(*Entry)->TryGetStringField(TEXT("dlcId"), Chunk.DLCId))
        {
            return false;
        }
        const FBlackwaterDLC* ChunkDLC = Chunk.DLCId.IsEmpty() ? nullptr : Data.DLCs.FindByPredicate(
            [&Chunk](const FBlackwaterDLC& Candidate) { return Candidate.Id == Chunk.DLCId; });
        if ((!Chunk.DLCId.IsEmpty() && (!ChunkDLC || !ChunkDLC->MapIds.Contains(Chunk.MapId))))
        {
            return false;
        }
        const FString& ExpectedPackageRoot = ChunkDLC ? ChunkDLC->PackageRoot : Data.BaseChunkPackageRoot;
        if (!(*Entry)->TryGetStringField(TEXT("name"), Chunk.Name) || Chunk.Name.IsEmpty()
            || !(*Entry)->TryGetNumberField(TEXT("startsAt"), Chunk.StartsAt)
            || !(*Entry)->TryGetNumberField(TEXT("endsAt"), Chunk.EndsAt)
            || !FMath::IsFinite(Chunk.StartsAt) || !FMath::IsFinite(Chunk.EndsAt)
            || Chunk.StartsAt != Data.Districts[Index].StartsAt
            || Chunk.EndsAt <= Chunk.StartsAt
            || Chunk.EndsAt != (Index + 1 < Data.Districts.Num()
                ? Data.Districts[Index + 1].StartsAt : HalfX)
            || !(*Entry)->TryGetStringField(TEXT("levelPackage"), Chunk.LevelPackage)
            || !Chunk.LevelPackage.StartsWith(*ExpectedPackageRoot)
            || Chunk.LevelPackage.Len() <= ExpectedPackageRoot.Len()
            || Chunk.LevelPackage.Contains(TEXT("..")) || Chunk.LevelPackage.Contains(TEXT("\\"))
            || LevelPackages.Contains(Chunk.LevelPackage)
            || !ReadStringArray(**Entry, TEXT("siteIds"), Chunk.SiteIds)
            || !ReadStringArray(**Entry, TEXT("cacheIds"), Chunk.CacheIds)
            || !ReadStringArray(**Entry, TEXT("extractionIds"), Chunk.ExtractionIds)
            || !ReadIntArray(**Entry, TEXT("patrolIndices"), Chunk.PatrolIndices))
        {
            UE_LOG(LogTemp, Error, TEXT("Blackwater chunk manifest contains an invalid chunk at index %d"), Index);
            return false;
        }
        ChunkIds.Add(Chunk.Id);
        LevelPackages.Add(Chunk.LevelPackage);
        const auto OwnsLocation = [&Chunk](const FVector& Location)
        {
            return Location.X >= Chunk.StartsAt && Location.X < Chunk.EndsAt;
        };
        for (const FString& SiteId : Chunk.SiteIds)
        {
            const FBlackwaterSite* Site = Data.Sites.FindByPredicate(
                [&SiteId](const FBlackwaterSite& Candidate) { return Candidate.Id == SiteId; });
            if (!Site || !OwnsLocation(Site->Location) || OwnedSites.Contains(SiteId))
            {
                return false;
            }
            OwnedSites.Add(SiteId);
        }
        for (const FString& CacheId : Chunk.CacheIds)
        {
            const FBlackwaterSite* Cache = Data.Caches.FindByPredicate(
                [&CacheId](const FBlackwaterSite& Candidate) { return Candidate.Id == CacheId; });
            if (!Cache || !OwnsLocation(Cache->Location) || OwnedCaches.Contains(CacheId))
            {
                return false;
            }
            OwnedCaches.Add(CacheId);
        }
        for (const FString& ExtractionId : Chunk.ExtractionIds)
        {
            if (ExtractionId != Data.Extraction.Id || !OwnsLocation(Data.Extraction.Location)
                || OwnedExtractions.Contains(ExtractionId))
            {
                return false;
            }
            OwnedExtractions.Add(ExtractionId);
        }
        for (int32 PatrolIndex : Chunk.PatrolIndices)
        {
            if (!Data.Patrols.IsValidIndex(PatrolIndex)
                || !OwnsLocation(Data.Patrols[PatrolIndex].Location) || OwnedPatrols.Contains(PatrolIndex))
            {
                return false;
            }
            OwnedPatrols.Add(PatrolIndex);
        }
    }
    if (OwnedSites.Num() != Data.Sites.Num() || OwnedCaches.Num() != Data.Caches.Num()
        || OwnedExtractions.Num() != 1 || OwnedPatrols.Num() != Data.Patrols.Num())
    {
        return false;
    }
    Result = MoveTemp(Data);
    return true;
}

const FBlackwaterChunk* FBlackwaterData::ChunkAt(double X) const
{
    if (!FMath::IsFinite(X) || X < -Bounds.X * .5 || X >= Bounds.X * .5)
    {
        return nullptr;
    }
    for (const FBlackwaterChunk& Chunk : Chunks)
    {
        if (X >= Chunk.StartsAt && X < Chunk.EndsAt)
        {
            return &Chunk;
        }
    }
    return nullptr;
}

bool FBlackwaterData::IsAvailabilityValid(const TSet<FString>& InstalledDLCIds) const
{
    for (const FString& DLCId : InstalledDLCIds)
    {
        if (!DLCs.ContainsByPredicate([&DLCId](const FBlackwaterDLC& DLC) { return DLC.Id == DLCId; }))
        {
            return false;
        }
    }
    return true;
}

bool FBlackwaterData::IsMapAvailable(const FString& MapId, const TSet<FString>& InstalledDLCIds) const
{
    if (!IsAvailabilityValid(InstalledDLCIds))
    {
        return false;
    }
    const FBlackwaterMap* Map = Maps.FindByPredicate(
        [&MapId](const FBlackwaterMap& Candidate) { return Candidate.Id == MapId; });
    return Map && (Map->DLCId.IsEmpty() || InstalledDLCIds.Contains(Map->DLCId));
}

const FBlackwaterProvince* FBlackwaterData::ProvinceForMap(const FString& MapId) const
{
    return Provinces.FindByPredicate([&MapId](const FBlackwaterProvince& Province)
        { return Province.MapId == MapId; });
}

bool FBlackwaterData::IsProvinceAvailable(const FString& ProvinceId,
    const TSet<FString>& InstalledDLCIds) const
{
    if (!IsAvailabilityValid(InstalledDLCIds))
    {
        return false;
    }
    const FBlackwaterProvince* Province = Provinces.FindByPredicate(
        [&ProvinceId](const FBlackwaterProvince& Candidate) { return Candidate.Id == ProvinceId; });
    if (!Province || !Province->Availability.bInitiallyAvailable
        || !IsMapAvailable(Province->MapId, InstalledDLCIds))
    {
        return false;
    }
    for (const FString& DLCId : Province->Availability.RequiredDLCIds)
    {
        if (!InstalledDLCIds.Contains(DLCId))
        {
            return false;
        }
    }
    return true;
}

bool FBlackwaterData::IsSpawnClusterAvailable(const FString& ProvinceId, const FString& SpawnClusterId,
    const TSet<FString>& InstalledDLCIds) const
{
    if (!IsProvinceAvailable(ProvinceId, InstalledDLCIds))
    {
        return false;
    }
    const FBlackwaterProvince* Province = Provinces.FindByPredicate(
        [&ProvinceId](const FBlackwaterProvince& Candidate) { return Candidate.Id == ProvinceId; });
    const FBlackwaterSpawnCluster* Cluster = Province->SpawnClusters.FindByPredicate(
        [&SpawnClusterId](const FBlackwaterSpawnCluster& Candidate) { return Candidate.Id == SpawnClusterId; });
    if (!Cluster || !Cluster->Availability.bInitiallyAvailable)
    {
        return false;
    }
    for (const FString& DLCId : Cluster->Availability.RequiredDLCIds)
    {
        if (!InstalledDLCIds.Contains(DLCId))
        {
            return false;
        }
    }
    return true;
}

const FBlackwaterBiome* FBlackwaterData::BiomeAt(const FString& ProvinceId, const FVector2D& Point) const
{
    const FBlackwaterProvince* Province = Provinces.FindByPredicate(
        [&ProvinceId](const FBlackwaterProvince& Candidate) { return Candidate.Id == ProvinceId; });
    if (!Province || !Province->Contains(Point))
    {
        return nullptr;
    }
    return Province->Biomes.FindByPredicate([&Point](const FBlackwaterBiome& Biome)
        { return Biome.Boundary.Contains(Point); });
}

TArray<const FBlackwaterChunk*> FBlackwaterData::ChunksToActivate(double X,
    const TSet<FString>& InstalledDLCIds) const
{
    TArray<const FBlackwaterChunk*> Candidates;
    if (!IsAvailabilityValid(InstalledDLCIds))
    {
        return Candidates;
    }
    const FBlackwaterChunk* Current = ChunkAt(X);
    if (!Current || !IsMapAvailable(Current->MapId, InstalledDLCIds))
    {
        return Candidates;
    }

    int32 CurrentIndex = INDEX_NONE;
    for (int32 Index = 0; Index < Chunks.Num(); ++Index)
    {
        if (&Chunks[Index] == Current)
        {
            CurrentIndex = Index;
            break;
        }
    }
    if (CurrentIndex == INDEX_NONE)
    {
        return Candidates;
    }
    const auto CanActivate = [this, &InstalledDLCIds](const FBlackwaterChunk& Chunk)
    {
        return IsMapAvailable(Chunk.MapId, InstalledDLCIds)
            && (Chunk.DLCId.IsEmpty() || InstalledDLCIds.Contains(Chunk.DLCId));
    };
    if (CurrentIndex > 0 && X - Current->StartsAt < ChunkPreloadDistance
        && CanActivate(Chunks[CurrentIndex - 1]))
    {
        Candidates.Add(&Chunks[CurrentIndex - 1]);
    }
    if (CanActivate(*Current))
    {
        Candidates.Add(Current);
    }
    if (CurrentIndex + 1 < Chunks.Num() && Current->EndsAt - X <= ChunkPreloadDistance
        && CanActivate(Chunks[CurrentIndex + 1]))
    {
        Candidates.Add(&Chunks[CurrentIndex + 1]);
    }
    return Candidates;
}

TArray<const FBlackwaterChunk*> FBlackwaterData::ChunksToActivate(
    const TArray<double>& InterestXPositions, const TSet<FString>& InstalledDLCIds) const
{
    TSet<FString> DesiredIds;
    for (double X : InterestXPositions)
    {
        for (const FBlackwaterChunk* Candidate : ChunksToActivate(X, InstalledDLCIds))
        {
            DesiredIds.Add(Candidate->Id);
        }
    }

    TArray<const FBlackwaterChunk*> Candidates;
    for (const FBlackwaterChunk& Chunk : Chunks)
    {
        if (DesiredIds.Contains(Chunk.Id))
        {
            Candidates.Add(&Chunk);
        }
    }
    return Candidates;
}

FString FBlackwaterData::DistrictAt(double X) const
{
    for (int32 Index = Districts.Num() - 1; Index >= 0; --Index)
    {
        if (X >= Districts[Index].StartsAt)
        {
            return Districts[Index].Name;
        }
    }
    return TEXT("Blackwater");
}
