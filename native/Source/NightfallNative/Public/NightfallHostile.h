#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "ReconRules.h"
#include "NightfallHostile.generated.h"

class ANightfallCharacter;
class UAnimSequence;

UCLASS()
class NIGHTFALLNATIVE_API ANightfallHostile : public ACharacter
{
    GENERATED_BODY()

public:
    ANightfallHostile();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
    virtual float TakeDamage(float Amount, const FDamageEvent& Event, AController* Instigator, AActor* Source) override;
    void Configure(const FString& Type, const Nightfall::Recon::Tuning& Tuning);

private:
    void ChooseTarget();
    void UpdateMotion();
    bool CanStrike(const ANightfallCharacter& TargetPlayer) const;

    UFUNCTION()
    void OnRep_Kind();
    UFUNCTION()
    void OnRep_Dead();

    UPROPERTY(ReplicatedUsing = OnRep_Kind)
    uint8 Kind = 0;
    UPROPERTY(ReplicatedUsing = OnRep_Dead)
    bool bDead = false;
    UPROPERTY(Replicated)
    bool bWindingUp = false;

    UPROPERTY()
    TObjectPtr<UAnimSequence> Idle;
    UPROPERTY()
    TObjectPtr<UAnimSequence> Lurch;
    UPROPERTY()
    TObjectPtr<UAnimSequence> Strike;
    UPROPERTY()
    TObjectPtr<UAnimSequence> Fall;
    UPROPERTY()
    TObjectPtr<UAnimSequence> Playing;

    TWeakObjectPtr<ANightfallCharacter> Target;
    FVector Home = FVector::ZeroVector;
    float Health = 90;
    float Damage = 14;
    double NextSearch = 0;
    double NextStrike = 0;
    double StrikeAt = 0;
};
