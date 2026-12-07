#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "InputActionValue.h"
#include "NightfallClassRules.h"
#include "NightfallCharacter.generated.h"

class UAnimSequence;
class UCameraComponent;
class UEnhancedInputLocalPlayerSubsystem;
class UInputMappingContext;
class UMaterialInterface;
class UStaticMesh;
class USoundBase;
class USpringArmComponent;
class UStaticMeshComponent;

UCLASS(Config=Game)
class NIGHTFALLNATIVE_API ANightfallCharacter : public ACharacter
{
    GENERATED_BODY()

public:
    ANightfallCharacter();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
    virtual float TakeDamage(float Amount, const FDamageEvent& Event, AController* Instigator, AActor* Source) override;

    bool IsCombatReady() const { return Health > 0; }
    bool IsFocusing() const { return bAim; }
    bool IsReloading() const { return bReloading; }
    float GetHealth() const { return Health; }
    float GetMaxHealth() const;
    int32 GetCells() const { return Cells; }
    int32 GetReserve() const { return Reserve; }
    FString GetClassName() const;
    FString GetClassAbilityName() const;
    bool IsClassAbilityReady() const { return bClassAbilityReady; }
    FString GetStatusMessage() const;
    void Reinforce(const FVector& Location);
    void Resupply();

    UFUNCTION(Client, Reliable)
    void ClientStatus(const FString& Message);

private:
    void MoveForward(const FInputActionValue& Value);
    void MoveRight(const FInputActionValue& Value);
    void LookYaw(const FInputActionValue& Value);
    void LookPitch(const FInputActionValue& Value);
    void PadYaw(const FInputActionValue& Value);
    void PadPitch(const FInputActionValue& Value);
    void JumpPressed();
    void JumpReleased();
    void FirePressed();
    void FireReleased();
    void AimPressed();
    void AimReleased();
    void SprintPressed();
    void SprintReleased();
    void InteractPressed();
    void ContextPressed();
    void SwapShoulder();
    void SelectAssault();
    void SelectMedic();
    void SelectHeavy();
    void SelectScout();
    void UseClassAbility();
    float GetGamepadLookGain() const;

    void UpdateMovement();
    void UpdateAnimation();
    void Discharge();
    void FirePulseInDirection(const FVector& Direction);
    void FinishReload();
    void ResetClassAbility();

    UFUNCTION(Server, Reliable)
    void ServerFire(bool bPressed);
    UFUNCTION(Server, Reliable)
    void ServerReload();
    UFUNCTION(Server, Reliable)
    void ServerInteract(bool bReloadWithoutTarget);
    UFUNCTION(Server, Reliable)
    void ServerSelectClass(uint8 Role);
    UFUNCTION(Server, Reliable)
    void ServerUseClassAbility();
    UFUNCTION(Server, Reliable)
    void ServerAim(bool bPressed);
    UFUNCTION(Server, Reliable)
    void ServerSprint(bool bPressed);
    UFUNCTION(NetMulticast, Unreliable)
    void MulticastPulse(FVector_NetQuantize Start, FVector_NetQuantize End);
    UFUNCTION()
    void OnRep_Health();
    UFUNCTION()
    void OnRep_Stance();
    UFUNCTION()
    void OnRep_ClassRole();

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<USpringArmComponent> CameraArm;
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UCameraComponent> FollowCamera;
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UStaticMeshComponent> Carbine;

    UPROPERTY()
    TObjectPtr<UInputMappingContext> Mapping;
    TWeakObjectPtr<UEnhancedInputLocalPlayerSubsystem> InputSubsystem;

    UPROPERTY(Config)
    float GamepadMoveDeadZone = .12f;
    UPROPERTY(Config)
    float GamepadLookDeadZone = .12f;
    UPROPERTY(Config)
    float GamepadLookSensitivity = 1.f;
    UPROPERTY(Config)
    float GamepadAimSensitivity = .65f;
    UPROPERTY(Config)
    bool bInvertGamepadY = false;

    UPROPERTY()
    TObjectPtr<UAnimSequence> Idle;
    UPROPERTY()
    TObjectPtr<UAnimSequence> Walk;
    UPROPERTY()
    TObjectPtr<UAnimSequence> Run;
    UPROPERTY()
    TObjectPtr<UAnimSequence> Aim;
    UPROPERTY()
    TObjectPtr<UAnimSequence> Reload;
    UPROPERTY()
    TObjectPtr<UAnimSequence> Down;
    UPROPERTY()
    TObjectPtr<UAnimSequence> Playing;
    UPROPERTY()
    TObjectPtr<USoundBase> PulseSound;
    UPROPERTY()
    TObjectPtr<UStaticMesh> PulseShape;
    UPROPERTY()
    TObjectPtr<UMaterialInterface> PulseMaterial;

    UPROPERTY(ReplicatedUsing = OnRep_Health)
    float Health = 120.f;
    UPROPERTY(Replicated)
    int32 Cells = 24;
    UPROPERTY(Replicated)
    int32 Reserve = 96;
    UPROPERTY(Replicated)
    bool bReloading = false;
    UPROPERTY(ReplicatedUsing = OnRep_Stance)
    bool bAim = false;
    UPROPERTY(ReplicatedUsing = OnRep_Stance)
    bool bSprint = false;
    UPROPERTY(ReplicatedUsing = OnRep_ClassRole)
    uint8 ClassRole = static_cast<uint8>(Nightfall::Classes::Role::Assault);
    UPROPERTY(Replicated)
    bool bClassAbilityReady = true;

    FString Status;
    double StatusUntil = 0;
    double LastInteraction = -1;
    double NextPulse = 0;
    double ProtectedUntil = 0;
    bool bIsFiring = false;
    float Shoulder = 1.f;
    FTimerHandle FireTimer;
    FTimerHandle ReloadTimer;
    FTimerHandle ClassAbilityTimer;
};
