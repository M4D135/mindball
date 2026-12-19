#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "RicocheyLevelData.h"

namespace
{
constexpr float PassageRadius = 104.0f;
constexpr float ReachLimitX = 165.0f;
constexpr float ReachLimitY = 285.0f;

bool IsComfortable(const FRicocheyHoleData& Hole)
{
    const FVector2D Center = FRicocheyLevelPack::OpeningPassCenter(Hole);
    return FRicocheyLevelPack::OpeningAdmits(Hole, Center, PassageRadius)
        && FMath::Abs(static_cast<float>(Center.X)) <= ReachLimitX + KINDA_SMALL_NUMBER
        && FMath::Abs(static_cast<float>(Center.Y)) <= ReachLimitY + KINDA_SMALL_NUMBER;
}

FRicocheyHoleData SliderExtreme(const FRicocheyHoleData& Hole, const float Direction)
{
    FRicocheyHoleData Extreme = Hole;
    if (Hole.Axis.Equals(TEXT("y"), ESearchCase::CaseSensitive))
    {
        Extreme.Y += Direction * Hole.Amplitude;
    }
    else
    {
        Extreme.X += Direction * Hole.Amplitude;
    }
    return Extreme;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRicocheyOfficialPackSafetyTest,
    "Ricochey.Levels.OfficialPackSafety",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheyOfficialPackSafetyTest::RunTest(const FString& Parameters)
{
    FRicocheyLevelPack Pack;
    if (!TestTrue(TEXT("Bundled Episode 1 loads"), Pack.LoadBundledEpisodeOne()))
    {
        return false;
    }
    TestEqual(TEXT("Episode 1 contains the 50 curated stages"), Pack.Num(), 50);
    if (Pack.IsValidIndex(0))
    {
        const FRicocheyStageTheme& OpeningTheme = Pack.Stage(0).Theme;
        TestEqual(TEXT("The opening stage uses the bright lighting profile"),
            OpeningTheme.Light, FString(TEXT("bright")));
        TestEqual(TEXT("The opening stage uses one coherent bright steel family"),
            OpeningTheme.Wall, FString(TEXT("brushed_steel")));
        TestTrue(TEXT("The opening stage remains colorful without starting in darkness"),
            OpeningTheme.ValueScale >= 0.60f && OpeningTheme.Saturation >= 0.60f);
    }

    int32 OpeningCount = 0;
    int32 SliderCount = 0;
    int32 TriangleCount = 0;
    int32 MaximumOpeningsPerGate = 0;
    for (int32 StageIndex = 0; StageIndex < Pack.Num(); ++StageIndex)
    {
        const FRicocheyStageData& Stage = Pack.Stage(StageIndex);
        if (Stage.Span < 4800.0f)
        {
            AddError(FString::Printf(TEXT("Stage %d span is too short: %.1f"), StageIndex + 1, Stage.Span));
        }
        float PreviousDepth = -TNumericLimits<float>::Max();
        for (const FRicocheyGateData& Gate : Stage.Gates)
        {
            MaximumOpeningsPerGate = FMath::Max(MaximumOpeningsPerGate, Gate.Holes.Num());
            if (Gate.Z < PreviousDepth)
            {
                AddError(FString::Printf(TEXT("Stage %d gates are not sorted at %s"), StageIndex + 1, *Gate.Id));
            }
            PreviousDepth = Gate.Z;
            for (const FRicocheyHoleData& Hole : Gate.Holes)
            {
                ++OpeningCount;
                if (Hole.Shape.Equals(TEXT("triangle"), ESearchCase::CaseSensitive))
                {
                    ++TriangleCount;
                }
                if (!IsComfortable(Hole))
                {
                    const FVector2D Center = FRicocheyLevelPack::OpeningPassCenter(Hole);
                    AddError(FString::Printf(
                        TEXT("Stage %d has an uncomfortable %s opening at %.2f, %.2f"),
                        StageIndex + 1,
                        *Hole.Shape,
                        Center.X,
                        Center.Y));
                }
                if (Hole.Mode.Equals(TEXT("slider"), ESearchCase::CaseSensitive))
                {
                    ++SliderCount;
                    for (const float Direction : {-1.0f, 1.0f})
                    {
                        if (!IsComfortable(SliderExtreme(Hole, Direction)))
                        {
                            AddError(FString::Printf(
                                TEXT("Stage %d slider %s is uncomfortable at its %s extreme"),
                                StageIndex + 1,
                                *Gate.Id,
                                Direction < 0.0f ? TEXT("negative") : TEXT("positive")));
                        }
                    }
                }
            }
        }
    }
    TestEqual(TEXT("The official snapshot contains every opening"), OpeningCount, 395);
    TestEqual(TEXT("The official snapshot contains every triangle"), TriangleCount, 90);
    // 70 sliders sont AUTHORES, mais le dosage progressif (ApplyProgressiveIntroduction)
    // fige les trous mobiles en trop. 62 restent mobiles apres chargement.
    // MAJ 05/08 : 64 -> 62. La rampe couvre desormais aussi les stages 17-29, ou
    // la campagne de mesure relevait les pics de morts ; elle se retire au-dela.
    // Les deux sliders concernes sont aux stages 22 et 28. Contrat voulu, pas une perte.
    TestEqual(TEXT("The official snapshot keeps the curated sliders after ramping"), SliderCount, 62);
    TestTrue(TEXT("The pack exercises multi-opening wall rendering"), MaximumOpeningsPerGate > 1);

    if (Pack.Stage(0).Gates.IsValidIndex(0) && Pack.Stage(0).Gates[0].Holes.IsValidIndex(0))
    {
        const FRicocheyHoleData& Snapshot = Pack.Stage(0).Gates[0].Holes[0];
        TestTrue(TEXT("Rectangles do not receive an invented minimum width"),
            FMath::IsNearlyEqual(Snapshot.Width, 376.94f, 0.001f));
        TestTrue(TEXT("Rectangles do not receive an invented minimum height"),
            FMath::IsNearlyEqual(Snapshot.Height, 356.36f, 0.001f));
        TestTrue(TEXT("The first gate keeps the repositioned opening without a left return"),
            FMath::IsNearlyEqual(Snapshot.X, -96.0f, 0.001f));
        TestTrue(TEXT("The first gate leaves a visible margin from the ceiling"),
            FMath::IsNearlyEqual(Snapshot.Y, -25.0f, 0.001f));
    }
    else
    {
        AddError(TEXT("The stage 1 tuning snapshot is missing"));
    }

    if (Pack.Stage(19).Gates.IsValidIndex(2) && Pack.Stage(19).Gates[2].Holes.IsValidIndex(1))
    {
        const FRicocheyHoleData& Snapshot = Pack.Stage(19).Gates[2].Holes[1];
        TestEqual(TEXT("The expansion snapshot keeps its source gate"), Pack.Stage(19).Gates[2].Id, FString(TEXT("l20_g02")));
        TestTrue(TEXT("Diamond expansion uses fourteen-step Godot formula for width"),
            FMath::IsNearlyEqual(Snapshot.Width, 334.7599f, 0.01f));
        TestTrue(TEXT("Diamond expansion uses fourteen-step Godot formula for height"),
            FMath::IsNearlyEqual(Snapshot.Height, 293.7820f, 0.01f));
        TestTrue(TEXT("Expanded diamond center is clamped to the paddle reach limit"),
            FMath::IsNearlyEqual(Snapshot.X, 165.0f, 0.001f));
    }
    else
    {
        AddError(TEXT("The stage 20 tuning snapshot is missing"));
    }

    const FRicocheyStageData& StageSeven = Pack.Stage(6);
    int32 SafetyPowerCount = 0;
    const FRicocheyPowerUpData* SafetyPower = nullptr;
    for (const FRicocheyPowerUpData& Power : StageSeven.PowerUps)
    {
        if (Power.Id.Equals(TEXT("l07_p_safety"), ESearchCase::CaseSensitive))
        {
            ++SafetyPowerCount;
            SafetyPower = &Power;
        }
    }
    TestEqual(TEXT("Official stage 7 shield is added exactly once"), SafetyPowerCount, 1);
    if (SafetyPower != nullptr)
    {
        TestEqual(TEXT("Official stage 7 correction uses shield"), SafetyPower->Kind, FString(TEXT("shield")));
        TestTrue(TEXT("Official stage 7 shield depth matches Godot"), FMath::IsNearlyEqual(SafetyPower->Z, 7300.0f));
        TestTrue(TEXT("Official stage 7 shield X matches Godot"), FMath::IsNearlyEqual(SafetyPower->X, -85.0f));
        TestTrue(TEXT("Official stage 7 shield Y matches Godot"), FMath::IsNearlyEqual(SafetyPower->Y, -20.0f));
    }

    if (Pack.Stage(8).Gates.IsValidIndex(4) && Pack.Stage(8).Gates[4].Holes.IsValidIndex(0))
    {
        const FRicocheyHoleData& StageNineHole = Pack.Stage(8).Gates[4].Holes[0];
        TestEqual(TEXT("Official stage 9 correction targets l09_g04"), Pack.Stage(8).Gates[4].Id, FString(TEXT("l09_g04")));
        TestTrue(TEXT("Official stage 9 Y cap matches Godot"), FMath::IsNearlyEqual(StageNineHole.Y, 235.0f));
        TestTrue(TEXT("Official stage 9 minimum width matches Godot"), FMath::IsNearlyEqual(StageNineHole.Width, 400.0f));
        TestTrue(TEXT("Official stage 9 minimum height matches Godot"), FMath::IsNearlyEqual(StageNineHole.Height, 370.0f));
    }
    else
    {
        AddError(TEXT("The stage 9 official correction target is missing"));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRicocheyPassageComfortParityTest,
    "Ricochey.Levels.PassageComfortParity",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheyPassageComfortParityTest::RunTest(const FString& Parameters)
{
    FRicocheyStageData Stage;
    FRicocheyGateData Gate;
    Gate.X = 77.0f;
    Gate.Y = 88.0f;
    Gate.Width = 500.0f;
    Gate.Height = 600.0f;

    FRicocheyHoleData Expanded;
    Expanded.X = 300.0f;
    Expanded.Y = -400.0f;
    Expanded.Width = 100.0f;
    Expanded.Height = 100.0f;
    Gate.Holes.Add(Expanded);

    FRicocheyHoleData Triangle;
    Triangle.Shape = TEXT("triangle");
    Triangle.Width = 300.0f;
    Triangle.Height = 300.0f;
    Gate.Holes.Add(Triangle);

    FRicocheyHoleData HorizontalSlider;
    HorizontalSlider.Mode = TEXT("slider");
    HorizontalSlider.Axis = TEXT("x");
    HorizontalSlider.X = 25.0f;
    HorizontalSlider.Width = 400.0f;
    HorizontalSlider.Height = 380.0f;
    HorizontalSlider.Amplitude = 500.0f;
    Gate.Holes.Add(HorizontalSlider);

    FRicocheyHoleData VerticalSlider = HorizontalSlider;
    VerticalSlider.Axis = TEXT("y");
    VerticalSlider.X = 0.0f;
    VerticalSlider.Y = 100.0f;
    Gate.Holes.Add(VerticalSlider);

    Stage.Gates.Add(Gate);
    FRicocheyLevelPack::ApplyPassageComfort(Stage);
    const FRicocheyGateData& TunedGate = Stage.Gates[0];

    TestTrue(TEXT("Passage tuning does not rewrite gate width"), FMath::IsNearlyEqual(TunedGate.Width, 500.0f));
    TestTrue(TEXT("Passage tuning does not rewrite gate height"), FMath::IsNearlyEqual(TunedGate.Height, 600.0f));
    TestTrue(TEXT("Passage tuning ignores gate-local X"), FMath::IsNearlyEqual(TunedGate.X, 77.0f));
    TestTrue(TEXT("Passage tuning ignores gate-local Y"), FMath::IsNearlyEqual(TunedGate.Y, 88.0f));

    const FRicocheyHoleData& TunedExpanded = TunedGate.Holes[0];
    TestTrue(TEXT("Small width follows the exact 1.08 plus 4 expansion"),
        FMath::IsNearlyEqual(TunedExpanded.Width, 227.64f, 0.02f));
    TestTrue(TEXT("Small height follows the exact 1.08 plus 4 expansion"),
        FMath::IsNearlyEqual(TunedExpanded.Height, 227.64f, 0.02f));
    TestTrue(TEXT("Opening center clamps to the exact horizontal reach limit"),
        FMath::IsNearlyEqual(TunedExpanded.X, ReachLimitX));
    TestTrue(TEXT("Opening center clamps to the exact vertical reach limit"),
        FMath::IsNearlyEqual(TunedExpanded.Y, -ReachLimitY));
    TestTrue(TEXT("Expanded opening admits ball radius 40 plus aim margin 64"), IsComfortable(TunedExpanded));

    const FRicocheyHoleData& TunedTriangle = TunedGate.Holes[1];
    TestTrue(TEXT("Triangle-only minimum width matches Godot"),
        FMath::IsNearlyEqual(TunedTriangle.Width, 400.0f));
    TestTrue(TEXT("Triangle-only minimum height matches Godot"),
        FMath::IsNearlyEqual(TunedTriangle.Height, 360.0f));

    FRicocheyHoleData RadiusBoundary;
    RadiusBoundary.Width = PassageRadius * 2.0f;
    RadiusBoundary.Height = PassageRadius * 2.0f;
    TestTrue(TEXT("The exact 104 radius is admitted at equality"),
        FRicocheyLevelPack::OpeningAdmits(RadiusBoundary, FVector2D::ZeroVector, PassageRadius));
    RadiusBoundary.Width -= 0.02f;
    TestFalse(TEXT("Less than the exact 104 radius is rejected"),
        FRicocheyLevelPack::OpeningAdmits(RadiusBoundary, FVector2D::ZeroVector, PassageRadius));

    const FRicocheyHoleData& TunedHorizontal = TunedGate.Holes[2];
    TestTrue(TEXT("Horizontal slider amplitude keeps the four-unit edge buffer"),
        FMath::IsNearlyEqual(TunedHorizontal.Amplitude, 136.0f));
    TestTrue(TEXT("Horizontal slider negative extreme is comfortable"),
        IsComfortable(SliderExtreme(TunedHorizontal, -1.0f)));
    TestTrue(TEXT("Horizontal slider positive extreme is comfortable"),
        IsComfortable(SliderExtreme(TunedHorizontal, 1.0f)));

    const FRicocheyHoleData& TunedVertical = TunedGate.Holes[3];
    TestTrue(TEXT("Vertical slider amplitude keeps the four-unit edge buffer"),
        FMath::IsNearlyEqual(TunedVertical.Amplitude, 181.0f));
    TestTrue(TEXT("Vertical slider negative extreme is comfortable"),
        IsComfortable(SliderExtreme(TunedVertical, -1.0f)));
    TestTrue(TEXT("Vertical slider positive extreme is comfortable"),
        IsComfortable(SliderExtreme(TunedVertical, 1.0f)));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRicocheyOpeningWorldAdaptationTest,
    "Ricochey.Levels.OpeningWorldAdaptation",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheyOpeningWorldAdaptationTest::RunTest(const FString& Parameters)
{
    const FVector2D WideWorldHalf(624.0f, 260.0f);
    FRicocheyHoleData Authored;
    Authored.X = 360.0f;
    Authored.Y = -70.0f;
    Authored.Width = 220.0f;
    Authored.Height = 260.0f;
    Authored.Axis = TEXT("x");
    Authored.Amplitude = 120.0f;

    const FRicocheyHoleData Adapted = FRicocheyLevelPack::AdaptOpeningToWorld(Authored, WideWorldHalf);
    TestTrue(TEXT("Wide X center clamps after multiplying by k"), FMath::IsNearlyEqual(Adapted.X, 514.0f));
    TestTrue(TEXT("Wide adaptation preserves Y"), FMath::IsNearlyEqual(Adapted.Y, -70.0f));
    TestTrue(TEXT("Wide adaptation preserves width"), FMath::IsNearlyEqual(Adapted.Width, 220.0f));
    TestTrue(TEXT("Wide adaptation preserves height"), FMath::IsNearlyEqual(Adapted.Height, 260.0f));
    TestTrue(TEXT("Wide adaptation removes motion that would leave the corridor"), FMath::IsNearlyZero(Adapted.Amplitude));

    FRicocheyHoleData LowOpening = Authored;
    LowOpening.X = 0.0f;
    LowOpening.Y = 300.0f;
    LowOpening.Width = 360.0f;
    LowOpening.Height = 280.0f;
    const FRicocheyHoleData RaisedOpening = FRicocheyLevelPack::AdaptOpeningToWorld(LowOpening, WideWorldHalf);
    TestTrue(TEXT("A wide viewport raises a low opening fully into the corridor"),
        FMath::IsNearlyEqual(RaisedOpening.Y, 120.0f));

    FRicocheyHoleData Oversized = Authored;
    Oversized.Width = 1400.0f;
    const FRicocheyHoleData CenteredOversized = FRicocheyLevelPack::AdaptOpeningToWorld(Oversized, WideWorldHalf);
    TestTrue(TEXT("An opening wider than the corridor is centered"), FMath::IsNearlyZero(CenteredOversized.X));
    TestTrue(TEXT("An oversized opening keeps its authored width"), FMath::IsNearlyEqual(CenteredOversized.Width, 1400.0f));

    FRicocheyHoleData HorizontalSlider;
    HorizontalSlider.Mode = TEXT("slider");
    HorizontalSlider.Axis = TEXT("x");
    HorizontalSlider.X = 180.0f;
    HorizontalSlider.Y = -70.0f;
    HorizontalSlider.Width = 200.0f;
    HorizontalSlider.Height = 260.0f;
    HorizontalSlider.Period = 4.0f;
    HorizontalSlider.Phase = 0.0f;
    HorizontalSlider.Amplitude = 120.0f;
    const FRicocheyHoleData WidePositive = FRicocheyLevelPack::EffectiveOpening(
        HorizontalSlider,
        1.0f,
        WideWorldHalf);
    const FRicocheyHoleData WideNegative = FRicocheyLevelPack::EffectiveOpening(
        HorizontalSlider,
        3.0f,
        WideWorldHalf);
    TestTrue(TEXT("EffectiveOpening adapts center then applies positive animation"),
        FMath::IsNearlyEqual(WidePositive.X, 520.0f, 0.01f));
    TestTrue(TEXT("EffectiveOpening adapts center then applies negative animation"),
        FMath::IsNearlyEqual(WideNegative.X, 104.0f, 0.01f));
    TestTrue(TEXT("EffectiveOpening still preserves dimensions in wide"),
        FMath::IsNearlyEqual(WidePositive.Width, 200.0f)
        && FMath::IsNearlyEqual(WidePositive.Height, 260.0f));

    FRicocheyHoleData VerticalSlider = HorizontalSlider;
    VerticalSlider.Axis = TEXT("y");
    VerticalSlider.X = 90.0f;
    const FRicocheyHoleData WideVertical = FRicocheyLevelPack::EffectiveOpening(
        VerticalSlider,
        1.0f,
        WideWorldHalf);
    TestTrue(TEXT("Y-axis slider still scales its X center"), FMath::IsNearlyEqual(WideVertical.X, 156.0f));
    TestTrue(TEXT("Y-axis slider amplitude is limited by the short wide corridor"),
        FMath::IsNearlyEqual(WideVertical.Y, -10.0f, 0.01f));

    const FRicocheyHoleData Legacy = FRicocheyLevelPack::EffectiveOpening(HorizontalSlider, 1.0f);
    const FRicocheyHoleData ExplicitPortrait = FRicocheyLevelPack::EffectiveOpening(
        HorizontalSlider,
        1.0f,
        FVector2D(360.0f, 480.0f));
    TestTrue(TEXT("Legacy overload is the explicit portrait world"),
        FMath::IsNearlyEqual(Legacy.X, ExplicitPortrait.X)
        && FMath::IsNearlyEqual(Legacy.Y, ExplicitPortrait.Y)
        && FMath::IsNearlyEqual(Legacy.Width, ExplicitPortrait.Width)
        && FMath::IsNearlyEqual(Legacy.Height, ExplicitPortrait.Height));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRicocheyObstacleMotionAndCollisionTest,
    "Ricochey.Levels.ObstacleMotionAndCollision",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheyObstacleMotionAndCollisionTest::RunTest(const FString& Parameters)
{
    const FVector2D PortraitWorld(360.0f, 480.0f);
    FRicocheyObstacleData Horizontal;
    Horizontal.Mode = TEXT("move_x");
    Horizontal.X = 20.0f;
    Horizontal.Y = -30.0f;
    Horizontal.Width = 160.0f;
    Horizontal.Height = 200.0f;
    Horizontal.Amplitude = 120.0f;
    Horizontal.Speed = 1.0f;
    Horizontal.Phase = 0.0f;
    const FVector2D HorizontalPeak = FRicocheyLevelPack::EffectiveObstacleCenter(
        Horizontal,
        PI * 0.5f,
        PortraitWorld);
    TestTrue(TEXT("move_x follows amplitude, speed and phase"),
        FMath::IsNearlyEqual(HorizontalPeak.X, 140.0f, 0.01f)
        && FMath::IsNearlyEqual(HorizontalPeak.Y, -30.0f, 0.01f));

    FRicocheyObstacleData Shuttle = Horizontal;
    Shuttle.Mode = TEXT("move_ab");
    Shuttle.X = -180.0f;
    Shuttle.Y = -120.0f;
    Shuttle.X2 = 180.0f;
    Shuttle.Y2 = 120.0f;
    Shuttle.TravelTime = 2.0f;
    Shuttle.PauseTime = 0.5f;
    Shuttle.Phase = 0.0f;
    const FVector2D ShuttleEnd = FRicocheyLevelPack::EffectiveObstacleCenter(Shuttle, 2.25f, PortraitWorld);
    const FVector2D ShuttleMid = FRicocheyLevelPack::EffectiveObstacleCenter(Shuttle, 1.0f, PortraitWorld);
    TestTrue(TEXT("move_ab pauses at B"),
        FMath::IsNearlyEqual(ShuttleEnd.X, 180.0f, 0.01f)
        && FMath::IsNearlyEqual(ShuttleEnd.Y, 120.0f, 0.01f));
    TestTrue(TEXT("move_ab uses smooth symmetric travel"),
        FMath::IsNearlyZero(ShuttleMid.X, 0.01f)
        && FMath::IsNearlyZero(ShuttleMid.Y, 0.01f));

    FRicocheyObstacleData Box;
    Box.Shape = TEXT("box");
    Box.Width = 160.0f;
    Box.Height = 200.0f;
    Box.Angle = 30.0f;
    TestTrue(TEXT("A rotated box catches the ball at its centre"),
        FRicocheyLevelPack::ObstacleContainsBall(Box, FVector2D::ZeroVector, 0.0f, PortraitWorld, 40.0f));
    TestFalse(TEXT("A rotated box leaves distant routes free"),
        FRicocheyLevelPack::ObstacleContainsBall(Box, FVector2D(300.0f, 420.0f), 0.0f, PortraitWorld, 40.0f));

    FRicocheyObstacleData Sphere = Box;
    Sphere.Shape = TEXT("sphere");
    Sphere.Angle = 0.0f;
    TestTrue(TEXT("Rounded obstacle includes its ball-radius shell"),
        FRicocheyLevelPack::ObstacleContainsBall(Sphere, FVector2D(119.0f, 0.0f), 0.0f, PortraitWorld, 40.0f));
    TestFalse(TEXT("Rounded obstacle rejects points beyond its shell"),
        FRicocheyLevelPack::ObstacleContainsBall(Sphere, FVector2D(121.0f, 0.0f), 0.0f, PortraitWorld, 40.0f));
    return true;
}

// Episode 2 : meme preuve deterministe que l'Episode 1. Le pack est GENERE
// (Scripts/generate_episode.py) puis retouche a la main ; il ne vaut rien tant
// que les 50 stages ne passent pas dans les 4 profils. Les rustines « official
// mobile first » ne s'y appliquent pas (garde IsOfficialEpisodeOnePack).
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRicocheyProgressiveDifficultyTest,
    "Ricochey.Levels.ProgressiveDifficultyRamp",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheyProgressiveDifficultyTest::RunTest(const FString& Parameters)
{
    static_cast<void>(Parameters);
    // REGRESSION 03/08 (David : « simplicite des premiers niveaux, on doit
    // faire du progressif, pas difficile d'entree »). Mesure AVANT correctif :
    // stages 1-5 identiques (0 mobile), puis le stage 6 lachait TROIS trous
    // mobiles d'un coup sur quatre portes. Ce test verrouille le dosage.
    FRicocheyLevelPack Pack;
    if (!TestTrue(TEXT("Episode 1 loads"), Pack.LoadBundledEpisodeOne()))
    {
        return false;
    }
    for (int32 Index = 0; Index < Pack.Num(); ++Index)
    {
        const int32 StageNumber = Index + 1;
        const FRicocheyStageData& Stage = Pack.Stage(Index);
        int32 MovingHoles = 0;
        for (const FRicocheyGateData& Gate : Stage.Gates)
        {
            for (const FRicocheyHoleData& Hole : Gate.Holes)
            {
                if (!Hole.Mode.Equals(TEXT("fixed"), ESearchCase::IgnoreCase))
                {
                    ++MovingHoles;
                }
            }
        }
        int32 MovingObstacles = 0;
        for (const FRicocheyObstacleData& Obstacle : Stage.Obstacles)
        {
            if (!Obstacle.Mode.Equals(TEXT("fixed"), ESearchCase::IgnoreCase))
            {
                ++MovingObstacles;
            }
        }
        // Les seuils etaient RECOPIES ici : le test validait donc sa propre
        // copie, pas le code. On interroge desormais la table partagee.
        const int32 HoleBudget = RicocheyMovingHoleBudget(StageNumber);
        const int32 ObstacleBudget = RicocheyMovingObstacleBudget(StageNumber);
        TestTrue(
            *FString::Printf(TEXT("Stage %d respects the moving-hole budget (%d <= %d)"),
                StageNumber, MovingHoles, HoleBudget),
            MovingHoles <= HoleBudget);
        TestTrue(
            *FString::Printf(TEXT("Stage %d respects the moving-obstacle budget (%d <= %d)"),
                StageNumber, MovingObstacles, ObstacleBudget),
            MovingObstacles <= ObstacleBudget);
        if (StageNumber <= 9)
        {
            TestEqual(
                *FString::Printf(TEXT("Stage %d introduces no magnet yet"), StageNumber),
                Stage.Magnets.Num(), 0);
        }
        if (StageNumber <= 6)
        {
            // La montee visuelle bride l'agitation... sans jamais assombrir un
            // stage volontairement clair (le stage d'ouverture est en bright).
            TestFalse(
                *FString::Printf(TEXT("Stage %d is not strobing this early"), StageNumber),
                Stage.Theme.Light.Equals(TEXT("strobe"), ESearchCase::IgnoreCase));
        }
    }
    TestTrue(TEXT("The opening stage keeps its deliberate bright profile"),
        Pack.Stage(0).Theme.Light.Equals(TEXT("bright"), ESearchCase::IgnoreCase));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRicocheyGeneratedEpisodesPassabilityAuditTest,
    "Ricochey.Levels.GeneratedEpisodesPassabilityAudit",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheyGeneratedEpisodesPassabilityAuditTest::RunTest(const FString& Parameters)
{
    const FVector2D Worlds[] = {
        FVector2D(360.0f, 480.0f),
        FVector2D(390.0f, 260.0f),
        FVector2D(462.0f, 260.0f),
        FVector2D(624.0f, 260.0f),
    };
    for (int32 Episode = 2; Episode <= 3; ++Episode)
    {
        FRicocheyLevelPack Pack;
        if (!TestTrue(
                *FString::Printf(TEXT("Bundled Episode %d loads for passability audit"), Episode),
                Pack.LoadBundledEpisode(Episode)))
        {
            continue;
        }
        TestEqual(*FString::Printf(TEXT("Episode %d contains 50 stages"), Episode), Pack.Num(), 50);
        // Garde-fou anti-contamination : si le pack portait le titre de
        // l'Episode 1, les rustines « official mobile first » lui seraient
        // appliquees et teleporteraient ses obstacles.
        TestEqual(
            *FString::Printf(TEXT("Episode %d keeps its own title (Episode 1 corrections must not apply)"), Episode),
            Pack.Title,
            FString::Printf(TEXT("Ricochey Episode %d"), Episode));

        for (const FVector2D& World : Worlds)
        {
            for (int32 StageIndex = 0; StageIndex < Pack.Num(); ++StageIndex)
            {
                const FRicocheyPassabilityReport Report = FRicocheyLevelPack::AuditStagePassability(
                    Pack.Stage(StageIndex),
                    World);
                for (const FRicocheyPassabilityIssue& Issue : Report.Issues)
                {
                    if (Issue.bHardFailure)
                    {
                        AddError(FString::Printf(
                            TEXT("EP%d Stage %d / %.0fx%.0f / %s: %s (%.3fs)"),
                            Episode,
                            StageIndex + 1,
                            World.X * 2.0,
                            World.Y * 2.0,
                            *Issue.ItemId,
                            *Issue.Message,
                            Issue.SafeWindowSeconds));
                    }
                }
            }
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRicocheyOfficialPackPassabilityAuditTest,
    "Ricochey.Levels.OfficialPackPassabilityAudit",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheyOfficialPackPassabilityAuditTest::RunTest(const FString& Parameters)
{
    FRicocheyLevelPack Pack;
    if (!TestTrue(TEXT("Bundled Episode 1 loads for passability audit"), Pack.LoadBundledEpisodeOne()))
    {
        return false;
    }

    const FVector2D Worlds[] = {
        FVector2D(360.0f, 480.0f),
        FVector2D(390.0f, 260.0f),
        FVector2D(462.0f, 260.0f),
        FVector2D(624.0f, 260.0f),
    };
    for (const FVector2D& World : Worlds)
    {
        int32 AuditedGates = 0;
        int32 AuditedObstacles = 0;
        for (int32 StageIndex = 0; StageIndex < Pack.Num(); ++StageIndex)
        {
            const FRicocheyPassabilityReport Report = FRicocheyLevelPack::AuditStagePassability(
                Pack.Stage(StageIndex),
                World);
            AuditedGates += Report.AuditedGates;
            AuditedObstacles += Report.AuditedObstacles;
            for (const FRicocheyPassabilityIssue& Issue : Report.Issues)
            {
                if (Issue.bHardFailure)
                {
                    AddError(FString::Printf(
                        TEXT("Stage %d / %.0fx%.0f / %s: %s (%.3fs)"),
                        StageIndex + 1,
                        World.X * 2.0,
                        World.Y * 2.0,
                        *Issue.ItemId,
                        *Issue.Message,
                        Issue.SafeWindowSeconds));
                }
            }
        }
        TestEqual(TEXT("Every gate is audited in this orientation"), AuditedGates, 374);
        TestEqual(TEXT("Every obstacle is audited in this orientation"), AuditedObstacles, 325);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRicocheyOpeningGeometryTest,
    "Ricochey.Levels.OpeningGeometry",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheyOpeningGeometryTest::RunTest(const FString& Parameters)
{
    const TCHAR* Shapes[] = {TEXT("rect"), TEXT("round"), TEXT("triangle"), TEXT("losange")};
    for (const TCHAR* Shape : Shapes)
    {
        const FString ShapeName(Shape);
        FRicocheyHoleData Hole;
        Hole.Shape = ShapeName;
        Hole.Width = ShapeName == TEXT("triangle") || ShapeName == TEXT("losange") ? 448.0f : 420.0f;
        Hole.Height = ShapeName == TEXT("triangle") ? 438.0f : ShapeName == TEXT("losange") ? 420.0f : 390.0f;
        Hole.Rotation = 27.0f;
        TestTrue(*FString::Printf(TEXT("%s admits its safe pass center when rotated"), Shape),
            FRicocheyLevelPack::OpeningAdmits(Hole, FRicocheyLevelPack::OpeningPassCenter(Hole), PassageRadius));
        TestFalse(*FString::Printf(TEXT("%s rejects a point outside its bounds"), Shape),
            FRicocheyLevelPack::OpeningAdmits(Hole, FVector2D(900.0f, 900.0f), 40.0f));
    }

    FRicocheyHoleData Dynamic;
    Dynamic.Width = 400.0f;
    Dynamic.Height = 400.0f;
    Dynamic.Period = 4.0f;
    Dynamic.Phase = 0.0f;
    Dynamic.Axis = TEXT("x");

    Dynamic.Mode = TEXT("slider");
    Dynamic.Amplitude = 100.0f;
    TestTrue(TEXT("Slider follows the authored period and amplitude"),
        FMath::IsNearlyEqual(FRicocheyLevelPack::EffectiveOpening(Dynamic, 1.0f).X, 100.0f, 0.01f));
    Dynamic.Phase = PI * 0.5f;
    TestTrue(TEXT("Slider phase is an angular offset"),
        FMath::IsNearlyEqual(FRicocheyLevelPack::EffectiveOpening(Dynamic, 0.0f).X, 100.0f, 0.01f));
    Dynamic.Phase = -PI * 0.5f;
    TestTrue(TEXT("Slider accepts a negative angular phase"),
        FMath::IsNearlyEqual(FRicocheyLevelPack::EffectiveOpening(Dynamic, 0.0f).X, -100.0f, 0.01f));

    Dynamic.Mode = TEXT("elevator");
    Dynamic.Axis = TEXT("y");
    Dynamic.Phase = 0.0f;
    TestTrue(TEXT("Elevator closes its authored axis to eight percent"),
        FMath::IsNearlyEqual(FRicocheyLevelPack::EffectiveOpening(Dynamic, 3.0f).Height, 32.0f, 0.01f));

    Dynamic.Mode = TEXT("grow");
    TestTrue(TEXT("Grow reaches the Godot 38 percent minimum"),
        FMath::IsNearlyEqual(FRicocheyLevelPack::EffectiveOpening(Dynamic, 1.0f).Width, 152.0f, 0.01f));

    Dynamic.Mode = TEXT("porte");
    Dynamic.Axis = TEXT("x");
    Dynamic.OpenTime = 2.0f;
    Dynamic.CloseTime = 1.5f;
    Dynamic.TransitionTime = 0.5f;
    Dynamic.Phase = 0.0f;
    TestTrue(TEXT("Door is open immediately before its closing transition"),
        FMath::IsNearlyEqual(FRicocheyLevelPack::EffectiveOpening(Dynamic, 2.0f).Width, 400.0f, 0.01f));
    TestTrue(TEXT("Door reaches half width midway through closing"),
        FMath::IsNearlyEqual(FRicocheyLevelPack::EffectiveOpening(Dynamic, 2.25f).Width, 200.0f, 0.01f));
    TestTrue(TEXT("Door is closed at the closing boundary"),
        FMath::IsNearlyZero(FRicocheyLevelPack::EffectiveOpening(Dynamic, 2.5f).Width, 0.01f));
    TestTrue(TEXT("Door stays closed through its plateau boundary"),
        FMath::IsNearlyZero(FRicocheyLevelPack::EffectiveOpening(Dynamic, 4.0f).Width, 0.01f));
    TestTrue(TEXT("Door reaches half width midway through reopening"),
        FMath::IsNearlyEqual(FRicocheyLevelPack::EffectiveOpening(Dynamic, 4.25f).Width, 200.0f, 0.01f));
    TestTrue(TEXT("Door is fully open at the cycle boundary"),
        FMath::IsNearlyEqual(FRicocheyLevelPack::EffectiveOpening(Dynamic, 4.5f).Width, 400.0f, 0.01f));
    Dynamic.Phase = -0.25f;
    TestTrue(TEXT("Door phase is a time offset and wraps negative values"),
        FMath::IsNearlyEqual(FRicocheyLevelPack::EffectiveOpening(Dynamic, 0.0f).Width, 200.0f, 0.01f));
    return true;
}


// Forme de la rampe de difficulte (05/08). Le dosage s'arretait au stage 16 et
// passait a ILLIMITE : une marche d'escalier au stage 17, ou la mesure relevait
// justement un pic de morts. Ce test ne regarde pas le contenu d'un pack mais
// la FORME de la table elle-meme : elle doit monter, sans a-coup, jusqu'au bout.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRicocheyRampNoCliffTest,
    "Ricochey.Levels.RampHasNoCliff",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheyRampNoCliffTest::RunTest(const FString& Parameters)
{
    static_cast<void>(Parameters);
    for (int32 StageNumber = 2; StageNumber <= 50; ++StageNumber)
    {
        const int32 Holes = RicocheyMovingHoleBudget(StageNumber);
        const int32 PrevHoles = RicocheyMovingHoleBudget(StageNumber - 1);
        const int32 Obstacles = RicocheyMovingObstacleBudget(StageNumber);
        const int32 PrevObstacles = RicocheyMovingObstacleBudget(StageNumber - 1);

        TestTrue(*FString::Printf(TEXT("Stage %d : le budget de trous ne redescend pas"), StageNumber),
            Holes >= PrevHoles);
        TestTrue(*FString::Printf(TEXT("Stage %d : le budget d'obstacles ne redescend pas"), StageNumber),
            Obstacles >= PrevObstacles);

        // Pas de marche : tant que le budget est fini, il ne gagne qu'un cran.
        if (Holes != TNumericLimits<int32>::Max())
        {
            TestTrue(*FString::Printf(TEXT("Stage %d : +1 trou mobile au plus (%d -> %d)"),
                StageNumber, PrevHoles, Holes), Holes - PrevHoles <= 1);
        }
        if (Obstacles != TNumericLimits<int32>::Max())
        {
            TestTrue(*FString::Printf(TEXT("Stage %d : +1 obstacle mobile au plus (%d -> %d)"),
                StageNumber, PrevObstacles, Obstacles), Obstacles - PrevObstacles <= 1);
        }
    }

    // Le dosage doit couvrir la zone ou la mesure relevait les pics (17-29) ...
    TestTrue(TEXT("Les trous mobiles sont encore doses au stage 28"),
        RicocheyMovingHoleBudget(28) != TNumericLimits<int32>::Max());
    // ... puis SE RETIRER : la fin de jeu ne tuait deja personne, la brider
    // l'aurait rendue plus molle encore.
    TestEqual(TEXT("Le pack reprend la main sur la fin de jeu"),
        RicocheyMovingHoleBudget(35), TNumericLimits<int32>::Max());
    TestEqual(TEXT("Idem pour les obstacles de fin de jeu"),
        RicocheyMovingObstacleBudget(35), TNumericLimits<int32>::Max());
    return true;
}

#endif
