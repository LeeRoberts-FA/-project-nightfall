#include "NightfallGame.h"

#include "BlackwaterWorld.h"
#include "Engine/World.h"
#include "GameFramework/GameUserSettings.h"
#include "GameFramework/PlayerStart.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Net/UnrealNetwork.h"
#include "NightfallCharacter.h"
#include "NightfallHUD.h"
#include "NightfallHostile.h"
#include "TimerManager.h"

#if NIGHTFALL_WITH_DLSS
#include "DLSSLibrary.h"
#endif

namespace
{
constexpr TCHAR CheckpointSlot[] = TEXT("Nightfall_Blackwater_v1");

void ConfigureNvidiaUpscaling()
{
    if (!FParse::Param(FCommandLine::Get(), TEXT("NightfallDLSS")))
    {
        return;
    }
#if NIGHTFALL_WITH_DLSS
    if (UDLSSLibrary::IsDLSSSupported() && UDLSSLibrary::IsDLSSModeSupported(UDLSSMode::Quality))
    {
        const UGameUserSettings* Settings = UGameUserSettings::GetGameUserSettings();
        FIntPoint Resolution = Settings ? Settings->GetScreenResolution() : FIntPoint(1920, 1080);
        if (Resolution.X <= 0 || Resolution.Y <= 0)
        {
            Resolution = FIntPoint(1920, 1080);
        }
        bool bSupported = false, bFixed = false;
        float Optimal = 0, Minimum = 0, Maximum = 0, Sharpness = 0;
        UDLSSLibrary::GetDLSSModeInformation(UDLSSMode::Quality, FVector2D(Resolution.X, Resolution.Y),
            bSupported, Optimal, bFixed, Minimum, Maximum, Sharpness);
        IConsoleVariable* ScreenPercentage = IConsoleManager::Get().FindConsoleVariable(TEXT("r.ScreenPercentage"));
        if (bSupported && ScreenPercentage && FMath::IsFinite(Optimal) && Optimal > 0 && Optimal <= 100)
        {
            const float Previous = ScreenPercentage->GetFloat();
            ScreenPercentage->Set(Optimal, ECVF_SetByCode);
            UDLSSLibrary::EnableDLSS(true);
            if (UDLSSLibrary::IsDLSSEnabled())
            {
                UE_LOG(LogTemp, Display, TEXT("Nightfall DLSS Quality enabled at %.2f percent"), Optimal);
                return;
            }
            ScreenPercentage->Set(Previous, ECVF_SetByCode);
        }
    }
#endif
    UE_LOG(LogTemp, Warning, TEXT("Nightfall is using the standard Unreal upscaler because DLSS is unavailable"));
}
}

void ANightfallGameState::BeginPlay()
{
    Super::BeginPlay();
    if (GetNetMode() != NM_DedicatedServer)
    {
        ConfigureNvidiaUpscaling();
    }
    bDistrictReady = FBlackwaterData::Load(Blackwater);
    if (!bDistrictReady)
    {
        return;
    }
    District = GetWorld()->SpawnActor<ABlackwaterWorld>();
    if (District)
    {
        District->Build(Blackwater);
        UpdateDistrictSignals();
    }
}

void ANightfallGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const
{
    Super::GetLifetimeReplicatedProps(Out);
    DOREPLIFETIME(ANightfallGameState, Progress);
    DOREPLIFETIME(ANightfallGameState, LatestReport);
    DOREPLIFETIME(ANightfallGameState, Difficulty);
}

void ANightfallGameState::BeginExpedition(Nightfall::Recon::Difficulty Setting, bool bLoadCheckpoint)
{
    Difficulty = static_cast<uint8>(Setting);
    bPersist = bLoadCheckpoint;
    if (!bPersist)
    {
        return;
    }

    const UNightfallCheckpoint* Checkpoint =
        Cast<UNightfallCheckpoint>(UGameplayStatics::LoadGameFromSlot(CheckpointSlot, 0));
    Nightfall::Recon::Progress Restored;
    if (Checkpoint && Checkpoint->Version == Nightfall::Recon::SaveVersion
        && Nightfall::Recon::RestoreFromCheckpoint(Checkpoint->Progress.Rules(), Restored))
    {
        // A completed checkpoint restores to default progress: start a new expedition.
        Progress.Apply(Restored);
    }
}

