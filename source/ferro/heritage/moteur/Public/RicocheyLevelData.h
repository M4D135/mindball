#pragma once

#include "CoreMinimal.h"

// Dosage de la montee en difficulte, expose pour que l'implementation ET les
// tests partagent UNE SEULE table. Elle etait dupliquee des deux cotes : le
// test recopiait les seuils, donc il validait sa propre copie et non le code.
// Renvoie TNumericLimits<int32>::Max() quand plus rien n'est bride.
RICOCHEY_API int32 RicocheyMovingHoleBudget(int32 StageNumber);
RICOCHEY_API int32 RicocheyMovingObstacleBudget(int32 StageNumber);

struct RICOCHEY_API FRicocheyHoleData
{
    FString Shape = TEXT("rect");
    FString Mode = TEXT("fixed");
    FString Axis = TEXT("x");
    float Rotation = 0.0f;
    float X = 0.0f;
    float Y = 0.0f;
    float Width = 420.0f;
    float Height = 420.0f;
    float Period = 3.4f;
    float Amplitude = 0.0f;
    float Phase = 0.0f;
    float OpenTime = 2.55f;
    float CloseTime = 0.78f;
    float TransitionTime = 0.42f;
    bool bContourEntier = false; // Ouverture unique fixe des packs restaurés.
};

struct RICOCHEY_API FRicocheyGateData
{
    FString Id;
    FString Cover = TEXT("plein");
    FString Color;
    float Z = 1650.0f;
    float X = 0.0f;
    float Y = 0.0f;
    float Width = 720.0f;
    float Height = 960.0f;
    float Thickness = 220.0f;
    int32 HitPoints = 4;
    bool bOpaque = true;
    bool bBreakable = false;
    TArray<FRicocheyHoleData> Holes;
};

struct RICOCHEY_API FRicocheyObstacleData
{
    FString Id;
    FString Kind = TEXT("block");
    FString Mode = TEXT("fixed");
    FString Shape = TEXT("box");
    FString Drop;
    FString Color;
    float Z = 2400.0f;
    float X = 0.0f;
    float Y = 0.0f;
    float X2 = 0.0f;
    float Y2 = 0.0f;
    float Width = 160.0f;
    float Height = 200.0f;
    float Depth = 220.0f;
    float Amplitude = 0.0f;
    float Speed = 1.0f;
    float Phase = 0.0f;
    float Angle = 0.0f;
    float RotationX = 0.0f;
    float RotationY = 0.0f;
    float TravelTime = 1.45f;
    float PauseTime = 0.0f;
    int32 HitPoints = 2;
    bool bCube = false;
    bool bLocked = false;
    bool bBreakable = false;
};

struct RICOCHEY_API FRicocheyPowerUpData
{
    FString Id;
    FString Kind = TEXT("life");
    float Z = 3000.0f;
    float X = 0.0f;
    float Y = 0.0f;
};

struct RICOCHEY_API FRicocheyMagnetData
{
    FString Id;
    float Z = 3000.0f;
    int32 Side = 0;
    float X = 0.0f;
    float Y = 0.0f;
    float RotationX = 0.0f;
    float RotationY = 0.0f;
    float RotationZ = 0.0f;
    float Size = 1.0f;
    // Valeurs de l'atelier Godot final. Les anciens defauts Unreal rendaient
    // le fer a cheval presque deux fois trop epais et changeaient sa portee.
    float Thickness = 44.0f;
    float Reach = 260.0f;
    float Strength = 720.0f;
    bool bLocked = false;
};

struct RICOCHEY_API FRicocheyFinishData
{
    FString Id;
    float Z = 13800.0f;
    bool bLocked = false;
};

struct RICOCHEY_API FRicocheyStageTheme
{
    float Hue = 0.58f;
    float Saturation = 0.72f;
    float ValueScale = 0.48f;
    bool bRainbow = false;
    FString Floor = TEXT("grid");
    FString Light = TEXT("normal");
    FString Wall = TEXT("auto");
    bool GalerieAbyssale = false;
    bool AtelierMagnetique = false;
    bool ArcadeFantome = false;
    bool BaieSpatiale = false; // Fenêtre orbitale FERRO (visuel seul, hors RNG/collision)
    int32 AtelierMusical = -1; // Grammaire FERRO d’Infini ; absent des packs historiques.

    FLinearColor MainColor(float Value = 1.0f) const;
};

struct RICOCHEY_API FRicocheyStageData
{
    FString Name = TEXT("EPISODE 1 - STAGE 01");
    FString Status = TEXT("brouillon");
    FString OrientationPreference = TEXT("neutral");
    FString OrientationHint;
    float AuthorTime = 0.0f;
    float Span = 14400.0f;
    FRicocheyStageTheme Theme;
    TArray<FRicocheyGateData> Gates;
    TArray<FRicocheyObstacleData> Obstacles;
    TArray<FRicocheyPowerUpData> PowerUps;
    TArray<FRicocheyMagnetData> Magnets;
    TArray<FRicocheyFinishData> Finishes;
};

