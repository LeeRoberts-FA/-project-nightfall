#include "NightfallHostile.h"

#include "AIController.h"
#include "Animation/AnimSequence.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/DamageType.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "NightfallCharacter.h"

ANightfallHostile::ANightfallHostile()
{
    PrimaryActorTick.bCanEverTick = true;
    bReplicates = true;
    SetNetUpdateFrequency(23.f);
    AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
    AIControllerClass = AAIController::StaticClass();
    GetCapsuleComponent()->InitCapsuleSize(39, 91);
    GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);

    GetCharacterMovement()->bOrientRotationToMovement = true;
    GetCharacterMovement()->RotationRate = FRotator(0, 470, 0);
    GetCharacterMovement()->MaxAcceleration = 1400;
    GetCharacterMovement()->BrakingDecelerationWalking = 1400;
    GetCharacterMovement()->MaxWalkSpeed = 235;
    GetCharacterMovement()->bRunPhysicsWithNoController = true;
    GetMesh()->SetRelativeLocation(FVector(0, 0, -91));
    GetMesh()->SetRelativeRotation(FRotator(0, -90, 0));
    GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void ANightfallHostile::BeginPlay()
{
    Super::BeginPlay();
    Home = GetActorLocation();
    USkeletalMesh* Mesh = LoadObject<USkeletalMesh>(
        nullptr, TEXT("/Game/Nightfall/Characters/SK_Infected.SK_Infected"));
    if (Mesh)
    {
        GetMesh()->SetSkeletalMesh(Mesh);
    }
    Idle = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/Nightfall/Characters/AN_InfectedIdle.AN_InfectedIdle"));
    Lurch = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/Nightfall/Characters/AN_InfectedRun.AN_InfectedRun"));
    Strike = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/Nightfall/Characters/AN_Melee.AN_Melee"));
    Fall = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/Nightfall/Characters/AN_Death.AN_Death"));
    OnRep_Kind();
}

void ANightfallHostile::Configure(const FString& Type, const Nightfall::Recon::Tuning& Tuning)
{
    Kind = Type == TEXT("warden") ? 2 : Type == TEXT("runner") ? 1 : 0;
    Health = (Kind == 2 ? 175.f : Kind == 1 ? 66.f : 100.f) * Tuning.EnemyHealth;
    Damage = (Kind == 2 ? 31.f : Kind == 1 ? 11.f : 18.f) * Tuning.EnemyDamage;
    GetCharacterMovement()->MaxWalkSpeed = (Kind == 2 ? 202.f : Kind == 1 ? 405.f : 253.f) * Tuning.EnemySpeed;
    OnRep_Kind();
    ForceNetUpdate();
}

void ANightfallHostile::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const
{
    Super::GetLifetimeReplicatedProps(Out);
    DOREPLIFETIME(ANightfallHostile, Kind);
    DOREPLIFETIME(ANightfallHostile, bDead);
    DOREPLIFETIME(ANightfallHostile, bWindingUp);
}

void ANightfallHostile::OnRep_Kind()
{
    const FVector Scale = Kind == 2 ? FVector(1.34, 1.24, 1.20) : Kind == 1 ? FVector(.93, .91, 1.04) : FVector(1);
    GetMesh()->SetRelativeScale3D(Scale);
    GetCapsuleComponent()->SetCapsuleSize(Kind == 2 ? 48.f : 39.f, Kind == 2 ? 108.f : 91.f);
    GetMesh()->SetRelativeLocation(FVector(0, 0, -GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight()));
}

void ANightfallHostile::ChooseTarget()
{
    Target.Reset();
    double Closest = FMath::Square(2750.);
    for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
    {
        APlayerController* PC = It->Get();
        ANightfallCharacter* Candidate = PC ? Cast<ANightfallCharacter>(PC->GetPawn()) : nullptr;
        if (!Candidate || !Candidate->IsCombatReady()
            || FVector::DistSquared2D(Candidate->GetActorLocation(), Home) > FMath::Square(3400.))
        {
            continue;
        }
        const double Distance = FVector::DistSquared2D(Candidate->GetActorLocation(), GetActorLocation());
        if (Distance < Closest)
        {
            Closest = Distance;
            Target = Candidate;
        }
    }
}