void ANightfallGameState::SaveCheckpoint()
{
    if (!bPersist)
    {
        return;
    }
    UNightfallCheckpoint* Checkpoint =
        Cast<UNightfallCheckpoint>(UGameplayStatics::CreateSaveGameObject(UNightfallCheckpoint::StaticClass()));
    if (Checkpoint)
    {
        Checkpoint->Progress = Progress;
        if (!UGameplayStatics::SaveGameToSlot(Checkpoint, CheckpointSlot, 0))
        {
            UE_LOG(LogTemp, Warning, TEXT("The Blackwater checkpoint could not be written"));
        }
    }
}

FNightfallInteraction ANightfallGameState::FindInteraction(const FVector& Position) const
{
    if (!bDistrictReady || Progress.bComplete)
    {
        return {};
    }

    const auto Rules = Progress.Rules();
    FNightfallInteraction Best;
    double BestDistance = TNumericLimits<double>::Max();
    const auto Consider = [&](const FBlackwaterSite& Site, ENightfallInteraction Kind, uint8 Index)
    {
        const double Distance = FVector::DistSquared(Position, Site.Location);
        if (Distance < BestDistance && Nightfall::Recon::InReach(Distance, Site.Range))
        {
            Best = {Kind, &Site, Index};
            BestDistance = Distance;
        }
    };
    for (uint8 I = 0; I < Blackwater.Sites.Num(); ++I)
    {
        if (!Rules.HasSurvey(I))
        {
            Consider(Blackwater.Sites[I], ENightfallInteraction::Survey, I);
        }
    }
    for (uint8 I = 0; I < Blackwater.Caches.Num(); ++I)
    {
        if (!Rules.HasSupplies(I))
        {
            Consider(Blackwater.Caches[I], ENightfallInteraction::Cache, I);
        }
    }
    if (Rules.CanExtract())
    {
        Consider(Blackwater.Extraction, ENightfallInteraction::Extract, 0);
    }
    return Best;
}

const FBlackwaterSite* ANightfallGameState::GetWaypoint(const FVector& Position) const
{
    if (!bDistrictReady || Progress.bComplete)
    {
        return nullptr;
    }
    const auto Rules = Progress.Rules();
    if (Rules.CanExtract())
    {
        return &Blackwater.Extraction;
    }
    const FBlackwaterSite* Best = nullptr;
    double Closest = TNumericLimits<double>::Max();
    for (uint8 I = 0; I < Blackwater.Sites.Num(); ++I)
    {
        const FBlackwaterSite& Site = Blackwater.Sites[I];
        const double Distance = FVector::DistSquared(Position, Site.Location);
        if (!Rules.HasSurvey(I) && Distance < Closest)
        {
            Best = &Site;
            Closest = Distance;
        }
    }
    return Best;
}

bool ANightfallGameState::Interact(ANightfallCharacter& Player)
{
    if (!HasAuthority() || !Player.IsCombatReady())
    {
        return false;
    }
    const FNightfallInteraction Action = FindInteraction(Player.GetActorLocation());
    if (!Action.Site)
    {
        return false;
    }
    FHitResult Hit;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(BlackwaterInteract), false, &Player);
    const FVector Target = Action.Site->Location + FVector(0, 0, 115);
    if (GetWorld()->LineTraceSingleByChannel(Hit, Player.GetPawnViewLocation(), Target, ECC_Visibility, Query))
    {
        Player.ClientStatus(TEXT("Reach the terminal from its open side."));
        return false;
    }

    auto Rules = Progress.Rules();
    bool bChanged = false;
    switch (Action.Kind)
    {
        case ENightfallInteraction::Survey: bChanged = Rules.Survey(Action.Index); break;
        case ENightfallInteraction::Cache:
            bChanged = Rules.Recover(Action.Index);
            if (bChanged) Player.Resupply();
            break;
        case ENightfallInteraction::Extract: bChanged = Rules.Extract(); break;
        default: break;
    }
    if (bChanged)
    {
        Progress.Apply(Rules);
        LatestReport = Action.Site->Recovery;
        OnRep_Progress();
        ForceNetUpdate();
        SaveCheckpoint();
    }
    return bChanged;
}

