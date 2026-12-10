#include "NightfallCharacter.h"

#include "Animation/AnimSequence.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/LocalPlayer.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/DamageType.h"
#include "GameFramework/PlayerController.h"
#include "EngineUtils.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "NightfallGame.h"
#include "NightfallHostile.h"
#include "NightfallInputRules.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"

namespace
{
constexpr int32 Magazine = 24;
constexpr int32 MaxReserve = 168;
constexpr float ReloadSeconds = 1.46f;
constexpr double PulseRange = 8000;
}

ANightfallCharacter::ANightfallCharacter()
{
    PrimaryActorTick.bCanEverTick = true;
    bReplicates = true;
    SetNetUpdateFrequency(45.f);
    bUseControllerRotationYaw = false;
    GetCapsuleComponent()->InitCapsuleSize(41.f, 96.f);

    UCharacterMovementComponent* Move = GetCharacterMovement();
    Move->bOrientRotationToMovement = true;
    Move->RotationRate = FRotator(0, 620, 0);
    Move->MaxWalkSpeed = 420;
    Move->MaxAcceleration = 1900;
    Move->BrakingDecelerationWalking = 1700;
    Move->GroundFriction = 7;
    Move->AirControl = .24f;
    Move->JumpZVelocity = 390;

    CameraArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("ShoulderRig"));
    CameraArm->SetupAttachment(RootComponent);
    CameraArm->TargetArmLength = 362;
    CameraArm->TargetOffset = FVector(0, 0, 70);
    CameraArm->SocketOffset = FVector(0, 49, 14);
    CameraArm->bUsePawnControlRotation = true;
    CameraArm->bEnableCameraLag = true;
    CameraArm->CameraLagSpeed = 18;
    CameraArm->ProbeSize = 15;

    FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("ShoulderCamera"));
    FollowCamera->SetupAttachment(CameraArm, USpringArmComponent::SocketName);
    FollowCamera->SetFieldOfView(78);

    GetMesh()->SetRelativeLocation(FVector(0, 0, -96));
    GetMesh()->SetRelativeRotation(FRotator(0, -90, 0));
    GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    GetMesh()->SetAnimationMode(EAnimationMode::AnimationSingleNode);

    Carbine = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PulseCarbine"));
    Carbine->SetupAttachment(GetMesh(), TEXT("hand_r"));
    Carbine->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void ANightfallCharacter::BeginPlay()
{
    Super::BeginPlay();
    if (GetNetMode() == NM_DedicatedServer)
    {
        return;
    }
    if (USkeletalMesh* Mesh = LoadObject<USkeletalMesh>(
        nullptr, TEXT("/Game/Nightfall/Characters/SK_Operative.SK_Operative")))
    {
        GetMesh()->SetSkeletalMesh(Mesh);
        FName Hand = NAME_None;
        for (int32 Index = 0; Index < GetMesh()->GetNumBones(); ++Index)
        {
            const FName Bone = GetMesh()->GetBoneName(Index);
            const FString Name = Bone.ToString();
            if (Name.EndsWith(TEXT("RightHand")) || Name.Equals(TEXT("hand_r"), ESearchCase::IgnoreCase))
            {
                Hand = Bone;
                break;
            }
        }
        Carbine->AttachToComponent(GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale, Hand);
        Carbine->SetRelativeLocation(FVector(4, 0, 0));
        Carbine->SetRelativeRotation(FRotator(0, 90, 0));
        Carbine->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Nightfall/Kit/SM_PulseCarbine.SM_PulseCarbine")));
        Idle = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/Nightfall/Characters/AN_Idle.AN_Idle"));
        Walk = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/Nightfall/Characters/AN_Walk.AN_Walk"));
        Run = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/Nightfall/Characters/AN_Run.AN_Run"));
        Aim = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/Nightfall/Characters/AN_Aim.AN_Aim"));
        Reload = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/Nightfall/Characters/AN_Reload.AN_Reload"));
        Down = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/Nightfall/Characters/AN_Down.AN_Down"));
    }
    PulseSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Nightfall/Audio/Pulse.Pulse"));
    PulseShape = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    PulseMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Nightfall/Materials/M_Pulse.M_Pulse"));
}

