#pragma once

#include "BlackwaterData.h"
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ReconRules.h"
#include "BlackwaterWorld.generated.h"

class UHierarchicalInstancedStaticMeshComponent;
class UMaterialInterface;
class UPointLightComponent;
class USceneComponent;
class UStaticMesh;

UCLASS()
class NIGHTFALLNATIVE_API ABlackwaterWorld : public AActor
{
    GENERATED_BODY()

public:
    ABlackwaterWorld();
    virtual void Tick(float DeltaSeconds) override;
    void Build(const FBlackwaterData& Data);
    void UpdateChunkActivation(double X, const TSet<FString>& InstalledDLCIds);
    void UpdateSignals(const Nightfall::Recon::Progress& Progress);

private:
    const FBlackwaterChunk* ChunkAt(double X) const;
    void ApplyChunkActivation(const TArray<const FBlackwaterChunk*>& Candidates);
    void BuildChunk(const FString& ChunkId);
    void UnloadChunk(const FString& ChunkId);
    void SetChunkActive(const FString& ChunkId, bool bActive);
    void AddChunkComponent(const FString& ChunkId, USceneComponent* Component);
    void GroundAndRoads(const FBlackwaterData& Data);
    void Quarantine(const FBlackwaterData& Data);
    void IndustrialYard(const FBlackwaterData& Data);
    void RailDistrict(const FBlackwaterData& Data);
    void Landmarks(const FBlackwaterData& Data);
    void Lighting();

    void Place(FName Mesh, FName Material, const FVector& Center, const FVector& Size,
        const FRotator& Rotation = FRotator::ZeroRotator, bool bCollision = false);
    void Box(FName Material, const FVector& Center, const FVector& Size, bool bCollision = true,
        double Yaw = 0);
    void Kit(FName Asset, const FVector& Base, const FVector& Size, double Yaw = 0, bool bCollision = false);
    UPointLightComponent* Lamp(const FVector& Position, const FLinearColor& Color,
        float Intensity, float Radius, bool bShadows = false);
    void Sign(const FText& Text, const FVector& Position, double Yaw, float Height, const FColor& Color);
    UStaticMesh* MeshFor(FName Name);
    UMaterialInterface* MaterialFor(FName Name);

    UPROPERTY()
    TMap<FName, TObjectPtr<UStaticMesh>> Meshes;

    UPROPERTY()
    TMap<FName, TObjectPtr<UMaterialInterface>> Materials;

    UPROPERTY()
    TMap<FName, TObjectPtr<UHierarchicalInstancedStaticMeshComponent>> Instances;

    UPROPERTY()
    TMap<FString, TArray<TObjectPtr<USceneComponent>>> ChunkComponents;

    UPROPERTY()
    TMap<int32, TObjectPtr<UPointLightComponent>> SurveyLights;

    UPROPERTY()
    TObjectPtr<UPointLightComponent> ExtractionLight;

    FBlackwaterData ChunkData;
    Nightfall::Recon::Progress SignalProgress;
    TArray<FString> ActiveChunkIds;
    TMap<FName, FString> InstanceChunkIds;
    TMap<FName, bool> InstanceCollision;
    FString BuildingChunkId;
    bool bBuildingPersistent = false;
    bool bBuilt = false;
};