void ANightfallGameState::OnRep_Progress()
{
    UpdateDistrictSignals();
}

void ANightfallGameState::UpdateDistrictSignals()
{
    if (District)
    {
        District->UpdateSignals(Progress.Rules());
    }
}

ANightfallGameMode::ANightfallGameMode()
{
    DefaultPawnClass = ANightfallCharacter::StaticClass();
    GameStateClass = ANightfallGameState::StaticClass();
    HUDClass = ANightfallHUD::StaticClass();
}

void ANightfallGameMode::InitGame(const FString& Map, const FString& Options, FString& Error)
{
    Super::InitGame(Map, Options, Error);
    FString Setting = UGameplayStatics::ParseOption(Options, TEXT("Threat"));
    if (Setting.IsEmpty())
    {
        FParse::Value(FCommandLine::Get(), TEXT("NightfallThreat="), Setting);
    }
    if (Setting.Equals(TEXT("Veteran"), ESearchCase::IgnoreCase))
    {
        Difficulty = Nightfall::Recon::Difficulty::Veteran;
    }
    else if (Setting.Equals(TEXT("Nightmare"), ESearchCase::IgnoreCase))
    {
        Difficulty = Nightfall::Recon::Difficulty::Nightmare;
    }
    bFreshRun = UGameplayStatics::HasOption(Options, TEXT("Fresh"))
        || FParse::Param(FCommandLine::Get(), TEXT("NightfallFresh"));

    if (!FBlackwaterData::Load(Blackwater))
    {
        Error = TEXT("Nightfall could not read the Blackwater district manifest.");
        return;
    }
    for (int32 Index = 0; Index < 4; ++Index)
    {
        const FVector Offset(0, (Index - 1.5) * 245, 98);
        GetWorld()->SpawnActor<APlayerStart>(Blackwater.Spawn + Offset, FRotator::ZeroRotator);
    }
}

void ANightfallGameMode::InitGameState()
{
    Super::InitGameState();
    if (ANightfallGameState* State = GetGameState<ANightfallGameState>())
    {
        State->BeginExpedition(Difficulty, !bFreshRun && GetNetMode() != NM_DedicatedServer);
    }
}

void ANightfallGameMode::StartPlay()
{
    Super::StartPlay();
    if (const ANightfallGameState* State = GetGameState<ANightfallGameState>();
        !State || State->GetProgress().bComplete)
    {
        return;
    }
    const auto Tuning = Nightfall::Recon::GetTuning(Difficulty);
    const int32 Count = FMath::Min(Blackwater.Patrols.Num(), 5 + Tuning.ExtraPatrols);
    FActorSpawnParameters Spawn;
    Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButDontSpawnIfColliding;
    for (int32 I = 0; I < Count; ++I)
    {
        const FBlackwaterPatrol& Patrol = Blackwater.Patrols[I];
        ANightfallHostile* Enemy = GetWorld()->SpawnActor<ANightfallHostile>(
            Patrol.Location + FVector(0, 0, 92), FRotator::ZeroRotator, Spawn);
        if (Enemy)
        {
            Enemy->Configure(Patrol.Type, Tuning);
        }
    }
}

void ANightfallGameMode::QueueReinforcement(ANightfallCharacter& Character)
{
    const TWeakObjectPtr<ANightfallCharacter> Player(&Character);
    const FVector Spawn = Blackwater.Spawn;
    FTimerHandle Timer;
    GetWorldTimerManager().SetTimer(Timer, FTimerDelegate::CreateWeakLambda(this, [Player, Spawn]
    {
        if (ANightfallCharacter* Valid = Player.Get())
        {
            Valid->Reinforce(Spawn + FVector(0, FMath::RandRange(-260, 260), 105));
        }
    }), 4.f, false);
}
