#pragma once

#include "CoreMinimal.h"

struct FBlackwaterSite
{
    FString Id;
    FString Name;
    FString Recovery;
    FVector Location = FVector::ZeroVector;
    double Range = 0;
};

struct FBlackwaterDistrict
{
    FString Name;
    double StartsAt = 0;
};

struct FBlackwaterMap
{
    FString Id;
    FString Name;
    FString LevelPackage;
    FString DLCId;
};

struct FBlackwaterDLC
{
    FString Id;
    FString Name;
    FString PackageRoot;
    FString MapPackageRoot;
    TArray<FString> MapIds;
};

struct FBlackwaterPatrol
{
    FVector Location = FVector::ZeroVector;
    FString Type;
};

struct FBlackwaterChunk
{
    FString Id;
    FString Name;
    FString MapId;
    FString LevelPackage;
    FString DLCId;
    double StartsAt = 0;
    double EndsAt = 0;
    TArray<FString> SiteIds;
    TArray<FString> CacheIds;
    TArray<FString> ExtractionIds;
    TArray<int32> PatrolIndices;
};

struct FBlackwaterData
{
    FString Id;
    FVector2D Bounds = FVector2D::ZeroVector;
    FVector Spawn = FVector::ZeroVector;
    double ChunkPreloadDistance = 0;
    FString BaseChunkPackageRoot;
    FString DLCChunkPackageRoot;
    TArray<FBlackwaterDistrict> Districts;
    TArray<FBlackwaterMap> Maps;
    TArray<FBlackwaterDLC> DLCs;
    TArray<FString> PersistentOwners;
    TArray<FBlackwaterChunk> Chunks;
    TArray<FBlackwaterSite> Sites;
    TArray<FBlackwaterSite> Caches;
    TArray<FBlackwaterPatrol> Patrols;
    FBlackwaterSite Extraction;

    static bool Load(FBlackwaterData& Result);
    const FBlackwaterChunk* ChunkAt(double X) const;
    bool IsAvailabilityValid(const TSet<FString>& InstalledDLCIds) const;
    bool IsMapAvailable(const FString& MapId, const TSet<FString>& InstalledDLCIds) const;
    TArray<const FBlackwaterChunk*> ChunksToActivate(double X, const TSet<FString>& InstalledDLCIds) const;
    FString DistrictAt(double X) const;
};
