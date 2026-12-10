#include "NightfallHUD.h"

#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "NightfallCharacter.h"
#include "NightfallGame.h"

namespace
{
const FLinearColor Ink(.92f, .95f, .92f);
const FLinearColor Secondary(.62f, .72f, .72f);
const FLinearColor Amber(1.f, .70f, .32f);
const FLinearColor Mint(.37f, .94f, .73f);
const FLinearColor Alert(1.f, .35f, .26f);
const FLinearColor Back(.018f, .029f, .039f, .89f);
const FLinearColor Rule(.29f, .44f, .48f, .85f);
}

void ANightfallHUD::DrawHUD()
{
    Super::DrawHUD();
    if (!Canvas || !GEngine)
    {
        return;
    }
    const APlayerController* PC = GetOwningPlayerController();
    const ANightfallCharacter* Player = PC ? Cast<ANightfallCharacter>(PC->GetPawn()) : nullptr;
    const ANightfallGameState* State = GetWorld()->GetGameState<ANightfallGameState>();
    if (!Player || !State)
    {
        return;
    }
    Screen = FVector2D(Canvas->ClipX, Canvas->ClipY);
    Scale = static_cast<float>(FMath::Clamp(FMath::Min(Screen.X / 1440., Screen.Y / 810.), .62, 2.15));
    DrawStatus(*Player, *State);
    if (Player->IsCombatReady() && !State->GetProgress().bComplete)
    {
        DrawReticle(Player->IsFocusing(), Player->IsReloading());
        if (const FBlackwaterSite* Waypoint = State->GetWaypoint(Player->GetActorLocation()))
        {
            DrawWaypoint(*Player, *Waypoint);
        }
    }
}

void ANightfallHUD::Text(const FString& Value, FVector2D Position, float Size, const FLinearColor& Color,
    bool bCentered) const
{
    UFont* Font = Size >= 1.35f ? GEngine->GetMediumFont() : GEngine->GetSmallFont();
    FCanvasTextItem Item(Position, FText::FromString(Value), Font, Color);
    Item.Scale = FVector2D(Size * Scale);
    Item.bCentreX = bCentered;
    Item.EnableShadow(FLinearColor(0, 0, 0, .8f), FVector2D(1, 2));
    Canvas->DrawItem(Item);
}

void ANightfallHUD::Panel(FVector2D Position, FVector2D Size, const FLinearColor& Color) const
{
    FCanvasTileItem Item(Position, Size, Color);
    Item.BlendMode = SE_BLEND_Translucent;
    Canvas->DrawItem(Item);
}

void ANightfallHUD::Line(FVector2D Start, FVector2D End, const FLinearColor& Color, float Width) const
{
    FCanvasLineItem Stroke(Start, End);
    Stroke.SetColor(Color);
    Stroke.LineThickness = Width * Scale;
    Canvas->DrawItem(Stroke);
}

void ANightfallHUD::DrawReticle(bool bAim, bool bReloading) const
{
    const FVector2D Center = Screen * .5;
    const FLinearColor Color = bReloading ? Amber : Ink;
    const double Gap = (bAim ? 4 : 8) * Scale;
    const double Tip = Gap + 6 * Scale;
    for (const FVector2D Axis : {FVector2D(1, 0), FVector2D(0, 1), FVector2D(-1, 0), FVector2D(0, -1)})
    {
        Line(Center + Axis * Gap, Center + Axis * Tip, Color, 1.3f);
    }
}