void ANightfallCharacter::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    UpdateAnimation();
    if (IsLocallyControlled())
    {
        const float Fov = bAim ? 61.f : bSprint ? 83.f : 78.f;
        FollowCamera->SetFieldOfView(FMath::FInterpTo(FollowCamera->FieldOfView, Fov, DeltaSeconds, 8.f));
        CameraArm->TargetArmLength =
            FMath::FInterpTo(CameraArm->TargetArmLength, bAim ? 249.f : 362.f, DeltaSeconds, 9.f);
        CameraArm->SocketOffset.Y = FMath::FInterpTo(
            CameraArm->SocketOffset.Y, Shoulder * (bAim ? 58. : 49.), DeltaSeconds, 10.f);
    }
}

void ANightfallCharacter::EndPlay(const EEndPlayReason::Type Reason)
{
    if (UEnhancedInputLocalPlayerSubsystem* Subsystem = InputSubsystem.Get())
    {
        Subsystem->RemoveMappingContext(Mapping);
    }
    Super::EndPlay(Reason);
}

void ANightfallCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
    Super::SetupPlayerInputComponent(PlayerInputComponent);
    UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(PlayerInputComponent);
    APlayerController* PC = Cast<APlayerController>(GetController());
    ULocalPlayer* Local = PC ? PC->GetLocalPlayer() : nullptr;
    UEnhancedInputLocalPlayerSubsystem* Subsystem = Local
        ? ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(Local) : nullptr;
    if (!Input || !Subsystem)
    {
        return;
    }
    if (Mapping)
    {
        if (UEnhancedInputLocalPlayerSubsystem* Previous = InputSubsystem.Get())
        {
            Previous->RemoveMappingContext(Mapping);
        }
    }

    Mapping = NewObject<UInputMappingContext>(this);
    InputSubsystem = Subsystem;
    const auto Axis = [&](FKey Positive, FKey Negative, FKey Analog, auto Handler)
    {
        UInputAction* Action = NewObject<UInputAction>(Mapping);
        Action->ValueType = EInputActionValueType::Axis1D;
        if (Positive.IsValid()) Mapping->MapKey(Action, Positive);
        if (Negative.IsValid())
        {
            auto& Binding = Mapping->MapKey(Action, Negative);
            Binding.Modifiers.Add(NewObject<UInputModifierNegate>(Mapping));
        }
        if (Analog.IsValid()) Mapping->MapKey(Action, Analog);
        Input->BindAction(Action, ETriggerEvent::Triggered, this, Handler);
    };
    const auto Button = [&](FKey Keyboard, FKey Pad)
    {
        UInputAction* Action = NewObject<UInputAction>(Mapping);
        if (Keyboard.IsValid()) Mapping->MapKey(Action, Keyboard);
        if (Pad.IsValid()) Mapping->MapKey(Action, Pad);
        return Action;
    };
    const auto Hold = [&](FKey Keyboard, FKey Pad, auto Press, auto Release)
    {
        const UInputAction* Action = Button(Keyboard, Pad);
        Input->BindAction(Action, ETriggerEvent::Started, this, Press);
        Input->BindAction(Action, ETriggerEvent::Completed, this, Release);
        Input->BindAction(Action, ETriggerEvent::Canceled, this, Release);
    };

    Axis(EKeys::W, EKeys::S, EKeys::Gamepad_LeftY, &ANightfallCharacter::MoveForward);
    Axis(EKeys::D, EKeys::A, EKeys::Gamepad_LeftX, &ANightfallCharacter::MoveRight);
    Axis({}, {}, EKeys::MouseX, &ANightfallCharacter::LookYaw);
    Axis({}, {}, EKeys::MouseY, &ANightfallCharacter::LookPitch);
    Axis({}, {}, EKeys::Gamepad_RightX, &ANightfallCharacter::PadYaw);
    Axis({}, {}, EKeys::Gamepad_RightY, &ANightfallCharacter::PadPitch);
    Hold(EKeys::SpaceBar, EKeys::Gamepad_FaceButton_Bottom, &ANightfallCharacter::JumpPressed, &ANightfallCharacter::JumpReleased);
    Hold(EKeys::LeftMouseButton, EKeys::Gamepad_RightTrigger, &ANightfallCharacter::FirePressed, &ANightfallCharacter::FireReleased);
    Hold(EKeys::RightMouseButton, EKeys::Gamepad_LeftTrigger, &ANightfallCharacter::AimPressed, &ANightfallCharacter::AimReleased);
    Hold(EKeys::LeftShift, EKeys::Gamepad_LeftThumbstick, &ANightfallCharacter::SprintPressed, &ANightfallCharacter::SprintReleased);
    Input->BindAction(Button(EKeys::R, {}), ETriggerEvent::Started, this, &ANightfallCharacter::ServerReload);
    Input->BindAction(Button(EKeys::E, {}), ETriggerEvent::Started, this, &ANightfallCharacter::InteractPressed);
    Input->BindAction(Button({}, EKeys::Gamepad_FaceButton_Left), ETriggerEvent::Started,
        this, &ANightfallCharacter::ContextPressed);
    Input->BindAction(Button(EKeys::V, EKeys::Gamepad_RightShoulder), ETriggerEvent::Started, this, &ANightfallCharacter::SwapShoulder);
    Input->BindAction(Button(EKeys::F1, EKeys::Gamepad_DPad_Up), ETriggerEvent::Started,
        this, &ANightfallCharacter::SelectAssault);
    Input->BindAction(Button(EKeys::F2, EKeys::Gamepad_DPad_Right), ETriggerEvent::Started,
        this, &ANightfallCharacter::SelectMedic);
    Input->BindAction(Button(EKeys::F3, EKeys::Gamepad_DPad_Down), ETriggerEvent::Started,
        this, &ANightfallCharacter::SelectHeavy);
    Input->BindAction(Button(EKeys::F4, EKeys::Gamepad_DPad_Left), ETriggerEvent::Started,
        this, &ANightfallCharacter::SelectScout);
    Input->BindAction(Button(EKeys::Q, EKeys::Gamepad_FaceButton_Right), ETriggerEvent::Started,
        this, &ANightfallCharacter::UseClassAbility);
    FModifyContextOptions Options;
    Options.bIgnoreAllPressedKeysUntilRelease = true;
    Subsystem->AddMappingContext(Mapping, 0, Options);
}

void ANightfallCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const
{
    Super::GetLifetimeReplicatedProps(Out);
    DOREPLIFETIME(ANightfallCharacter, Health);
    DOREPLIFETIME(ANightfallCharacter, Cells);
    DOREPLIFETIME(ANightfallCharacter, Reserve);
    DOREPLIFETIME(ANightfallCharacter, bReloading);
    DOREPLIFETIME(ANightfallCharacter, bAim);
    DOREPLIFETIME(ANightfallCharacter, bSprint);
    DOREPLIFETIME(ANightfallCharacter, ClassRole);
    DOREPLIFETIME(ANightfallCharacter, bClassAbilityReady);
}

float ANightfallCharacter::GetMaxHealth() const
{
    return Nightfall::Classes::GetTuning(static_cast<Nightfall::Classes::Role>(ClassRole)).MaxHealth;
}

FString ANightfallCharacter::GetClassName() const
{
    switch (static_cast<Nightfall::Classes::Role>(ClassRole))
    {
        case Nightfall::Classes::Role::Assault: return TEXT("ASSAULT");
        case Nightfall::Classes::Role::Medic: return TEXT("MEDIC");
        case Nightfall::Classes::Role::Heavy: return TEXT("HEAVY");
        case Nightfall::Classes::Role::Scout: return TEXT("SCOUT");
    }
    return TEXT("ASSAULT");
}

FString ANightfallCharacter::GetClassAbilityName() const
{
    switch (static_cast<Nightfall::Classes::Role>(ClassRole))
    {
        case Nightfall::Classes::Role::Assault: return TEXT("PULSE FAN");
        case Nightfall::Classes::Role::Medic: return TEXT("SQUAD HEAL");
        case Nightfall::Classes::Role::Heavy: return TEXT("FIELD REPAIR");
        case Nightfall::Classes::Role::Scout: return TEXT("EVASIVE DASH");
    }
    return TEXT("PULSE FAN");
}

