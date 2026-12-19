#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "RicocheyAutoPilotBrain.h"
#include "RicocheyLevelData.h"
#include "RicocheyOriginalArtSpec.h"

// Cerveau du bot honnete de QA : filet de securite autour de la balle predite,
// visee des trous decentres (y compris mobiles, evalues a l'instant d'arrivee),
// throttle devant un mur non franchi, determinisme et bornes de sortie.

namespace
{
constexpr float WorldHalfX = 564.0f;
constexpr float WorldHalfY = 260.0f;
constexpr float TestBallRadius = FRicocheyOriginalArtSpec::BallGameplayRadius;
constexpr float TestPaddleHalf = FRicocheyOriginalArtSpec::PaddleHalfExtent;
// Geometrie partagee avec le cerveau (difficulte normale, stage 0, bonus x1).
constexpr float LandScaleX = WorldHalfX - TestBallRadius;   // 524
constexpr float LandScaleY = WorldHalfY - TestBallRadius;   // 220
constexpr float PaddleLimX = WorldHalfX - TestPaddleHalf;   // 459
constexpr float PaddleLimY = WorldHalfY - TestPaddleHalf;   // 155
constexpr float CatchNet = 0.62f * (TestPaddleHalf - TestBallRadius); // 40.3

FRicocheySimulationState MakeState()
{
    FRicocheySimulationState State;
    State.Tick = 100; // pair, et loin du mur : l'anti-blocage reste inactif
    State.Travel = 1000.0;
    State.Speed = 0.0f;
    State.Stage = 0;
    State.PaddleBonusScale = 1.0f;
    State.Ball = FVector2D::ZeroVector;
    State.BallVelocity = FVector2D::ZeroVector;
    State.BallDepth = 300.0f;
    State.BallDepthVelocity = 1120.0f;
    return State;
}

FRicocheyHoleData MakeHole(const float X, const float Y)
{
    FRicocheyHoleData Hole;
    Hole.Mode = TEXT("fixed");
    Hole.X = X;
    Hole.Y = Y;
    return Hole;
}

FRicocheyStageData MakeStageWithHole(const float GateZ, const FRicocheyHoleData& Hole)
{
    FRicocheyStageData Stage;
    FRicocheyGateData Gate;
    Gate.Z = GateZ;
    Gate.Holes.Add(Hole);
    Stage.Gates.Add(Gate);
    return Stage;
}

FRicocheyBrainInput Compute(
    const FRicocheySimulationState& State,
    const FRicocheyStageData& Stage,
    const FVector2D& WorldHalf = FVector2D(WorldHalfX, WorldHalfY))
{
    return FRicocheyAutoPilotBrain::ComputeInput(
        State, Stage, WorldHalf, State.Paddle, 1.0f / 120.0f);
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRicocheyBotCatchSafetyNetTest,
    "Ricochey.Bot.CatchSafetyNet",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheyBotCatchSafetyNetTest::RunTest(const FString& Parameters)
{
    // Balle qui revient, decentree, trou tres a l'oppose : la cible vise le
    // trou MAIS l'ecart avec la balle predite reste dans le filet -> prise
    // garantie meme en visant.
    FRicocheySimulationState State = MakeState();
    State.Ball = FVector2D(0.5f, 0.3f);
    State.BallVelocity = FVector2D::ZeroVector; // chute predite = position exacte
    State.BallDepth = 200.0f;
    State.BallDepthVelocity = -1120.0f;
    const FRicocheyStageData Stage = MakeStageWithHole(5000.0f, MakeHole(-400.0f, 0.0f));

    const FRicocheyBrainInput Input = Compute(State, Stage);
    const float LandingWorldX = 0.5f * LandScaleX; // 262
    const float LandingWorldY = 0.3f * LandScaleY; // 66
    const float TargetWorldX = Input.PaddleX * PaddleLimX;
    const float TargetWorldY = Input.PaddleY * PaddleLimY;

    TestTrue(TEXT("L'ecart X cible<->balle predite reste dans le filet"),
        FMath::Abs(TargetWorldX - LandingWorldX) <= CatchNet + 0.5f);
    TestTrue(TEXT("L'ecart Y cible<->balle predite reste dans le filet"),
        FMath::Abs(TargetWorldY - LandingWorldY) <= CatchNet + 0.5f);
    // Trou a -X : la raquette se decale a +X (offset OPPOSE) pour pousser le
    // renvoi vers le trou, sans jamais lacher le filet.
    TestTrue(TEXT("La raquette se place a l'oppose du trou pour orienter le renvoi"),
        TargetWorldX > LandingWorldX + 5.0f);
    TestTrue(TEXT("Sortie X bornee"), Input.PaddleX >= -1.0f && Input.PaddleX <= 1.0f);
    TestTrue(TEXT("Sortie Y bornee"), Input.PaddleY >= -1.0f && Input.PaddleY <= 1.0f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRicocheyBotAimsAtOffsetHoleTest,
    "Ricochey.Bot.AimsAtOffsetHole",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheyBotAimsAtOffsetHoleTest::RunTest(const FString& Parameters)
{
    // Balle centree qui part vers le mur : la cible raquette se decale du cote
    // OPPOSE au trou (le renvoi de StepFixed part du cote balle - raquette).
    FRicocheySimulationState State = MakeState();
    State.Tick = 0;
    State.BallDepthVelocity = 1120.0f; // balle en depart

    const FRicocheyBrainInput Right =
        Compute(State, MakeStageWithHole(3000.0f, MakeHole(300.0f, 0.0f)));
    TestTrue(TEXT("Trou a +X : cible raquette decalee a -X"), Right.PaddleX < -0.04f);
    TestTrue(TEXT("Trou centre en Y : pas de derive Y"), FMath::Abs(Right.PaddleY) < 0.05f);

    const FRicocheyBrainInput Left =
        Compute(State, MakeStageWithHole(3000.0f, MakeHole(-300.0f, 0.0f)));
    TestTrue(TEXT("Trou a -X : cible raquette decalee a +X"), Left.PaddleX > 0.04f);
    TestTrue(TEXT("Visee symetrique gauche/droite"),
        FMath::Abs(Left.PaddleX + Right.PaddleX) < 1.0e-3f);

    // Trou centre fixe : aucune raison de se decaler.
    const FRicocheyBrainInput Centered =
        Compute(State, MakeStageWithHole(3000.0f, MakeHole(0.0f, 0.0f)));
    TestTrue(TEXT("Trou centre : cible centree"), FMath::Abs(Centered.PaddleX) < 0.001f);

    // OUVERTURE MOBILE (slider) : centre a t=0, deportee a +X a l'instant
    // d'arrivee (periode calee pour que sin = 1 a arrival = 2000/1120 s).
    // Sans anticipation temporelle la cible resterait centree.
    FRicocheyHoleData Slider = MakeHole(0.0f, 0.0f);
    Slider.Mode = TEXT("slider");
    Slider.Axis = TEXT("x");
    Slider.Amplitude = 300.0f;
    Slider.Period = 4.0f * 2000.0f / 1120.0f; // arrivee au quart de periode
    Slider.Phase = 0.0f;
    const FRicocheyBrainInput Moving = Compute(State, MakeStageWithHole(3000.0f, Slider));
    TestTrue(TEXT("Slider anticipe : le trou SERA a +X, cible decalee a -X"),
        Moving.PaddleX < -0.04f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRicocheyBotThrottleBeforeWallTest,
    "Ricochey.Bot.ThrottleBeforeWall",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheyBotThrottleBeforeWallTest::RunTest(const FString& Parameters)
{
    // Mur non franchi a 500 devant le joueur + balle qui revient : on n'avance
    // plus (regle decisive du bot Godot). A 3000, ou balle en depart : on avance.
    FRicocheySimulationState State = MakeState();
    State.Ball = FVector2D(0.1f, -0.1f);
    State.BallVelocity = FVector2D(0.2f, 0.1f);
    State.BallDepth = 200.0f;
    State.BallDepthVelocity = -1120.0f;

    const FRicocheyBrainInput NearWall =
        Compute(State, MakeStageWithHole(1500.0f, MakeHole(0.0f, 0.0f)));
    TestFalse(TEXT("Mur a 500 + balle qui revient : throttle"), NearWall.bAdvance);

    const FRicocheyBrainInput FarWall =
        Compute(State, MakeStageWithHole(4000.0f, MakeHole(0.0f, 0.0f)));
    TestTrue(TEXT("Mur a 3000 : on avance"), FarWall.bAdvance);

    // REGLE CHANGEE le 17/07 (correctif du verrou de nez). Avant, la jambe
    // ALLER avancait meme collee au mur ; c'est CE comportement qui tuait le
    // bot : il rampait jusqu'a 41 unites de la porte, ou la balle n'a plus que
    // 0,02 s de vol lateral (~17 unites d'autorite pour un trou a ~250), puis
    // la jambe RETOUR figeait Speed=0 -> Travel gele -> WallDistance gele sous
    // le seuil -> verrou definitif (Travel ne peut QUE croitre : aucun recul
    // possible). Mesure : 8 morts au chrono sur l'Episode 2.
    // Desormais UNE seule regle sur les deux jambes : on ne met jamais le nez
    // a moins de ThrottleWallDistance d'une porte non franchie — c'est la
    // balle (profondeur jusqu'a 3400) qui va chercher le trou, pas le nez.
    State.BallDepthVelocity = 1120.0f;
    const FRicocheyBrainInput Outgoing =
        Compute(State, MakeStageWithHole(1500.0f, MakeHole(0.0f, 0.0f)));
    TestFalse(
        TEXT("Balle en depart pres du mur : on garde le recul (pas de nez colle)"),
        Outgoing.bAdvance);

    const FRicocheyBrainInput OutgoingFar =
        Compute(State, MakeStageWithHole(4000.0f, MakeHole(0.0f, 0.0f)));
    TestTrue(TEXT("Balle en depart, mur loin : on avance"), OutgoingFar.bAdvance);

    // Le failsafe chrono doit etre un VRAI override : il etait teste APRES le
    // throttle, donc inatteignable dans le seul cas ou il sert.
    FRicocheySimulationState Crunch = State;
    Crunch.BallDepthVelocity = -1120.0f; // jambe retour, sous le seuil
    Crunch.StageTime = 0.5f;             // presque plus de temps
    const FRicocheyBrainInput CrunchIn =
        Compute(Crunch, MakeStageWithHole(1500.0f, MakeHole(0.0f, 0.0f)));
    TestTrue(
        TEXT("Crunch chrono : on pousse malgre le throttle (jamais mourir en roue libre)"),
        CrunchIn.bAdvance);

    TestFalse(TEXT("Jamais de boost (QA honnete)"), NearWall.bBoost);
    TestFalse(TEXT("Jamais de boost, meme loin du mur"), FarWall.bBoost);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRicocheyBotDeterministicTest,
    "Ricochey.Bot.Deterministic",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheyBotDeterministicTest::RunTest(const FString& Parameters)
{
    // Memes entrees -> memes sorties, au bit pres : aucun random, tout derive
    // du Tick et des donnees (aimant + trou mobile actives pour couvrir la
    // prediction de chute et l'anticipation temporelle).
    FRicocheyHoleData Slider = MakeHole(0.0f, 40.0f);
    Slider.Mode = TEXT("slider");
    Slider.Axis = TEXT("x");
    Slider.Amplitude = 200.0f;
    Slider.Period = 3.3f;
    Slider.Phase = 0.7f;
    FRicocheyStageData Stage = MakeStageWithHole(4000.0f, Slider);
    FRicocheyMagnetData Magnet;
    Magnet.Z = 2500.0f;
    Magnet.X = 100.0f;
    Magnet.Y = -50.0f;
    Magnet.Reach = 400.0f;
    Magnet.Strength = 900.0f;
    Stage.Magnets.Add(Magnet);

    FRicocheySimulationState State = MakeState();
    State.Tick = 12345; // impair : couvre aussi la branche anti-blocage paire/impaire
    State.Travel = 2222.0;
    State.Speed = 250.0f;
    State.Stage = 3;
    State.PaddleBonusScale = 1.3f;
    State.Ball = FVector2D(0.123f, -0.456f);
    State.BallVelocity = FVector2D(0.31f, -0.22f);
    State.BallDepth = 700.0f;
    State.BallDepthVelocity = -1400.0f;

    const FRicocheyBrainInput First = Compute(State, Stage);
    const FRicocheyBrainInput Second = Compute(State, Stage);
    TestTrue(TEXT("PaddleX identique au bit pres"), First.PaddleX == Second.PaddleX);
    TestTrue(TEXT("PaddleY identique au bit pres"), First.PaddleY == Second.PaddleY);
    TestTrue(TEXT("bAdvance identique"), First.bAdvance == Second.bAdvance);
    TestTrue(TEXT("bBoost identique"), First.bBoost == Second.bBoost);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRicocheyBotOutputBoundedTest,
    "Ricochey.Bot.OutputBounded",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheyBotOutputBoundedTest::RunTest(const FString& Parameters)
{
    // Entrees extremes (positions hors cadre, vitesses folles, monde minuscule,
    // aimant surpuissant, stage vide) : la sortie reste finie et dans [-1,1].
    FRicocheyStageData CrazyStage = MakeStageWithHole(300.0f, MakeHole(4000.0f, -4000.0f));
    FRicocheyGateData FarGate;
    FarGate.Z = 10000000.0f;
    FarGate.Holes.Add(MakeHole(-4000.0f, 4000.0f));
    CrazyStage.Gates.Add(FarGate);
    FRicocheyMagnetData Monster;
    Monster.Z = 800.0f;
    Monster.X = 50.0f;
    Monster.Y = 50.0f;
    Monster.Reach = 5000.0f;
    Monster.Strength = 1000000.0f;
    CrazyStage.Magnets.Add(Monster);
    const FRicocheyStageData EmptyStage;

    struct FBoundsCase
    {
        FVector2D Ball;
        FVector2D Velocity;
        float Depth;
        float DepthVelocity;
        float Speed;
        double Travel;
        FVector2D World;
        const FRicocheyStageData* Stage;
    };
    const FBoundsCase Cases[] = {
        { FVector2D(10.0f, 10.0f), FVector2D(100.0f, 100.0f),
            3400.0f, -100000.0f, 100000.0f, 0.0, FVector2D(WorldHalfX, WorldHalfY), &CrazyStage },
        { FVector2D(-10.0f, -10.0f), FVector2D(-100.0f, -100.0f),
            0.0f, 100000.0f, 0.0f, 1000000.0, FVector2D(WorldHalfX, WorldHalfY), &CrazyStage },
        { FVector2D(0.9f, -0.7f), FVector2D::ZeroVector,
            50.0f, -0.001f, 0.0f, 100.0, FVector2D(50.0f, 50.0f), &CrazyStage },
        { FVector2D::ZeroVector, FVector2D(0.72f, 0.62f),
            1200.0f, -2950.0f, 1400.0f, 500.0, FVector2D(WorldHalfX, WorldHalfY), &CrazyStage },
        { FVector2D(10.0f, -10.0f), FVector2D(100.0f, -100.0f),
            3400.0f, -100000.0f, 0.0f, 0.0, FVector2D(WorldHalfX, WorldHalfY), &EmptyStage },
    };

    int32 CaseIndex = 0;
    for (const FBoundsCase& Case : Cases)
    {
        FRicocheySimulationState State = MakeState();
        State.Tick = 7 + CaseIndex; // alterne pair/impair (branche anti-blocage)
        State.Ball = Case.Ball;
        State.BallVelocity = Case.Velocity;
        State.BallDepth = Case.Depth;
        State.BallDepthVelocity = Case.DepthVelocity;
        State.Speed = Case.Speed;
        State.Travel = Case.Travel;

        const FRicocheyBrainInput Input = Compute(State, *Case.Stage, Case.World);
        TestTrue(FString::Printf(TEXT("Cas %d : PaddleX fini"), CaseIndex),
            FMath::IsFinite(Input.PaddleX));
        TestTrue(FString::Printf(TEXT("Cas %d : PaddleY fini"), CaseIndex),
            FMath::IsFinite(Input.PaddleY));
        TestTrue(FString::Printf(TEXT("Cas %d : PaddleX dans [-1,1]"), CaseIndex),
            Input.PaddleX >= -1.0f && Input.PaddleX <= 1.0f);
        TestTrue(FString::Printf(TEXT("Cas %d : PaddleY dans [-1,1]"), CaseIndex),
            Input.PaddleY >= -1.0f && Input.PaddleY <= 1.0f);
        TestFalse(FString::Printf(TEXT("Cas %d : jamais de boost"), CaseIndex), Input.bBoost);
        ++CaseIndex;
    }
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