bool ANightfallHostile::CanStrike(const ANightfallCharacter& TargetPlayer) const
{
    if (!TargetPlayer.IsCombatReady() || FVector::DistSquared(GetActorLocation(), TargetPlayer.GetActorLocation())
        > FMath::Square(Kind == 2 ? 196. : 147.))
    {
        return false;
    }
    FCollisionQueryParams Query(SCENE_QUERY_STAT(BlackwaterStrike), false, this);
    Query.AddIgnoredActor(&TargetPlayer);
    return !GetWorld()->LineTraceTestByChannel(
        GetActorLocation(), TargetPlayer.GetActorLocation(), ECC_Visibility, Query);
}

void ANightfallHostile::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    UpdateMotion();
    if (!HasAuthority() || bDead)
    {
        return;
    }
    const double Now = GetWorld()->GetTimeSeconds();
    if (!bWindingUp && Now >= NextSearch)
    {
        ChooseTarget();
        NextSearch = Now + .22;
    }
    ANightfallCharacter* TargetPlayer = Target.Get();
    if (bWindingUp)
    {
        if (Now >= StrikeAt)
        {
            if (TargetPlayer && CanStrike(*TargetPlayer))
            {
                UGameplayStatics::ApplyDamage(TargetPlayer, Damage, GetController(), this, UDamageType::StaticClass());
            }
            bWindingUp = false;
            NextStrike = Now + (Kind == 2 ? 1.35 : .95);
            ForceNetUpdate();
        }
        return;
    }
    if (TargetPlayer && CanStrike(*TargetPlayer))
    {
        if (Now >= NextStrike)
        {
            SetActorRotation((TargetPlayer->GetActorLocation() - GetActorLocation()).GetSafeNormal2D().Rotation());
            bWindingUp = true;
            StrikeAt = Now + (Kind == 2 ? .64 : .34);
            ForceNetUpdate();
        }
        return;
    }

    FVector Goal = TargetPlayer ? TargetPlayer->GetActorLocation() : Home;
    FVector Direction = (Goal - GetActorLocation()).GetSafeNormal2D();
    if (FVector::DistSquared2D(Goal, GetActorLocation()) < FMath::Square(32.))
    {
        return;
    }
    FCollisionQueryParams Query(SCENE_QUERY_STAT(BlackwaterPatrol), false, this);
    if (TargetPlayer) Query.AddIgnoredActor(TargetPlayer);
    const FVector Probe = GetActorLocation();
    if (GetWorld()->LineTraceTestByChannel(Probe, Probe + Direction * 190, ECC_Visibility, Query))
    {
        const FVector Side(-Direction.Y, Direction.X, 0);
        const bool bLeftClear = !GetWorld()->LineTraceTestByChannel(Probe, Probe + Side * 170, ECC_Visibility, Query);
        Direction = bLeftClear ? Side : -Side;
    }
    AddMovementInput(Direction, 1.f, true);
}

void ANightfallHostile::UpdateMotion()
{
    if (GetNetMode() == NM_DedicatedServer)
    {
        return;
    }
    UAnimSequence* Desired = bDead ? Fall : bWindingUp ? Strike : GetVelocity().SizeSquared2D() > 400 ? Lurch : Idle;
    if (Desired && Desired != Playing)
    {
        GetMesh()->PlayAnimation(Desired, !bDead && !bWindingUp);
        Playing = Desired;
    }
    GetMesh()->SetPlayRate(Desired == Lurch ? (Kind == 1 ? 1.35f : Kind == 2 ? .72f : .86f) : 1.f);
}

void ANightfallHostile::OnRep_Dead()
{
    if (bDead)
    {
        GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        GetCharacterMovement()->DisableMovement();
    }
}

float ANightfallHostile::TakeDamage(float Amount, const FDamageEvent& Event, AController* Instigator, AActor* Source)
{
    if (!HasAuthority() || bDead || !FMath::IsFinite(Amount) || Amount <= 0)
    {
        return 0;
    }
    const float Applied = FMath::Min(Health, Amount);
    Health -= Applied;
    if (Health <= 0)
    {
        bDead = true;
        bWindingUp = false;
        OnRep_Dead();
        ForceNetUpdate();
        SetLifeSpan(5.f);
    }
    return Applied;
}
