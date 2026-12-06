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
    Result = MoveTemp(Data);
    return true;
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
