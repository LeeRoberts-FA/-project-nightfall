#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "NightfallHUD.generated.h"

class ANightfallCharacter;
class ANightfallGameState;
struct FBlackwaterSite;

UCLASS()
class NIGHTFALLNATIVE_API ANightfallHUD : public AHUD
{
    GENERATED_BODY()

public:
    virtual void DrawHUD() override;

private:
    void Text(const FString& Value, FVector2D Position, float Size, const FLinearColor& Color,
        bool bCentered = false) const;
    void Panel(FVector2D Position, FVector2D Size, const FLinearColor& Color) const;
    void Line(FVector2D Start, FVector2D End, const FLinearColor& Color, float Width) const;
    void DrawWaypoint(const ANightfallCharacter& Player, const FBlackwaterSite& Waypoint) const;
    void DrawReticle(bool bAim, bool bReloading) const;
    void DrawStatus(const ANightfallCharacter& Player, const ANightfallGameState& State) const;

    FVector2D Screen = FVector2D::ZeroVector;
    float Scale = 1.f;
};