void ANightfallHUD::DrawWaypoint(const ANightfallCharacter& Player, const FBlackwaterSite& Waypoint) const
{
    const APlayerController* PC = GetOwningPlayerController();
    FVector2D Spot;
    const bool bInFront = PC->ProjectWorldLocationToScreen(Waypoint.Location + FVector(0, 0, 224), Spot);
    const FVector2D Center = Screen * .5;
    const double SafeX = Screen.X * .36;
    const double SafeY = Screen.Y * .31;
    if (!bInFront || FMath::Abs(Spot.X - Center.X) > SafeX || FMath::Abs(Spot.Y - Center.Y) > SafeY)
    {
        const FVector Delta = Waypoint.Location - Player.GetActorLocation();
        const FVector Local = FRotator(0, PC->GetControlRotation().Yaw, 0).UnrotateVector(Delta);
        const FVector2D Offset = FVector2D(Local.Y, -Local.X).GetSafeNormal();
        Spot = Center + FVector2D(Offset.X * SafeX, Offset.Y * SafeY);
    }
    const double Radius = 8 * Scale;
    const FVector2D Up(0, -Radius), Down(0, Radius), Left(-Radius, 0), Right(Radius, 0);
    Line(Spot + Up, Spot + Right, Amber, 2);
    Line(Spot + Right, Spot + Down, Amber, 2);
    Line(Spot + Down, Spot + Left, Amber, 2);
    Line(Spot + Left, Spot + Up, Amber, 2);
    const int32 Metres = FMath::RoundToInt(FVector::Dist2D(Player.GetActorLocation(), Waypoint.Location) / 100.);
    Text(FString::Printf(TEXT("%d m"), Metres), Spot + FVector2D(0, 12 * Scale), .92f, Ink, true);
}

