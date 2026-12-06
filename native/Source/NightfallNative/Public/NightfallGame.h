#pragma once

#include "BlackwaterData.h"
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/SaveGame.h"
#include "ReconRules.h"
#include "NightfallGame.generated.h"

class ABlackwaterWorld;
class ANightfallCharacter;
class APlayerController;

USTRUCT()
struct FNightfallProgress
{
    GENERATED_BODY()

    UPROPERTY(SaveGame)
    uint8 Surveyed = 0;

    UPROPERTY(SaveGame)
    uint8 Supplies = 0;

    UPROPERTY(SaveGame)
    bool bComplete = false;

    Nightfall::Recon::Progress Rules() const { return {Surveyed, Supplies, bComplete}; }
    void Apply(const Nightfall::Recon::Progress& Next)
    {
        Surveyed = Next.Surveyed;
        Supplies = Next.Supplies;
        bComplete = Next.Complete;
    }
};

UCLASS()
class NIGHTFALLNATIVE_API UNightfallCheckpoint : public USaveGame
{
    GENERATED_BODY()

public:
    UPROPERTY(SaveGame)
    int32 Version = Nightfall::Recon::SaveVersion;

    UPROPERTY(SaveGame)
    FNightfallProgress Progress;
};

enum class ENightfallInteraction : uint8 { None, Survey, Cache, Extract };

struct FNightfallInteraction
{
    ENightfallInteraction Kind = ENightfallInteraction::None;
    const FBlackwaterSite* Site = nullptr;
    uint8 Index = 0;
};

UCLASS()
class NIGHTFALLNATIVE_API ANightfallGameState : public AGameStateBase
{
    GENERATED_BODY()

public:
    virtual void BeginPlay() override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;

    const FBlackwaterData* GetBlackwater() const { return bDistrictReady ? &Blackwater : nullptr; }
    const FNightfallProgress& GetProgress() const { return Progress; }
    const FString& GetLatestReport() const { return LatestReport; }
    Nightfall::Recon::Difficulty GetDifficulty() const { return static_cast<Nightfall::Recon::Difficulty>(Difficulty); }
    FNightfallInteraction FindInteraction(const FVector& Position) const;
    const FBlackwaterSite* GetWaypoint(const FVector& Position) const;
    bool Interact(ANightfallCharacter& Player);
    void BeginExpedition(Nightfall::Recon::Difficulty Setting, bool bLoadCheckpoint);

private:
    void SaveCheckpoint();
    void UpdateDistrictSignals();

    UFUNCTION()
    void OnRep_Progress();

    UPROPERTY(ReplicatedUsing = OnRep_Progress)
    FNightfallProgress Progress;

    UPROPERTY(Replicated)
    FString LatestReport;

    UPROPERTY(Replicated)
    uint8 Difficulty = 0;

    UPROPERTY()
    TObjectPtr<ABlackwaterWorld> District;

    FBlackwaterData Blackwater;
    bool bDistrictReady = false;
    bool bPersist = true;
};

UCLASS()
class NIGHTFALLNATIVE_API ANightfallGameMode : public AGameModeBase
{
    GENERATED_BODY()

public:
    ANightfallGameMode();
    virtual void InitGame(const FString& Map, const FString& Options, FString& Error) override;
    virtual void InitGameState() override;
    virtual void StartPlay() override;
    void QueueReinforcement(ANightfallCharacter& Character);

private:
    Nightfall::Recon::Difficulty Difficulty = Nightfall::Recon::Difficulty::Recruit;
    bool bFreshRun = false;
    FBlackwaterData Blackwater;
};
