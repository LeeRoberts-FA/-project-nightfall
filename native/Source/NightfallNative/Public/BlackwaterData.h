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

struct FBlackwaterData
{
    FVector2D Bounds = FVector2D::ZeroVector;
    FVector Spawn = FVector::ZeroVector;
    TArray<FBlackwaterDistrict> Districts;
    TArray<FBlackwaterSite> Sites;
    TArray<FBlackwaterSite> Caches;
    TArray<FBlackwaterPatrol> Patrols;
    FBlackwaterSite Extraction;

    static bool Load(FBlackwaterData& Result);
    FString DistrictAt(double X) const;
};
