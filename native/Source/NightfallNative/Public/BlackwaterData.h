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

struct FBlackwaterPatrol
{
    FVector Location = FVector::ZeroVector;
    FString Type;
};

struct FBlackwaterChunk
{
    FString Id;
    FString Name;
    FString LevelPackage;
    double StartsAt = 0;
    double EndsAt = 0;
    bool bOptionalDLC = false;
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
    TArray<FString> PersistentOwners;
    TArray<FBlackwaterChunk> Chunks;
    TArray<FBlackwaterSite> Sites;
    TArray<FBlackwaterSite> Caches;
    TArray<FBlackwaterPatrol> Patrols;
    FBlackwaterSite Extraction;

    static bool Load(FBlackwaterData& Result);
    const FBlackwaterChunk* ChunkAt(double X) const;
    TArray<const FBlackwaterChunk*> ChunksToActivate(double X, bool bOptionalDLCInstalled) const;
    FString DistrictAt(double X) const;
};