void ANightfallCharacter::MoveForward(const FInputActionValue& Value)
{
    if (IsCombatReady())
    {
        const FRotator Rotation(0, GetControlRotation().Yaw, 0);
        AddMovementInput(FRotationMatrix(Rotation).GetUnitAxis(EAxis::X),
            Nightfall::Input::ApplyStickDeadZone(Value.Get<float>(), GamepadMoveDeadZone));
    }
}
void ANightfallCharacter::MoveRight(const FInputActionValue& Value)
{
    if (IsCombatReady())
    {
        const FRotator Rotation(0, GetControlRotation().Yaw, 0);
        AddMovementInput(FRotationMatrix(Rotation).GetUnitAxis(EAxis::Y),
            Nightfall::Input::ApplyStickDeadZone(Value.Get<float>(), GamepadMoveDeadZone));
    }
}
void ANightfallCharacter::LookYaw(const FInputActionValue& Value) { AddControllerYawInput(Value.Get<float>() * .52f); }
void ANightfallCharacter::LookPitch(const FInputActionValue& Value) { AddControllerPitchInput(-Value.Get<float>() * .52f); }
void ANightfallCharacter::PadYaw(const FInputActionValue& Value)
{
    const float Axis = Nightfall::Input::ApplyStickDeadZone(Value.Get<float>(), GamepadLookDeadZone);
    AddControllerYawInput(Axis * GetGamepadLookGain() * 135.f * GetWorld()->GetDeltaSeconds());
}
void ANightfallCharacter::PadPitch(const FInputActionValue& Value)
{
    const float Axis = Nightfall::Input::ApplyStickDeadZone(Value.Get<float>(), GamepadLookDeadZone);
    const float Direction = bInvertGamepadY ? 1.f : -1.f;
    AddControllerPitchInput(Direction * Axis * GetGamepadLookGain() * 99.f * GetWorld()->GetDeltaSeconds());
}
float ANightfallCharacter::GetGamepadLookGain() const
{
    const float Sensitivity = bAim ? GamepadAimSensitivity : GamepadLookSensitivity;
    return FMath::IsFinite(Sensitivity) ? FMath::Clamp(Sensitivity, .05f, 4.f) : 1.f;
}

void ANightfallCharacter::JumpPressed() { if (IsCombatReady()) Jump(); }
void ANightfallCharacter::JumpReleased() { StopJumping(); }
void ANightfallCharacter::FirePressed() { ServerFire(true); }
void ANightfallCharacter::FireReleased() { ServerFire(false); }
void ANightfallCharacter::AimPressed() { bAim = IsCombatReady(); UpdateMovement(); ServerAim(bAim); }
void ANightfallCharacter::AimReleased() { bAim = false; UpdateMovement(); ServerAim(false); }
void ANightfallCharacter::SprintPressed() { bSprint = IsCombatReady(); UpdateMovement(); ServerSprint(bSprint); }
void ANightfallCharacter::SprintReleased() { bSprint = false; UpdateMovement(); ServerSprint(false); }
void ANightfallCharacter::InteractPressed() { ServerInteract(false); }
void ANightfallCharacter::ContextPressed() { ServerInteract(true); }
void ANightfallCharacter::SwapShoulder() { Shoulder *= -1; }
void ANightfallCharacter::SelectAssault() { ServerSelectClass(static_cast<uint8>(Nightfall::Classes::Role::Assault)); }
void ANightfallCharacter::SelectMedic() { ServerSelectClass(static_cast<uint8>(Nightfall::Classes::Role::Medic)); }
void ANightfallCharacter::SelectHeavy() { ServerSelectClass(static_cast<uint8>(Nightfall::Classes::Role::Heavy)); }
void ANightfallCharacter::SelectScout() { ServerSelectClass(static_cast<uint8>(Nightfall::Classes::Role::Scout)); }
void ANightfallCharacter::UseClassAbility() { ServerUseClassAbility(); }

void ANightfallCharacter::ServerSelectClass_Implementation(uint8 Role)
{
    if (!HasAuthority() || !IsCombatReady() || !Nightfall::Classes::IsValid(Role) || Role == ClassRole)
    {
        return;
    }

    ClassRole = Role;
    Health = FMath::Min(Health, GetMaxHealth());
    UpdateMovement();
    if (bIsFiring)
    {
        GetWorldTimerManager().ClearTimer(FireTimer);
        const auto Tuning = Nightfall::Classes::GetTuning(static_cast<Nightfall::Classes::Role>(ClassRole));
        GetWorldTimerManager().SetTimer(FireTimer, this, &ANightfallCharacter::Discharge,
            Tuning.FireIntervalSeconds, true);
    }
    ClientStatus(GetClassName() + TEXT(" CLASS SELECTED"));
    ForceNetUpdate();
}

