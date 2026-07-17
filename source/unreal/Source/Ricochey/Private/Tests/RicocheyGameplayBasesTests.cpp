#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "RicocheySimulation.h"

// Bases portees de l'oracle Godot (vague 1) : timer avec grace, victoire,
// bareme de score, bonus ramassables, bouclier et aimants.

namespace
{
FRicocheySimulation MakeSimulation(const int32 StageIndex)
{
    FRicocheySimulation Simulation;
    Simulation.Reset(TEXT("RICOCHEY-BASES"), ERicocheyRunMode::Episode1);
    Simulation.ResetStage(StageIndex, false);
    Simulation.SetWorldHalfExtents(FVector2D(564.0f, 260.0f));
    Simulation.ClearEvents();
    return Simulation;
}

// Force le timer au bord de l'expiration puis avance d'un tick.
void TriggerTimeout(FRicocheySimulation& Simulation)
{
    Simulation.SetQaState(
        Simulation.GetState().Travel,
        Simulation.GetState().BallDepth,
        Simulation.GetState().Score,
        0.001f);
    Simulation.StepFixed(FRicocheyInputFrame{});
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRicocheyTimeoutGraceTest,
    "Ricochey.Bases.TimeoutGrace",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheyTimeoutGraceTest::RunTest(const FString& Parameters)
{
    // Stages 1-2 : deux timeouts gratuits, le troisieme coute une vie.
    FRicocheySimulation Early = MakeSimulation(0);
    TriggerTimeout(Early);
    TestEqual(TEXT("First stage-1 timeout is free"), Early.GetState().Lives, 5);
    TestTrue(TEXT("The timer restarts on a full budget after a timeout"),
        Early.GetState().StageTime > 100.0f);
    TriggerTimeout(Early);
    TestEqual(TEXT("Second stage-1 timeout is still free"), Early.GetState().Lives, 5);
    TriggerTimeout(Early);
    TestEqual(TEXT("Third timeout costs a life even on stage 1"), Early.GetState().Lives, 4);

    // Stage 3 (index 2) : plus de grace, le premier timeout tue.
    FRicocheySimulation Late = MakeSimulation(2);
    TriggerTimeout(Late);
    TestEqual(TEXT("A stage-3 timeout immediately costs a life"), Late.GetState().Lives, 4);

    // God mode : le temps repart mais aucune vie ne tombe.
    FRicocheySimulation God = MakeSimulation(2);
    God.SetQaState(0.0, 100.0f, 0, 0.001f);
    FRicocheyInputFrame GodInput;
    GodInput.bGodMode = true;
    God.StepFixed(GodInput);
    TestEqual(TEXT("God mode ignores timeout deaths"), God.GetState().Lives, 5);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRicocheyStageAdvanceScoringTest,
    "Ricochey.Bases.StageAdvanceScoring",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheyStageAdvanceScoringTest::RunTest(const FString& Parameters)
{
    // Bonus de temps : 100 points par seconde entiere restante, report de
    // 35 % plafonne a 12 s (game.gd:743-747).
    FRicocheySimulation Simulation = MakeSimulation(0);
    Simulation.SetQaState(0.0, 100.0f, 1000, 50.7f);
    Simulation.AdvanceToStage(1);
    TestEqual(TEXT("Remaining seconds pay 100 points each"),
        Simulation.GetState().Score, 1000 + 50 * 100);
    TestEqual(TEXT("The carryover is capped at 12 seconds"),
        Simulation.GetState().StageTime, 135.0f + 12.0f, 0.01f);
    TestEqual(TEXT("The stage index advanced"), Simulation.GetState().Stage, 1);

    // Recovery de chapitre : terminer le stage 4 recharge vers 5 vies (+2
    // dans les 10 premiers stages), sans jamais depasser ni retirer.
    FRicocheySimulation Recovery = MakeSimulation(3);
    for (int32 Loss = 0; Loss < 3; ++Loss)
    {
        Recovery.SetQaPaddleCollisionState(
            FVector2D(0.90f, 0.70f), FVector2D(-1.0f, -1.0f), 0.5f, -1120.0f);
        Recovery.StepFixed(FRicocheyInputFrame{});
    }
    TestEqual(TEXT("Three misses leave two lives"), Recovery.GetState().Lives, 2);
    Recovery.AdvanceToStage(4);
    TestEqual(TEXT("Completing chapter 1 refills two lives"), Recovery.GetState().Lives, 4);

    // La victoire paie aussi les secondes restantes et emet Win.
    FRicocheySimulation Win = MakeSimulation(49);
    Win.SetQaState(0.0, 100.0f, 2000, 30.9f);
    Win.ClearEvents();
    Win.RegisterRunWin();
    TestEqual(TEXT("The win awards the remaining-time bonus"),
        Win.GetState().Score, 2000 + 30 * 100);
    bool bSawWin = false;
    for (const FRicocheySimEventRecord& Event : Win.PendingEvents())
    {
        bSawWin |= Event.Type == ERicocheySimEvent::Win;
    }
    TestTrue(TEXT("RegisterRunWin emits the Win event"), bSawWin);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRicocheyPowerUpCollectionTest,
    "Ricochey.Bases.PowerUpCollection",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheyPowerUpCollectionTest::RunTest(const FString& Parameters)
{
    // La raquette centree ramasse un bonus place sur son axe des que le
    // joueur atteint sa profondeur (marge 30, game.gd:1591-1599).
    auto MakeWithPowerUp = [](const ERicocheyPowerUpKind Kind)
    {
        FRicocheySimulation Simulation = MakeSimulation(0);
        FRicocheySimPowerUp PowerUp;
        PowerUp.Kind = Kind;
        PowerUp.X = 0.0f;
        PowerUp.Y = 0.0f;
        PowerUp.Z = 0.0f; // deja atteint : Travel 0 >= Z
        Simulation.SetStagePayload({PowerUp}, {});
        return Simulation;
    };

    FRicocheySimulation Life = MakeWithPowerUp(ERicocheyPowerUpKind::Life);
    const int32 ScoreBefore = Life.GetState().Score;
    Life.StepFixed(FRicocheyInputFrame{});
    TestTrue(TEXT("The centered paddle collects the bonus"), Life.IsPowerUpTaken(0));
    TestEqual(TEXT("A pickup pays 150 points"), Life.GetState().Score, ScoreBefore + 150);
    TestEqual(TEXT("A life bonus adds one life"), Life.GetState().Lives, 6);
    Life.StepFixed(FRicocheyInputFrame{});
    TestEqual(TEXT("A bonus is only collected once"), Life.GetState().Lives, 6);

    FRicocheySimulation Bigger = MakeWithPowerUp(ERicocheyPowerUpKind::Bigger);
    const float HalfBefore = Bigger.GetEffectivePaddleHalf(FVector2D(564.0f, 260.0f));
    Bigger.StepFixed(FRicocheyInputFrame{});
    TestEqual(TEXT("Bigger grows the paddle by 30 percent"),
        Bigger.GetEffectivePaddleHalf(FVector2D(564.0f, 260.0f)), HalfBefore * 1.3f, 0.01f);

    FRicocheySimulation Doubler = MakeWithPowerUp(ERicocheyPowerUpKind::X2);
    Doubler.StepFixed(FRicocheyInputFrame{});
    TestTrue(TEXT("x2 arms its 12-second window"),
        Doubler.GetState().ScoreMultiplierTime > 11.0f);
    const int32 BeforeCatch = Doubler.GetState().Score;
    Doubler.SetQaPaddleCollisionState(
        FVector2D::ZeroVector, FVector2D::ZeroVector, 0.5f, -1120.0f);
    Doubler.StepFixed(FRicocheyInputFrame{});
    TestEqual(TEXT("A catch under x2 pays double"),
        Doubler.GetState().Score, BeforeCatch + 100);

    // Bonus hors de portee : rien ne se passe.
    FRicocheySimulation Missed = MakeSimulation(0);
    FRicocheySimPowerUp Far;
    Far.Kind = ERicocheyPowerUpKind::Life;
    Far.X = 500.0f;
    Far.Z = 0.0f;
    Missed.SetStagePayload({Far}, {});
    Missed.StepFixed(FRicocheyInputFrame{});
    TestFalse(TEXT("An out-of-reach bonus stays on the field"), Missed.IsPowerUpTaken(0));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRicocheyShieldTest,
    "Ricochey.Bases.Shield",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheyShieldTest::RunTest(const FString& Parameters)
{
    // Le bouclier absorbe exactement une mort et preserve le combo. On passe
    // par le timeout de stage 3 (SetQaState ne touche pas le combo, alors que
    // SetQaPaddleCollisionState le remet a zero par construction).
    FRicocheySimulation Simulation = MakeSimulation(2);
    FRicocheySimPowerUp Shield;
    Shield.Kind = ERicocheyPowerUpKind::Shield;
    Shield.Z = 0.0f;
    Simulation.SetStagePayload({Shield}, {});
    Simulation.StepFixed(FRicocheyInputFrame{});
    TestTrue(TEXT("The shield bonus arms the shield"), Simulation.GetState().bShield);

    // Une prise pour monter le combo, puis une mort par timeout, protegee.
    Simulation.SetQaPaddleCollisionState(
        FVector2D::ZeroVector, FVector2D::ZeroVector, 0.5f, -1120.0f);
    Simulation.StepFixed(FRicocheyInputFrame{});
    const int32 ComboBefore = Simulation.GetState().Combo;
    TestTrue(TEXT("The catch started a combo"), ComboBefore > 0);
    Simulation.ClearEvents();
    TriggerTimeout(Simulation);
    TestEqual(TEXT("The shield saved the life"), Simulation.GetState().Lives, 5);
    TestFalse(TEXT("The shield is consumed"), Simulation.GetState().bShield);
    TestEqual(TEXT("The combo survives a shielded death"),
        Simulation.GetState().Combo, ComboBefore);
    bool bSawSave = false;
    for (const FRicocheySimEventRecord& Event : Simulation.PendingEvents())
    {
        bSawSave |= Event.Type == ERicocheySimEvent::ShieldSave;
    }
    TestTrue(TEXT("The save emits ShieldSave"), bSawSave);

    // Sans bouclier, le timeout suivant coute une vie et casse le combo.
    TriggerTimeout(Simulation);
    TestEqual(TEXT("The next timeout costs a life"), Simulation.GetState().Lives, 4);
    TestEqual(TEXT("The combo resets without a shield"), Simulation.GetState().Combo, 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRicocheyMagnetPullTest,
    "Ricochey.Bases.MagnetPull",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheyMagnetPullTest::RunTest(const FString& Parameters)
{
    // Aimant libre a pleine puissance (dz = 0) : la deviation d'un tick vaut
    // exactement strength * dt convertie dans l'espace normalise de la balle.
    FRicocheySimulation Simulation = MakeSimulation(0);
    FRicocheySimMagnet Magnet;
    Magnet.X = 360.0f; // espace nominal 360 : adapte a la largeur du couloir
    Magnet.Y = 0.0f;
    Magnet.Z = 200.0f;
    Magnet.Side = -1;
    Magnet.Reach = 260.0f;
    Magnet.Strength = 720.0f;
    Simulation.SetStagePayload({}, {Magnet});
    Simulation.SetQaPaddleCollisionState(
        FVector2D::ZeroVector, FVector2D::ZeroVector, 200.0f, 0.0f);
    const float VelocityBefore = static_cast<float>(Simulation.GetState().BallVelocity.X);
    Simulation.StepFixed(FRicocheyInputFrame{});
    const float VelocityAfter = static_cast<float>(Simulation.GetState().BallVelocity.X);
    TestTrue(TEXT("The magnet pulls the ball toward it"), VelocityAfter > VelocityBefore);
    const float ScaleX = 564.0f - 40.0f;
    const float ExpectedDelta = (720.0f / 120.0f) / ScaleX;
    TestEqual(TEXT("The one-tick pull matches strength * dt in normalized space"),
        VelocityAfter - VelocityBefore, ExpectedDelta, ExpectedDelta * 0.05f);

    // Hors de portee longitudinale : aucune force.
    FRicocheySimulation Outside = MakeSimulation(0);
    Magnet.Z = 2000.0f;
    Outside.SetStagePayload({}, {Magnet});
    Outside.SetQaPaddleCollisionState(
        FVector2D::ZeroVector, FVector2D::ZeroVector, 200.0f, 0.0f);
    const float OutsideBefore = static_cast<float>(Outside.GetState().BallVelocity.X);
    Outside.StepFixed(FRicocheyInputFrame{});
    TestEqual(TEXT("A magnet beyond its reach applies no force"),
        static_cast<float>(Outside.GetState().BallVelocity.X), OutsideBefore, 0.0001f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRicocheyDistanceScoreTest,
    "Ricochey.Bases.DistanceScore",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheyDistanceScoreTest::RunTest(const FString& Parameters)
{
    // Score de distance : 1 point par unite parcourue, report fractionnaire
    // exact, sans l'ancienne formule relationnelle.
    FRicocheySimulation Simulation = MakeSimulation(0);
    // Balle expediee loin devant, a peine plus vite que l'avance : ni le
    // fond (3400) ni la raquette ne sont touches pendant la fenetre.
    Simulation.SetQaPaddleCollisionState(
        FVector2D::ZeroVector, FVector2D::ZeroVector, 3000.0f, 520.0f);
    FRicocheyInputFrame Advance;
    Advance.bAdvance = true;
    int32 Bounces = Simulation.GetState().Bounces;
    for (int32 Tick = 0; Tick < 240; ++Tick)
    {
        Simulation.StepFixed(Advance);
    }
    TestEqual(TEXT("No bounce polluted the distance-score window"),
        Simulation.GetState().Bounces, Bounces);
    const int32 ExpectedDistanceScore = FMath::FloorToInt(Simulation.GetState().Travel);
    TestTrue(TEXT("The travel window really moved"), ExpectedDistanceScore > 100);
    TestEqual(TEXT("The score equals the floored distance travelled"),
        Simulation.GetState().Score, ExpectedDistanceScore);
    return true;
}

#endif