void ANightfallHUD::DrawStatus(const ANightfallCharacter& Player, const ANightfallGameState& State) const
{
    const auto Rules = State.GetProgress().Rules();
    const double Gap = 30 * Scale;
    const double Bottom = Screen.Y - 118 * Scale;
    const FBlackwaterData* District = State.GetBlackwater();
    const FBlackwaterSite* Waypoint = State.GetWaypoint(Player.GetActorLocation());

    Panel(FVector2D(Gap, Gap), FVector2D(365, 139) * Scale, Back);
    Panel(FVector2D(Gap, Gap), FVector2D(3, 139) * Scale, Amber);
    Text(TEXT("BLACKWATER SIGNAL"), FVector2D(Gap + 15 * Scale, Gap + 11 * Scale), 1.18f, Ink);
    const FString Area = District ? District->DistrictAt(Player.GetActorLocation().X) : TEXT("District data unavailable");
    Text(Area, FVector2D(Gap + 15 * Scale, Gap + 35 * Scale), 1.f, Secondary);
    Text(FString::Printf(TEXT("%s  ·  Q / B: %s  ·  %s"), *Player.GetClassName(),
        *Player.GetClassAbilityName(), Player.IsClassAbilityReady() ? TEXT("READY") : TEXT("CHARGING")),
        FVector2D(Gap + 15 * Scale, Gap + 56 * Scale), .82f,
        Player.IsClassAbilityReady() ? Mint : Secondary);
    const FString Objective = Rules.Complete ? TEXT("Expedition complete")
        : Rules.CanExtract() ? TEXT("Reach the evacuation pad")
        : Waypoint ? FString::Printf(TEXT("Survey %s"), *Waypoint->Name) : TEXT("Find the signal");
    Text(Objective, FVector2D(Gap + 15 * Scale, Gap + 80 * Scale), 1.f, Amber);
    Text(FString::Printf(TEXT("REPORTS %d / %d      XP %d"), Rules.Reports(), Nightfall::Recon::SiteCount, Rules.Experience()),
        FVector2D(Gap + 15 * Scale, Gap + 106 * Scale), .86f, Secondary);

    Panel(FVector2D(Gap, Bottom), FVector2D(268, 85) * Scale, Back);
    Text(Player.GetClassName() + TEXT(" OPERATIVE"), FVector2D(Gap + 13 * Scale, Bottom + 12 * Scale), 1.02f, Ink);
    Text(FString::Printf(TEXT("%d / %d HP"), FMath::CeilToInt(Player.GetHealth()),
        FMath::CeilToInt(Player.GetMaxHealth())),
        FVector2D(Gap + 190 * Scale, Bottom + 12 * Scale), 1.02f, Ink);
    Panel(FVector2D(Gap + 13 * Scale, Bottom + 41 * Scale), FVector2D(242, 6) * Scale, Rule);
    Panel(FVector2D(Gap + 13 * Scale, Bottom + 41 * Scale),
        FVector2D(242 * FMath::Clamp(Player.GetHealth() / Player.GetMaxHealth(), 0.f, 1.f), 6) * Scale,
        Player.GetHealth() > 30 ? Mint : Alert);
    Text(FString::Printf(TEXT("%d IN SQUAD"), State.PlayerArray.Num()),
        FVector2D(Gap + 13 * Scale, Bottom + 58 * Scale), .88f, Secondary);

    const double Right = Screen.X - 267 * Scale;
    Panel(FVector2D(Right, Bottom), FVector2D(237, 85) * Scale, Back);
    const FString Ammo = FString::Printf(TEXT("%02d  /  %03d"), Player.GetCells(), Player.GetReserve());
    Text(Ammo, FVector2D(Right + 13 * Scale, Bottom + 9 * Scale), 1.46f, Ink);
    const FNightfallInteraction Use = State.FindInteraction(Player.GetActorLocation());
    const bool bCanInteract = Use.Site && Player.IsCombatReady();
    const TCHAR* ReloadPrompt = bCanInteract ? TEXT("PULSE CARBINE . R RELOAD")
        : TEXT("PULSE CARBINE . R / SQUARE RELOAD");
    Text(Player.IsReloading() ? TEXT("CHARGING CELLS") : ReloadPrompt,
        FVector2D(Right + 13 * Scale, Bottom + 59 * Scale), .86f, Secondary);

    if (bCanInteract)
    {
        const TCHAR* Verb = Use.Kind == ENightfallInteraction::Survey ? TEXT("Survey")
            : Use.Kind == ENightfallInteraction::Cache ? TEXT("Open") : TEXT("Extract at");
        const FString Prompt = FString::Printf(TEXT("E / SQUARE  %s %s"), Verb, *Use.Site->Name);
        const FVector2D Anchor(Screen.X * .5, Screen.Y * .70);
        Panel(Anchor - FVector2D(238, 9) * Scale, FVector2D(476, 41) * Scale, Back);
        Text(Prompt, Anchor, 1.08f, Amber, true);
    }

    const FString Feedback = Player.GetStatusMessage();
    if (!Feedback.IsEmpty())
    {
        Text(Feedback, FVector2D(Screen.X * .5, Screen.Y * .76), 1.f, Amber, true);
    }
    else if (!State.GetLatestReport().IsEmpty())
    {
        Text(State.GetLatestReport(), FVector2D(Screen.X * .5, Screen.Y - 41 * Scale), .92f, Secondary, true);
    }

    if (!Player.IsCombatReady() || Rules.Complete)
    {
        const FVector2D Origin = Screen * .5 - FVector2D(275, 98) * Scale;
        Panel(Origin, FVector2D(550, 194) * Scale, Back);
        Line(Origin, Origin + FVector2D(550 * Scale, 0), Rules.Complete ? Mint : Alert, 2);
        Text(Rules.Complete ? TEXT("BLACKWATER SIGNAL RECOVERED") : TEXT("OPERATIVE DOWN"),
            FVector2D(Screen.X * .5, Origin.Y + 34 * Scale), 1.72f, Ink, true);
        Text(Rules.Complete ? TEXT("Your squad opened the evacuation channel.") : TEXT("Reinforcement is on the way."),
            FVector2D(Screen.X * .5, Origin.Y + 91 * Scale), 1.07f, Secondary, true);
        if (Rules.Complete)
        {
            Text(FString::Printf(TEXT("%d XP   /   %d SURVEY REPORTS"), Rules.Experience(), Rules.Reports()),
                FVector2D(Screen.X * .5, Origin.Y + 128 * Scale), 1.05f, Mint, true);
        }
    }
}