void ANightfallCharacter::ServerUseClassAbility_Implementation()
{
    if (!HasAuthority() || !IsCombatReady() || !bClassAbilityReady)
    {
        return;
    }

    bool bActivated = false;
    switch (static_cast<Nightfall::Classes::Role>(ClassRole))
    {
        case Nightfall::Classes::Role::Assault:
        {
            constexpr int32 BurstCells = 5;
            if (bReloading || Cells < BurstCells)
            {
                ClientStatus(TEXT("PULSE FAN NEEDS FIVE CHARGED CELLS"));
                return;
            }
            Cells -= BurstCells;
            const FVector AimDirection = GetControlRotation().Vector();
            for (int32 Shot = -2; Shot <= 2; ++Shot)
            {
                FirePulseInDirection(AimDirection.RotateAngleAxis(Shot * 9.f, FVector::UpVector));
            }
            bActivated = true;
            break;
        }
        case Nightfall::Classes::Role::Medic:
        {
            constexpr double HealRadiusSquared = 600. * 600.;
            int32 AlliesHealed = 0;
            for (TActorIterator<ANightfallCharacter> It(GetWorld()); It; ++It)
            {
                ANightfallCharacter* Ally = *It;
                if (!Ally->IsCombatReady()
                    || FVector::DistSquared2D(GetActorLocation(), Ally->GetActorLocation()) > HealRadiusSquared)
                {
                    continue;
                }
                const float Restored = FMath::Min(65.f, Ally->GetMaxHealth() - Ally->Health);
                if (Restored <= 0)
                {
                    continue;
                }
                Ally->Health += Restored;
                Ally->ForceNetUpdate();
                if (Ally != this)
                {
                    Ally->ClientStatus(TEXT("MEDICAL PULSE RECEIVED"));
                }
                ++AlliesHealed;
            }
            if (AlliesHealed == 0)
            {
                ClientStatus(TEXT("NO INJURED SQUADMATES IN RANGE"));
                return;
            }
            bActivated = true;
            break;
        }
        case Nightfall::Classes::Role::Heavy:
        {
            const float Restored = FMath::Min(50.f, GetMaxHealth() - Health);
            if (Restored <= 0)
            {
                ClientStatus(TEXT("FIELD REPAIR UNNECESSARY"));
                return;
            }
            Health += Restored;
            bActivated = true;
            break;
        }
        case Nightfall::Classes::Role::Scout:
        {
            FVector Direction = GetControlRotation().Vector().GetSafeNormal2D();
            if (Direction.IsNearlyZero())
            {
                Direction = GetActorForwardVector();
            }
            LaunchCharacter(Direction * 1000.f + FVector(0, 0, 100.f), true, true);
            bActivated = true;
            break;
        }
    }

    if (!bActivated)
    {
        return;
    }
    bClassAbilityReady = false;
    const auto Tuning = Nightfall::Classes::GetTuning(static_cast<Nightfall::Classes::Role>(ClassRole));
    GetWorldTimerManager().SetTimer(ClassAbilityTimer, this, &ANightfallCharacter::ResetClassAbility,
        Tuning.AbilityCooldownSeconds, false);
    ClientStatus(GetClassAbilityName() + TEXT(" ACTIVATED"));
    ForceNetUpdate();
}

void ANightfallCharacter::ResetClassAbility()
{
    bClassAbilityReady = true;
    ForceNetUpdate();
}

void ANightfallCharacter::ServerAim_Implementation(bool bPressed)
{
    bAim = bPressed && IsCombatReady();
    UpdateMovement();
}
void ANightfallCharacter::ServerSprint_Implementation(bool bPressed)
{
    bSprint = bPressed && IsCombatReady();
    UpdateMovement();
}
void ANightfallCharacter::OnRep_Stance() { UpdateMovement(); }
void ANightfallCharacter::OnRep_ClassRole() { UpdateMovement(); }

void ANightfallCharacter::UpdateMovement()
{
    UCharacterMovementComponent* Move = GetCharacterMovement();
    const auto Tuning = Nightfall::Classes::GetTuning(static_cast<Nightfall::Classes::Role>(ClassRole));
    Move->MaxWalkSpeed = (bAim ? 255.f : bSprint ? 610.f : 420.f) * Tuning.MovementScale;
    Move->bOrientRotationToMovement = !bAim;
    Move->bUseControllerDesiredRotation = bAim;
}

