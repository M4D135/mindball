#if WITH_DEV_AUTOMATION_TESTS

// Powerups de phase 2 portes de l'oracle (game.gd:1591-1639) : colle armee
// puis capture collante avec relance, ralenti/accelere ponctuels, perce.
#include "Misc/AutomationTest.h"
#include "RicocheySimulation.h"

namespace
{
FRicocheySimulation MakePhase2Simulation(const int32 StageIndex)
{
    FRicocheySimulation Simulation;
    Simulation.Reset(TEXT("RICOCHEY-BASES"), ERicocheyRunMode::Episode1);
    Simulation.ResetStage(StageIndex, false);
    Simulation.SetWorldHalfExtents(FVector2D(564.0f, 260.0f));
    Simulation.ClearEvents();
    return Simulation;
}

FRicocheySimulation MakeWithPowerUp(const ERicocheyPowerUpKind Kind)
{
    FRicocheySimulation Simulation = MakePhase2Simulation(0);
    FRicocheySimPowerUp PowerUp;
    PowerUp.Kind = Kind;
    PowerUp.X = 0.0f;
    PowerUp.Y = 0.0f;
    PowerUp.Z = 0.0f; // deja atteint : Travel 0 >= Z
    Simulation.SetStagePayload({PowerUp}, {});
    return Simulation;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRicocheyGluePowerUpTest,
    "Ricochey.Phase2.Glue",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheyGluePowerUpTest::RunTest(const FString& Parameters)
{
    // Ramasser la colle arme une fenetre de 5 s (game.gd:1609-1611).
    FRicocheySimulation Glue = MakeWithPowerUp(ERicocheyPowerUpKind::Glue);
    Glue.StepFixed(FRicocheyInputFrame{});
    TestTrue(TEXT("Glue arms its 5-second window"), Glue.GetState().GlueArmTime > 4.9f);

    // La capture COLLE la balle au lieu de la renvoyer (game.gd:1677-1680).
    Glue.SetQaPaddleCollisionState(
        FVector2D::ZeroVector, FVector2D::ZeroVector, 0.5f, -1120.0f);
    Glue.StepFixed(FRicocheyInputFrame{});
    TestTrue(TEXT("The glued catch sticks the ball"), Glue.GetState().bBallStuck);
    TestEqual(TEXT("The glue window is consumed by the catch"),
        Glue.GetState().GlueArmTime, 0.0f);
    TestEqual(TEXT("A stuck ball has no depth velocity"),
        Glue.GetState().BallDepthVelocity, 0.0f);

    // Relance automatique apres 2 s de maintien (GLUE_HOLD_S, game.gd:31).
    const int32 HoldTicks = FMath::CeilToInt(2.1f / FRicocheySimulation::FixedDeltaSeconds);
    for (int32 Tick = 0; Tick < HoldTicks && Glue.GetState().bBallStuck; ++Tick)
    {
        Glue.StepFixed(FRicocheyInputFrame{});
    }
    TestFalse(TEXT("The stuck ball auto-releases after two seconds"),
        Glue.GetState().bBallStuck);
    TestTrue(TEXT("The released ball flies again"),
        Glue.GetState().BallDepthVelocity > 0.0f);

    // Relance manuelle : un APPUI d'avance (front montant) relache aussi.
    FRicocheySimulation Manual = MakeWithPowerUp(ERicocheyPowerUpKind::Glue);
    Manual.StepFixed(FRicocheyInputFrame{});
    Manual.SetQaPaddleCollisionState(
        FVector2D::ZeroVector, FVector2D::ZeroVector, 0.5f, -1120.0f);
    Manual.StepFixed(FRicocheyInputFrame{});
    TestTrue(TEXT("Manual scenario sticks the ball too"), Manual.GetState().bBallStuck);
    FRicocheyInputFrame Advance;
    Advance.bAdvance = true;
    Manual.StepFixed(Advance);
    TestFalse(TEXT("A fresh advance press launches the stuck ball"),
        Manual.GetState().bBallStuck);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRicocheySlowFastPowerUpTest,
    "Ricochey.Phase2.SlowFast",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheySlowFastPowerUpTest::RunTest(const FString& Parameters)
{
    // SLOW : x0.6 ponctuel et definitif sur les composantes (game.gd:1612-1617).
    FRicocheySimulation Slow = MakeWithPowerUp(ERicocheyPowerUpKind::Slow);
    const float DepthBefore = Slow.GetState().BallDepthVelocity;
    Slow.StepFixed(FRicocheyInputFrame{});
    TestEqual(TEXT("Slow multiplies the depth speed by 0.6"),
        Slow.GetState().BallDepthVelocity, DepthBefore * 0.6f, 1.0f);

    // FAST : x1.2 plafonne + timer purement cosmetique (game.gd:1631-1635).
    FRicocheySimulation Fast = MakeWithPowerUp(ERicocheyPowerUpKind::Fast);
    const float FastBefore = Fast.GetState().BallDepthVelocity;
    Fast.StepFixed(FRicocheyInputFrame{});
    TestTrue(TEXT("Fast accelerates the ball"),
        Fast.GetState().BallDepthVelocity > FastBefore * 1.05f);
    TestTrue(TEXT("Fast arms its cosmetic 4-second flag"),
        Fast.GetState().FastTime > 3.9f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRicocheyPiercePowerUpTest,
    "Ricochey.Phase2.Pierce",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheyPiercePowerUpTest::RunTest(const FString& Parameters)
{
    // PERCE : 7 s pendant lesquelles le pawn detruit les obstacles non-boss
    // (game.gd:1508-1510, resolution cote pawn) ; ici on verifie l'armement
    // et la decroissance deterministe du timer.
    FRicocheySimulation Pierce = MakeWithPowerUp(ERicocheyPowerUpKind::Pierce);
    Pierce.StepFixed(FRicocheyInputFrame{});
    TestTrue(TEXT("Pierce arms its 7-second window"),
        Pierce.GetState().PierceTime > 6.9f);
    const int32 OneSecond = FMath::CeilToInt(1.0f / FRicocheySimulation::FixedDeltaSeconds);
    for (int32 Tick = 0; Tick < OneSecond; ++Tick)
    {
        Pierce.StepFixed(FRicocheyInputFrame{});
    }
    TestTrue(TEXT("Pierce ticks down deterministically"),
        Pierce.GetState().PierceTime < 6.1f && Pierce.GetState().PierceTime > 5.8f);
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