struct RICOCHEY_API FRicocheyPassabilityIssue
{
    FString ItemId;
    FString Message;
    float SafeWindowSeconds = 0.0f;
    bool bHardFailure = false;
};

struct RICOCHEY_API FRicocheyPassabilityReport
{
    int32 AuditedGates = 0;
    int32 AuditedObstacles = 0;
    int32 HardFailures = 0;
    int32 ComfortWarnings = 0;
    float NarrowestHardWindowSeconds = 0.0f;
    float NarrowestComfortWindowSeconds = 0.0f;
    TArray<FRicocheyPassabilityIssue> Issues;

    bool IsPlayable() const { return HardFailures == 0; }
};

class RICOCHEY_API FRicocheyLevelPack
{
public:
    static constexpr int32 FormatVersion = 1;

    bool LoadBundledEpisodeOne();
    // Charge le pack fixe d'un episode (1..3). Les rustines « official mobile
    // first » restent gardees par IsOfficialEpisodeOnePack : elles ne touchent
    // QUE l'Episode 1, jamais un pack 2/3.
    bool LoadBundledEpisode(int32 EpisodeNumber);
    bool LoadDraftOrBundled();
    bool LoadFromFile(const FString& Path);
    bool SaveDraft() const;
    bool SaveToFile(const FString& Path) const;

    int32 Num() const { return Stages.Num(); }
    bool IsValidIndex(const int32 Index) const { return Stages.IsValidIndex(Index); }
    FRicocheyStageData& Stage(const int32 Index) { return Stages[Index]; }
    const FRicocheyStageData& Stage(const int32 Index) const { return Stages[Index]; }
    float StageStart(int32 Index) const;
    float TotalSpan() const;

    static FString BundledEpisodeOnePath();
    static FString BundledEpisodePath(int32 EpisodeNumber);
    // Vrai si le pack fixe de cet episode est present sur disque (l'UI ne doit
    // proposer un episode que si son pack existe reellement).
    static bool IsEpisodeAvailable(int32 EpisodeNumber);
    static FString DraftPath();
    static FLinearColor ParseHexColor(const FString& Value, const FLinearColor& Fallback);
    static void ApplyPassageComfort(FRicocheyStageData& Stage);
    static FRicocheyHoleData AdaptOpeningToWorld(
        const FRicocheyHoleData& Hole,
        const FVector2D& WorldHalf);
    static FRicocheyHoleData EffectiveOpening(const FRicocheyHoleData& Hole, float TimeSeconds);
    static FRicocheyHoleData EffectiveOpening(
        const FRicocheyHoleData& Hole,
        float TimeSeconds,
        const FVector2D& WorldHalf);
    static bool OpeningAdmits(const FRicocheyHoleData& Hole, const FVector2D& Point, float Radius);
    static float OpeningCornerRadius(const FRicocheyHoleData& Hole)
    {
        if (!(Hole.Shape.IsEmpty() || Hole.Shape.Equals(TEXT("rect"), ESearchCase::IgnoreCase)
            || Hole.Shape.Equals(TEXT("rectangle"), ESearchCase::IgnoreCase))) return 0.f;
        return FMath::Clamp(FMath::Min(Hole.Width,Hole.Height)*.065f,0.f,26.f);
    }
    // Distance orientée du rectangle à 4 facettes par coin. Les normes
    // et plans sont ceux du chant maillé, jamais ceux d'un disque idéal.
    static float OpeningRectDistance(const FRicocheyHoleData& Hole,float X,float Y)
    {
        const float HalfWidth=Hole.Width*.5f,HalfHeight=Hole.Height*.5f;
        const float Rect=FMath::Max(FMath::Abs(X)-HalfWidth,FMath::Abs(Y)-HalfHeight);
        const float R=OpeningCornerRadius(Hole);
        if(R<=0.f)return Rect;
        const float U=FMath::Abs(X)-HalfWidth+R,V=FMath::Abs(Y)-HalfHeight+R;
        const float A=FMath::Max(.98078528f*U+.195090322f*V,.195090322f*U+.98078528f*V);
        const float B=FMath::Max(.831469612f*U+.555570233f*V,.555570233f*U+.831469612f*V);
        return FMath::Max(Rect,FMath::Max(A,B)-.98078528f*R);
    }
    static FVector2D OpeningPassCenter(const FRicocheyHoleData& Hole);
    static FVector2D EffectiveObstacleCenter(
        const FRicocheyObstacleData& Obstacle,
        float TimeSeconds,
        const FVector2D& WorldHalf);
    static bool ObstacleContainsBall(
        const FRicocheyObstacleData& Obstacle,
        const FVector2D& BallCenter,
        float TimeSeconds,
        const FVector2D& WorldHalf,
        float Radius);
    static FRicocheyPassabilityReport AuditStagePassability(
        const FRicocheyStageData& Stage,
        const FVector2D& WorldHalf);

    FString Title = TEXT("Ricochey Episode 1");
    TArray<FRicocheyStageData> Stages;
};