void ANightfallCharacter::UpdateAnimation()
{
    if (!GetMesh()->GetSkeletalMeshAsset())
    {
        return;
    }
    const double Speed = GetVelocity().Size2D();
    const bool bDown = !IsCombatReady();
    UAnimSequence* Desired = Idle;
    bool bLoop = true;
    if (bDown && Down) { Desired = Down; bLoop = false; }
    else if (bReloading && Reload) { Desired = Reload; bLoop = false; }
    else if (Speed > 475 && Run) Desired = Run;
    else if (Speed > 18 && Walk) Desired = Walk;
    else if (bAim && Aim) Desired = Aim;
    if (Desired && Desired != Playing)
    {
        GetMesh()->PlayAnimation(Desired, bLoop);
        Playing = Desired;
    }
    const float Rate = Desired == Walk || Desired == Run
        ? FMath::Clamp(static_cast<float>(Speed) / (Desired == Walk ? 360.f : 550.f), .68f, 1.42f) : 1.f;
    GetMesh()->SetPlayRate(Rate);
}

void ANightfallCharacter::ServerFire_Implementation(bool bPressed)
{
    GetWorldTimerManager().ClearTimer(FireTimer);
    bIsFiring = bPressed && IsCombatReady() && !bReloading && Cells > 0;
    if (bIsFiring)
    {
        Discharge();
        if (Cells > 0)
        {
            const auto Tuning = Nightfall::Classes::GetTuning(static_cast<Nightfall::Classes::Role>(ClassRole));
            GetWorldTimerManager().SetTimer(FireTimer, this, &ANightfallCharacter::Discharge,
                Tuning.FireIntervalSeconds, true);
        }
    }
}

void ANightfallCharacter::Discharge()
{
    const double Now = GetWorld()->GetTimeSeconds();
    if (!IsCombatReady() || bReloading || Cells <= 0)
    {
        bIsFiring = false;
        GetWorldTimerManager().ClearTimer(FireTimer);
        return;
    }
    if (Now < NextPulse)
    {
        return;
    }
    const auto Tuning = Nightfall::Classes::GetTuning(static_cast<Nightfall::Classes::Role>(ClassRole));
    NextPulse = Now + Tuning.FireIntervalSeconds - .003;
    --Cells;
    FirePulseInDirection(GetControlRotation().Vector());
}

void ANightfallCharacter::FirePulseInDirection(const FVector& Direction)
{
    const FVector Eye = GetPawnViewLocation();
    const FVector Camera = FollowCamera->GetComponentLocation();
    const FVector Far = Camera + Direction * PulseRange;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(BlackwaterPulse), false, this);
    FHitResult AimHit;
    const FVector AimPoint = GetWorld()->LineTraceSingleByChannel(AimHit, Camera, Far, ECC_Visibility, Query)
        ? AimHit.ImpactPoint : Far;
    const FVector Muzzle = Carbine->GetStaticMesh() ? Carbine->GetComponentLocation() : Eye;
    FHitResult Hit;
    FVector End = AimPoint;
    if (GetWorld()->LineTraceSingleByChannel(Hit, Eye, AimPoint + Direction * 15, ECC_Visibility, Query))
    {
        End = Hit.ImpactPoint;
        if (ANightfallHostile* Hostile = Cast<ANightfallHostile>(Hit.GetActor()))
        {
            const ANightfallGameState* State = GetWorld()->GetGameState<ANightfallGameState>();
            const bool bCalibrated = State && State->GetProgress().Rules().Reports() >= 2;
            const auto Tuning = Nightfall::Classes::GetTuning(static_cast<Nightfall::Classes::Role>(ClassRole));
            UGameplayStatics::ApplyPointDamage(Hostile, (bCalibrated ? 34.f : 28.f) * Tuning.DamageScale, Direction, Hit,
                GetController(), this, UDamageType::StaticClass());
        }
    }
    MulticastPulse(Muzzle, End);
}

