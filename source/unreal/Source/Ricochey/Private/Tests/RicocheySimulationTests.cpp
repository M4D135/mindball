#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "RicocheySimulation.h"

namespace
{
uint64 RunDeterministicScenario(const FString& Seed, const bool bAlterInput)
{
    FRicocheySimulation Simulation;
    Simulation.Reset(Seed, ERicocheyRunMode::Infinite);
    for (int32 Tick = 0; Tick < 1800; ++Tick)
    {
        FRicocheyInputFrame Input;
        Input.PaddleX = FMath::Sin(static_cast<float>(Tick) * 0.017f);
        Input.PaddleY = FMath::Cos(static_cast<float>(Tick) * 0.011f) * 0.75f;
        Input.bAdvance = Tick >= 120;
        Input.bBoost = Tick >= 900 && Tick < (bAlterInput ? 1410 : 1400);
        Simulation.StepFixed(Input);
    }
    return Simulation.Fingerprint();
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRicocheySimulationDeterminismTest,
    "Ricochey.Simulation.Determinism",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheySimulationDeterminismTest::RunTest(const FString& Parameters)
{
    const uint64 First = RunDeterministicScenario(TEXT("RICOCHEY-DETERMINISM"), false);
    const uint64 Replay = RunDeterministicScenario(TEXT("RICOCHEY-DETERMINISM"), false);
    const uint64 ChangedInput = RunDeterministicScenario(TEXT("RICOCHEY-DETERMINISM"), true);
    const uint64 ChangedSeed = RunDeterministicScenario(TEXT("RICOCHEY-OTHER-SEED"), false);

    TestEqual(TEXT("Identical seed and inputs produce an identical fingerprint"), Replay, First);
    TestNotEqual(TEXT("A gameplay input change changes the replay fingerprint"), ChangedInput, First);
    TestNotEqual(TEXT("A seed change changes the replay fingerprint"), ChangedSeed, First);

    FRicocheySimulation Cool;
    Cool.SetDifficulty(0);
    Cool.Reset(TEXT("RICOCHEY-DIFFICULTY"), ERicocheyRunMode::Episode1);
    Cool.ResetStage(0, false);
    FRicocheySimulation Normal;
    Normal.SetDifficulty(1);
    Normal.Reset(TEXT("RICOCHEY-DIFFICULTY"), ERicocheyRunMode::Episode1);
    Normal.ResetStage(0, false);
    FRicocheySimulation Hard;
    Hard.SetDifficulty(2);
    Hard.Reset(TEXT("RICOCHEY-DIFFICULTY"), ERicocheyRunMode::Episode1);
    Hard.ResetStage(0, false);
    TestTrue(TEXT("Cool grants more stage time than Normal"), Cool.GetState().StageTime > Normal.GetState().StageTime);
    TestTrue(TEXT("Hard grants less stage time than Normal"), Hard.GetState().StageTime < Normal.GetState().StageTime);
    TestNotEqual(TEXT("Difficulty is part of the deterministic replay fingerprint"), Cool.Fingerprint(), Hard.Fingerprint());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRicocheySimulationGateReflectionTest,
    "Ricochey.Simulation.GateReflection",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheySimulationGateReflectionTest::RunTest(const FString& Parameters)
{
    FRicocheySimulation Simulation;
    Simulation.Reset(TEXT("RICOCHEY-GATE-REFLECTION"), ERicocheyRunMode::Episode1);
    Simulation.SetQaState(1000.0, 500.0f, 0, 60.0f);

    Simulation.ResolveGateLongitudinalHit(1300.0, false);
    TestEqual(
        TEXT("A front-face hit places the ball centre immediately before the slab"),
        Simulation.GetState().BallDepth,
        300.0f);
    TestTrue(
        TEXT("A front-face hit reflects the longitudinal velocity backwards"),
        Simulation.GetState().BallDepthVelocity <= -1120.0f);

    const double BeforeReverseStep =
        Simulation.GetState().Travel + Simulation.GetState().BallDepth;
    Simulation.StepFixed(FRicocheyInputFrame{});
    const double AfterReverseStep =
        Simulation.GetState().Travel + Simulation.GetState().BallDepth;
    TestTrue(
        TEXT("The reflected ball moves away from the gate on the following fixed tick"),
        AfterReverseStep < BeforeReverseStep);

    Simulation.ResolveGateLongitudinalHit(1420.0, true);
    TestEqual(
        TEXT("A back-face hit preserves the requested absolute contact position"),
        static_cast<double>(Simulation.GetState().Travel + Simulation.GetState().BallDepth),
        1420.0,
        0.01);
    TestTrue(
        TEXT("A back-face hit reflects the longitudinal velocity forwards"),
        Simulation.GetState().BallDepthVelocity >= 1120.0f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRicocheySimulationObstacleReflectionTest,
    "Ricochey.Simulation.ObstacleReflection",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheySimulationObstacleReflectionTest::RunTest(const FString& Parameters)
{
    // REGRESSION David 18/07 : « quand la balle rebondit sur un obstacle et
    // qu'on avance, ca met un p'tit coup de ralenti comme si la balle tapait la
    // raquette ». Cause : le rebond FORCAIT |vz| >= 1120 (plancher absent de
    // l'oracle), donc un obstacle relancait la balle comme une prise de
    // raquette. L'oracle (_rebound_from_plane + _prox_return, game.gd:1564/320)
    // CONSERVE la vitesse et n'accelere que par proximite du plan.
    FRicocheySimulation Simulation;
    Simulation.Reset(TEXT("RICOCHEY-OBSTACLE-REFLECTION"), ERicocheyRunMode::Episode1);

    // --- 1) Plan LOIN devant : la vitesse doit etre CONSERVEE telle quelle.
    Simulation.SetQaState(900.0, 500.0f, 100, 60.0f);
    Simulation.SetQaPaddleCollisionState(
        FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), 500.0f, 700.0f);
    const int32 LivesBefore = Simulation.GetState().Lives;
    const int32 BouncesBefore = Simulation.GetState().Bounces;
    Simulation.ResolveObstacleLongitudinalHit(2500.0, false, false);
    const float FarSpeed = FMath::Abs(Simulation.GetState().BallDepthVelocity);
    TestTrue(TEXT("A solid obstacle reflects the ball back towards the player"),
        Simulation.GetState().BallDepthVelocity < 0.0f);
    // LE test du correctif : plus aucun plancher artificiel a 1120.
    TestTrue(TEXT("A far obstacle bounce preserves the ball speed (no 1120 floor)"),
        FMath::IsNearlyEqual(FarSpeed, 700.0f, 1.0f));
    TestEqual(TEXT("An obstacle ricochet never consumes a life"), Simulation.GetState().Lives, LivesBefore);
    TestEqual(TEXT("An obstacle ricochet is counted as a bounce"),
        Simulation.GetState().Bounces, BouncesBefore + 1);

    // --- 2) Plan PROCHE du joueur : retour de proximite de l'oracle.
    Simulation.SetQaState(900.0, 500.0f, 100, 60.0f);
    Simulation.SetQaPaddleCollisionState(
        FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), 500.0f, 700.0f);
    Simulation.ResolveObstacleLongitudinalHit(1200.0, false, false);
    const float NearSpeed = FMath::Abs(Simulation.GetState().BallDepthVelocity);
    TestTrue(TEXT("A close obstacle bounce speeds the return up (proximity return)"),
        NearSpeed > FarSpeed + 1.0f);
    TestTrue(TEXT("The proximity return never exceeds the stage speed cap"),
        NearSpeed <= 1300.0f + KINDA_SMALL_NUMBER);

    // --- 3) Le combo N'EST PLUS casse par un obstacle (fidelite oracle).
    Simulation.SetQaState(900.0, 500.0f, 100, 60.0f);
    Simulation.SetQaPaddleCollisionState(
        FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), 500.0f, 700.0f);
    Simulation.SetQaCombo(7);
    Simulation.ResolveObstacleLongitudinalHit(2500.0, false, false);
    TestEqual(TEXT("An obstacle bounce keeps the combo (only a miss breaks it)"),
        Simulation.GetState().Combo, 7);

    // --- 4) Bumper : boost dedie, toujours plus rapide hors saturation.
    Simulation.SetQaState(900.0, 500.0f, 100, 60.0f);
    Simulation.SetQaPaddleCollisionState(
        FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), 500.0f, 700.0f);
    const int32 ScoreBeforeBumper = Simulation.GetState().Score;
    Simulation.ResolveObstacleLongitudinalHit(1350.0, true, true);
    TestTrue(TEXT("A bumper sends the ball forwards faster than it arrived"),
        Simulation.GetState().BallDepthVelocity > 700.0f);
    TestEqual(TEXT("A bumper awards its direct-hit bonus"),
        Simulation.GetState().Score, ScoreBeforeBumper + 50);
    TestEqual(TEXT("A bumper also preserves lives"), Simulation.GetState().Lives, LivesBefore);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRicocheySimulationPaddleCollisionTest,
    "Ricochey.Simulation.PaddleCatchAndMiss",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheySimulationPaddleCollisionTest::RunTest(const FString& Parameters)
{
    FRicocheySimulation Simulation;
    Simulation.Reset(TEXT("RICOCHEY-PADDLE-COLLISION"), ERicocheyRunMode::Episode1);
    Simulation.ResetStage(0, false);
    Simulation.SetWorldHalfExtents(FVector2D(564.0f, 260.0f));

    TestEqual(TEXT("Normal stage-one paddle keeps the original 105 cm half-size"),
        Simulation.GetEffectivePaddleHalf(FVector2D(564.0f, 260.0f)), 105.0f);

    Simulation.SetQaPaddleCollisionState(
        FVector2D::ZeroVector, FVector2D::ZeroVector, 0.5f, -1120.0f);
    const int32 LivesBeforeCatch = Simulation.GetState().Lives;
    Simulation.StepFixed(FRicocheyInputFrame{});
    TestEqual(TEXT("A covered ball preserves the player's life"),
        Simulation.GetState().Lives, LivesBeforeCatch);
    TestTrue(TEXT("A covered ball is sent back into the corridor"),
        Simulation.GetState().BallDepthVelocity > 0.0f && Simulation.GetState().BallDepth > 0.0f);
    TestEqual(TEXT("A paddle catch counts as one rebound"), Simulation.GetState().Bounces, 1);
    TestEqual(TEXT("A paddle catch starts the combo"), Simulation.GetState().Combo, 1);

    Simulation.SetQaPaddleCollisionState(
        FVector2D(0.90f, 0.70f), FVector2D(-1.0f, -1.0f), 0.5f, -1120.0f);
    const int32 LivesBeforeMiss = Simulation.GetState().Lives;
    Simulation.StepFixed(FRicocheyInputFrame{});
    TestEqual(TEXT("A real paddle miss consumes one life"),
        Simulation.GetState().Lives, LivesBeforeMiss - 1);
    TestEqual(TEXT("A miss resets the combo"), Simulation.GetState().Combo, 0);
    TestTrue(TEXT("A miss resets the ball on the player plane"),
        Simulation.GetState().BallDepth > 0.0f && Simulation.GetState().BallDepthVelocity > 0.0f);

    Simulation.SetQaPaddleCollisionState(
        FVector2D(0.90f, 0.70f), FVector2D(-1.0f, -1.0f), 0.5f, -1120.0f);
    const int32 LivesBeforeGodMiss = Simulation.GetState().Lives;
    FRicocheyInputFrame GodModeInput;
    GodModeInput.bGodMode = true;
    Simulation.StepFixed(GodModeInput);
    TestEqual(TEXT("Admin god mode preserves lives after a paddle miss"),
        Simulation.GetState().Lives, LivesBeforeGodMiss);

    FRicocheyInputFrame AbsoluteAim;
    AbsoluteAim.PaddleX = 0.72f;
    AbsoluteAim.PaddleY = -0.61f;
    AbsoluteAim.bPaddleAbsolute = true;
    Simulation.StepFixed(AbsoluteAim);
    TestEqual(TEXT("Touch/mouse X is an absolute paddle target"),
        Simulation.GetState().Paddle.X, 0.72, 0.0001);
    TestEqual(TEXT("Touch/mouse Y is an absolute paddle target"),
        Simulation.GetState().Paddle.Y, -0.61, 0.0001);
    return true;
}


// Parite oracle de la courbe de lancement (ajoute le 05/08 apres une campagne
// de mesure de 18 parcours). Le portage avait PERDU le facteur d'escalade par
// decennie de game.gd:562 : la vitesse de lancement restait donc figee du stage
// 28 au stage 50 — mesure a l'appui, le bot n'y mourait plus JAMAIS. Aucun test
// ne couvrait ce terme ; on le verrouille ici stage par stage.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRicocheyLaunchDecadeScaleTest,
    "Ricochey.Feel.LaunchDecadeScaleParity",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheyLaunchDecadeScaleTest::RunTest(const FString& Parameters)
{
    FRicocheySimulation Simulation;
    for (int32 Stage = 1; Stage <= 50; ++Stage)
    {
        // Transcription litterale de _launch_speed (game.gd:551-562).
        float Base;
        if (Stage <= 3)        { Base = 1120.0f + (Stage - 1) * 40.0f; }
        else if (Stage <= 8)   { Base = 1240.0f + (Stage - 3) * 40.0f; }
        else                   { Base = FMath::Min(1900.0f, 1500.0f + (Stage - 8) * 20.0f); }
        const float Expected = FMath::Min(
            Simulation.BallSpeedCap(Stage - 1),
            Base * (1.0f + 0.01f * FMath::FloorToInt(Stage / 10.0f)));
        TestEqual(FString::Printf(TEXT("Vitesse de lancement du stage %d conforme a l'oracle"), Stage),
            Simulation.LaunchSpeed(Stage - 1), Expected, 0.01f);
    }
    // La propriete que le bug avait detruite : la fin de jeu doit encore monter.
    TestTrue(TEXT("Le stage 50 se lance plus vite que le stage 30"),
        Simulation.LaunchSpeed(49) > Simulation.LaunchSpeed(29));
    return true;
}

#endif
