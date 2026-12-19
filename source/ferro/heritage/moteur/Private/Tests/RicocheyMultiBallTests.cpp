#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "RicocheySimulation.h"

// Multi-balle + twin (vague 3, phase A : sim seulement) : spawn du bonus
// Multi plafonne a 6 balles, extras perdues sans cout de vie, promotion de
// la premiere extra quand la primaire est ratee, twin qui suit et renvoie
// NU sans consommer la colle, determinisme des empreintes.

namespace
{
FRicocheySimulation MakeSimulation(const int32 StageIndex)
{
    FRicocheySimulation Simulation;
    Simulation.Reset(TEXT("RICOCHEY-MULTI"), ERicocheyRunMode::Episode1);
    Simulation.ResetStage(StageIndex, false);
    Simulation.SetWorldHalfExtents(FVector2D(564.0f, 260.0f));
    Simulation.ClearEvents();
    return Simulation;
}

FRicocheySimPowerUp MakePowerUp(const ERicocheyPowerUpKind Kind)
{
    FRicocheySimPowerUp PowerUp;
    PowerUp.Kind = Kind;
    PowerUp.X = 0.0f;
    PowerUp.Y = 0.0f;
    PowerUp.Z = 0.0f; // deja atteint : Travel 0 >= Z
    return PowerUp;
}

FRicocheyInputFrame AbsolutePaddle(const float X, const float Y)
{
    FRicocheyInputFrame Input;
    Input.bPaddleAbsolute = true;
    Input.PaddleX = X;
    Input.PaddleY = Y;
    return Input;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRicocheyMultiSpawnAndCapTest,
    "Ricochey.Multi.SpawnAndCap",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheyMultiSpawnAndCapTest::RunTest(const FString& Parameters)
{
    // Un bonus Multi ajoute 2 balles extra depuis la primaire non collee
    // (game.gd:1641-1657), toujours sortantes.
    FRicocheySimulation Simulation = MakeSimulation(0);
    Simulation.SetStagePayload({MakePowerUp(ERicocheyPowerUpKind::Multi)}, {});
    Simulation.StepFixed(AbsolutePaddle(0.0f, 0.0f));
    TestEqual(TEXT("Multi spawns two extra balls"),
        Simulation.GetState().ExtraBalls.Num(), 2);
    TestEqual(TEXT("The primary ball is untouched by the spawn (lives)"),
        Simulation.GetState().Lives, 5);
    for (const FRicocheySimExtraBall& Extra : Simulation.GetState().ExtraBalls)
    {
        TestTrue(TEXT("Extras leave the paddle plane (outgoing depth velocity)"),
            Extra.BallDepthVelocity > 0.0f);
    }

    // Plafond TOTAL de 6 balles (MAX_BALLS oracle) : trois Multi ramasses le
    // meme tick donnent 2 + 2 + 1 = 5 extras, jamais plus.
    FRicocheySimulation Capped = MakeSimulation(0);
    TArray<FRicocheySimPowerUp> Items;
    Items.Add(MakePowerUp(ERicocheyPowerUpKind::Multi));
    Items.Add(MakePowerUp(ERicocheyPowerUpKind::Multi));
    Items.Add(MakePowerUp(ERicocheyPowerUpKind::Multi));
    Capped.SetStagePayload(Items, {});
    Capped.StepFixed(AbsolutePaddle(0.0f, 0.0f));
    TestEqual(TEXT("The total ball count is capped at 6 (5 extras)"),
        Capped.GetState().ExtraBalls.Num(), 5);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRicocheyMultiExtraMissTest,
    "Ricochey.Multi.ExtraMissNoLifeLoss",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheyMultiExtraMissTest::RunTest(const FString& Parameters)
{
    // Une extra ratee au plan raquette DISPARAIT sans perte de vie ni event
    // Miss (oracle : la vie ne tombe que quand balls est vide, game.gd:740).
    FRicocheySimulation Simulation = MakeSimulation(0);
    Simulation.SetQaPaddleCollisionState(
        FVector2D::ZeroVector, FVector2D::ZeroVector, 100.0f, -1120.0f);
    Simulation.SetStagePayload({MakePowerUp(ERicocheyPowerUpKind::Multi)}, {});
    Simulation.StepFixed(AbsolutePaddle(0.0f, 0.0f));
    TestEqual(TEXT("Two extras spawned"), Simulation.GetState().ExtraBalls.Num(), 2);

    // Primaire parquee LOIN devant (hors fenetre du test), raquette figee au
    // coin (-1, +1) : les deux extras (sorties a +1120) reviennent au plan
    // vers le tick ~720 loin de ce coin et doivent disparaitre.
    Simulation.SetQaPaddleCollisionState(
        FVector2D::ZeroVector, FVector2D(-1.0f, 1.0f), 3000.0f, 100.0f);
    Simulation.ClearEvents();
    bool bSawMiss = false;
    bool bSawCatch = false;
    for (int32 Tick = 0; Tick < 900; ++Tick)
    {
        Simulation.StepFixed(AbsolutePaddle(-1.0f, 1.0f));
        TArray<FRicocheySimEventRecord> Drained;
        Simulation.DrainEvents(Drained);
        for (const FRicocheySimEventRecord& Event : Drained)
        {
            bSawMiss |= Event.Type == ERicocheySimEvent::PaddleMiss;
            bSawCatch |= Event.Type == ERicocheySimEvent::PaddleCatch;
        }
    }
    TestEqual(TEXT("Both missed extras vanished"),
        Simulation.GetState().ExtraBalls.Num(), 0);
    TestEqual(TEXT("A lost extra never costs a life"),
        Simulation.GetState().Lives, 5);
    TestFalse(TEXT("A lost extra emits no PaddleMiss"), bSawMiss);
    TestFalse(TEXT("Nothing was caught in the dodge window"), bSawCatch);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRicocheyMultiPromotionTest,
    "Ricochey.Multi.PromotionOnPrimaryMiss",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheyMultiPromotionTest::RunTest(const FString& Parameters)
{
    // Primaire ratee AVEC extra vivante : la premiere extra est PROMUE
    // primaire, sans perte de vie ni event Miss.
    FRicocheySimulation Simulation = MakeSimulation(0);
    Simulation.SetQaPaddleCollisionState(
        FVector2D::ZeroVector, FVector2D::ZeroVector, 100.0f, -1120.0f);
    Simulation.SetStagePayload({MakePowerUp(ERicocheyPowerUpKind::Multi)}, {});
    Simulation.StepFixed(AbsolutePaddle(0.0f, 0.0f));
    TestEqual(TEXT("Two extras spawned"), Simulation.GetState().ExtraBalls.Num(), 2);

    // Primaire expediee au plan hors de portee de la raquette au coin oppose.
    Simulation.SetQaPaddleCollisionState(
        FVector2D(0.9f, 0.7f), FVector2D(-1.0f, -1.0f), 0.5f, -1120.0f);
    Simulation.ClearEvents();
    Simulation.StepFixed(AbsolutePaddle(-1.0f, -1.0f));
    TestEqual(TEXT("The promotion spends one extra"),
        Simulation.GetState().ExtraBalls.Num(), 1);
    TestEqual(TEXT("No life is lost while an extra is alive"),
        Simulation.GetState().Lives, 5);
    // La promue etait sortante a +1120 (spawn Multi), profondeur ~100.
    TestEqual(TEXT("The promoted ball keeps its outgoing depth velocity"),
        Simulation.GetState().BallDepthVelocity, 1120.0f, 0.01f);
    TestEqual(TEXT("The promoted ball keeps its depth"),
        Simulation.GetState().BallDepth, 100.0f, 0.5f);
    bool bSawMiss = false;
    for (const FRicocheySimEventRecord& Event : Simulation.PendingEvents())
    {
        bSawMiss |= Event.Type == ERicocheySimEvent::PaddleMiss;
    }
    TestFalse(TEXT("A promotion emits no PaddleMiss"), bSawMiss);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRicocheyMultiPrimaryMissTest,
    "Ricochey.Multi.PrimaryMissWithoutExtras",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheyMultiPrimaryMissTest::RunTest(const FString& Parameters)
{
    // Sans extra, une primaire ratee garde le comportement actuel : une vie
    // perdue, la balle re-servie sur la raquette, event PaddleMiss.
    FRicocheySimulation Simulation = MakeSimulation(0);
    Simulation.SetQaPaddleCollisionState(
        FVector2D(0.9f, 0.7f), FVector2D(-1.0f, -1.0f), 0.5f, -1120.0f);
    Simulation.ClearEvents();
    Simulation.StepFixed(FRicocheyInputFrame{});
    TestEqual(TEXT("The miss costs a life"), Simulation.GetState().Lives, 4);
    TestEqual(TEXT("No extra exists"), Simulation.GetState().ExtraBalls.Num(), 0);
    TestEqual(TEXT("The ball is re-served on the paddle"),
        Simulation.GetState().BallDepth, 1.0f, 0.01f);
    bool bSawMiss = false;
    for (const FRicocheySimEventRecord& Event : Simulation.PendingEvents())
    {
        bSawMiss |= Event.Type == ERicocheySimEvent::PaddleMiss;
    }
    TestTrue(TEXT("The miss emits PaddleMiss"), bSawMiss);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRicocheyTwinFollowReturnTest,
    "Ricochey.Multi.TwinFollowAndPlainReturn",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheyTwinFollowReturnTest::RunTest(const FString& Parameters)
{
    // Twin + Glue ramasses le meme tick : la twin s'arme 14 s sur la
    // position de la raquette (game.gd:1620-1624), la colle s'arme 5 s.
    FRicocheySimulation Simulation = MakeSimulation(0);
    TArray<FRicocheySimPowerUp> Items;
    Items.Add(MakePowerUp(ERicocheyPowerUpKind::Twin));
    Items.Add(MakePowerUp(ERicocheyPowerUpKind::Glue));
    Simulation.SetStagePayload(Items, {});
    Simulation.StepFixed(FRicocheyInputFrame{});
    TestTrue(TEXT("Twin is armed"), Simulation.GetState().bTwinActive);
    TestEqual(TEXT("Twin window is 14 seconds"),
        Simulation.GetState().TwinTime, 14.0f, 0.001f);
    TestEqual(TEXT("Twin starts on the paddle (X)"),
        static_cast<float>(Simulation.GetState().TwinPaddle.X), 0.0f, 0.001f);
    TestEqual(TEXT("Glue is armed"), Simulation.GetState().GlueArmTime, 5.0f, 0.001f);

    // Balle immobile en (0.8, 0.6) a profondeur 500 : la twin la poursuit
    // (game.gd:920-932, k = min(1, dt*5)) et converge en ~2 s.
    Simulation.SetQaPaddleCollisionState(
        FVector2D(0.8f, 0.6f), FVector2D::ZeroVector, 500.0f, 0.0f);
    for (int32 Tick = 0; Tick < 240; ++Tick)
    {
        Simulation.StepFixed(FRicocheyInputFrame{});
    }
    TestTrue(TEXT("Twin is still armed after two seconds"),
        Simulation.GetState().bTwinActive);
    TestTrue(TEXT("Twin followed the ball on X"),
        Simulation.GetState().TwinPaddle.X > 0.85 && Simulation.GetState().TwinPaddle.X < 0.95);
    TestTrue(TEXT("Twin followed the ball on Y"),
        Simulation.GetState().TwinPaddle.Y > 0.80);

    // Balle au plan, raquette principale au coin oppose : la TWIN couvre et
    // renvoie NU — sans coller ni consommer la colle armee (game.gd:1677),
    // sans combo ni points.
    const float GlueBefore = Simulation.GetState().GlueArmTime;
    TestTrue(TEXT("Glue is still armed before the twin return"), GlueBefore > 2.5f);
    const int32 ScoreBefore = Simulation.GetState().Score;
    Simulation.SetQaPaddleCollisionState(
        FVector2D(0.8f, 0.6f), FVector2D(-1.0f, -1.0f), 0.5f, -1120.0f);
    Simulation.ClearEvents();
    Simulation.StepFixed(AbsolutePaddle(-1.0f, -1.0f));
    TestEqual(TEXT("The twin return keeps all lives"), Simulation.GetState().Lives, 5);
    TestFalse(TEXT("The twin never sticks the ball"), Simulation.GetState().bBallStuck);
    TestTrue(TEXT("The armed glue is NOT consumed by the twin"),
        Simulation.GetState().GlueArmTime > 2.5f);
    TestEqual(TEXT("The plain return relaunches at the stage speed"),
        Simulation.GetState().BallDepthVelocity, 1120.0f, 0.01f);
    TestEqual(TEXT("The plain return pays no volley points"),
        Simulation.GetState().Score, ScoreBefore);
    TestEqual(TEXT("The plain return starts no combo"), Simulation.GetState().Combo, 0);
    bool bSawPlainCatch = false;
    bool bSawMiss = false;
    for (const FRicocheySimEventRecord& Event : Simulation.PendingEvents())
    {
        bSawPlainCatch |= Event.Type == ERicocheySimEvent::PaddleCatch
            && FMath::IsNearlyEqual(Event.Strength, 0.45f, 0.001f);
        bSawMiss |= Event.Type == ERicocheySimEvent::PaddleMiss;
    }
    TestTrue(TEXT("The twin return emits PaddleCatch 0.45"), bSawPlainCatch);
    TestFalse(TEXT("The twin return is not a miss"), bSawMiss);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRicocheyMultiDeterminismTest,
    "Ricochey.Multi.Determinism",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheyMultiDeterminismTest::RunTest(const FString& Parameters)
{
    // Deux sims identiques (seed, payload Multi+Twin, memes entrees) restent
    // bit-a-bit synchrones sur 300 ticks : empreinte complete ET trajectoire.
    auto MakeMultiSim = []()
    {
        FRicocheySimulation Simulation = MakeSimulation(0);
        TArray<FRicocheySimPowerUp> Items;
        Items.Add(MakePowerUp(ERicocheyPowerUpKind::Multi));
        Items.Add(MakePowerUp(ERicocheyPowerUpKind::Twin));
        Simulation.SetStagePayload(Items, {});
        return Simulation;
    };
    FRicocheySimulation First = MakeMultiSim();
    FRicocheySimulation Second = MakeMultiSim();
    for (int32 Tick = 0; Tick < 300; ++Tick)
    {
        FRicocheyInputFrame Input;
        Input.bPaddleAbsolute = true;
        Input.PaddleX = 0.9f * FMath::Sin(static_cast<float>(Tick) * 0.05f);
        Input.PaddleY = 0.6f * FMath::Cos(static_cast<float>(Tick) * 0.037f);
        Input.bAdvance = Tick % 3 == 0;
        First.StepFixed(Input);
        Second.StepFixed(Input);
        if (Tick % 60 == 0)
        {
            TestEqual(TEXT("Full fingerprints stay identical mid-run"),
                First.Fingerprint(), Second.Fingerprint());
        }
    }
    // 300 ticks = 2,5 s : la twin (14 s) est encore active et les extras
    // (sorties a >= 1120, aller-retour ~6 s) n'ont pas pu revenir au plan.
    TestTrue(TEXT("The twin really engaged and survived the window"),
        First.GetState().bTwinActive);
    TestEqual(TEXT("Both extras are still alive in both sims"),
        First.GetState().ExtraBalls.Num(), 2);
    TestEqual(TEXT("Both sims hold the same number of extras"),
        First.GetState().ExtraBalls.Num(), Second.GetState().ExtraBalls.Num());
    TestEqual(TEXT("Full fingerprints match after 300 ticks"),
        First.Fingerprint(), Second.Fingerprint());
    TestEqual(TEXT("Trajectory fingerprints match after 300 ticks"),
        First.TrajectoryFingerprint(), Second.TrajectoryFingerprint());
    return true;
}

#endif