void ANightfallCharacter::MulticastPulse_Implementation(FVector_NetQuantize Start, FVector_NetQuantize End)
{
    if (GetNetMode() == NM_DedicatedServer)
    {
        return;
    }
    if (PulseSound)
    {
        UGameplayStatics::PlaySoundAtLocation(this, PulseSound, Start, .72f);
    }
    if (IsLocallyControlled() && Controller)
    {
        AddControllerPitchInput(-.13f);
    }
    const FVector Ray = End - Start;
    const double Length = Ray.Length();
    if (Length < 1)
    {
        return;
    }
    if (PulseShape && PulseMaterial)
    {
        FActorSpawnParameters Spawn;
        Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        AStaticMeshActor* Trail = GetWorld()->SpawnActor<AStaticMeshActor>(
            Start + Ray * .5, FRotationMatrix::MakeFromZ(Ray).Rotator(), Spawn);
        if (Trail)
        {
            UStaticMeshComponent* Mesh = Trail->GetStaticMeshComponent();
            Mesh->SetMobility(EComponentMobility::Movable);
            Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Mesh->SetCastShadow(false);
            Mesh->SetStaticMesh(PulseShape);
            Mesh->SetMaterial(0, PulseMaterial);
            Trail->SetActorScale3D(FVector(.017, .017, Length / 100));
            Trail->SetLifeSpan(.065f);
        }
    }
}

void ANightfallCharacter::ServerReload_Implementation()
{
    if (!IsCombatReady() || bReloading || Cells >= Magazine || Reserve <= 0)
    {
        return;
    }
    GetWorldTimerManager().ClearTimer(FireTimer);
    bIsFiring = false;
    bReloading = true;
    GetWorldTimerManager().SetTimer(ReloadTimer, this, &ANightfallCharacter::FinishReload, ReloadSeconds, false);
}
void ANightfallCharacter::FinishReload()
{
    if (IsCombatReady())
    {
        const int32 Loaded = FMath::Min(Reserve, Magazine - Cells);
        Cells += Loaded;
        Reserve -= Loaded;
    }
    bReloading = false;
}

void ANightfallCharacter::ServerInteract_Implementation(bool bReloadWithoutTarget)
{
    ANightfallGameState* State = GetWorld()->GetGameState<ANightfallGameState>();
    if (!IsCombatReady() || !State)
    {
        return;
    }

    if (bReloadWithoutTarget && !State->FindInteraction(GetActorLocation()).Site)
    {
        ServerReload();
        return;
    }

    const double Now = GetWorld()->GetTimeSeconds();
    if (Now - LastInteraction >= .25)
    {
        LastInteraction = Now;
        State->Interact(*this);
    }
}

void ANightfallCharacter::Resupply()
{
    if (HasAuthority())
    {
        Health = FMath::Min(GetMaxHealth(), Health + 40);
        Reserve = FMath::Min(MaxReserve, Reserve + 48);
        ForceNetUpdate();
    }
}
float ANightfallCharacter::TakeDamage(float Amount, const FDamageEvent& Event, AController* Instigator, AActor* Source)
{
    if (!HasAuthority() || !IsCombatReady() || !FMath::IsFinite(Amount) || Amount <= 0
        || GetWorld()->GetTimeSeconds() < ProtectedUntil)
    {
        return 0;
    }
    const float Applied = FMath::Min(Amount, Health);
    Health -= Applied;
    if (!IsCombatReady())
    {
        GetWorldTimerManager().ClearTimer(FireTimer);
        GetWorldTimerManager().ClearTimer(ReloadTimer);
        bIsFiring = false;
        bAim = bSprint = bReloading = false;
        OnRep_Health();
        if (ANightfallGameMode* GameMode = GetWorld()->GetAuthGameMode<ANightfallGameMode>())
        {
            GameMode->QueueReinforcement(*this);
        }
    }
    ForceNetUpdate();
    return Applied;
}
void ANightfallCharacter::OnRep_Health()
{
    if (!IsCombatReady())
    {
        GetCharacterMovement()->DisableMovement();
    }
    else if (GetCharacterMovement()->MovementMode == MOVE_None)
    {
        GetCharacterMovement()->SetMovementMode(MOVE_Walking);
    }
}
void ANightfallCharacter::Reinforce(const FVector& Location)
{
    if (!HasAuthority())
    {
        return;
    }
    TeleportTo(Location, FRotator::ZeroRotator, false, true);
    Health = GetMaxHealth();
    Cells = Magazine;
    Reserve = 96;
    bIsFiring = false;
    ProtectedUntil = GetWorld()->GetTimeSeconds() + 3;
    OnRep_Health();
    UpdateMovement();
    ForceNetUpdate();
}

void ANightfallCharacter::ClientStatus_Implementation(const FString& Message)
{
    Status = Message;
    StatusUntil = GetWorld()->GetTimeSeconds() + 3.5;
}

FString ANightfallCharacter::GetStatusMessage() const
{
    return GetWorld()->GetTimeSeconds() < StatusUntil ? Status : FString();
}
