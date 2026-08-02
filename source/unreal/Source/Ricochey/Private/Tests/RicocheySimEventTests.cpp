#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "RicocheySimulation.h"

namespace
{
// Scenario scripte partage : vise, avance, booste, avec assez de ticks pour
// produire des rebonds mur, des rebonds fond et des contacts raquette.
void RunScriptedTicks(
    FRicocheySimulation& Simulation,
    const int32 TickCount,
    TArray<FRicocheySimEventRecord>* OutEvents)
{
    for (int32 Tick = 0; Tick < TickCount; ++Tick)
    {
        FRicocheyInputFrame Input;
        Input.PaddleX = FMath::Sin(static_cast<float>(Tick) * 0.017f);
        Input.PaddleY = FMath::Cos(static_cast<float>(Tick) * 0.011f) * 0.75f;
        Input.bPaddleAbsolute = true;
        Input.bAdvance = Tick >= 120;
        Input.bBoost = Tick >= 900 && Tick < 1400;
        Simulation.StepFixed(Input);
        if (OutEvents != nullptr)
        {
            Simulation.DrainEvents(*OutEvents);
        }
    }
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRicocheySimEventStreamTest,
    "Ricochey.Simulation.EventStream",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheySimEventStreamTest::RunTest(const FString& Parameters)
{
    // Deux runs identiques produisent le meme flux d'evenements, element
    // par element, et le meme fingerprint.
    FRicocheySimulation First;
    First.Reset(TEXT("RICOCHEY-EVENTS"), ERicocheyRunMode::Infinite);
    First.SetWorldHalfExtents(FVector2D(564.0f, 260.0f));
    TArray<FRicocheySimEventRecord> FirstEvents;
    RunScriptedTicks(First, 1800, &FirstEvents);

    FRicocheySimulation Replay;
    Replay.Reset(TEXT("RICOCHEY-EVENTS"), ERicocheyRunMode::Infinite);
    Replay.SetWorldHalfExtents(FVector2D(564.0f, 260.0f));
    TArray<FRicocheySimEventRecord> ReplayEvents;
    RunScriptedTicks(Replay, 1800, &ReplayEvents);

    TestTrue(TEXT("The scripted scenario emits events"), FirstEvents.Num() > 0);
    TestEqual(TEXT("Replay emits the same number of events"), ReplayEvents.Num(), FirstEvents.Num());
    const int32 CompareCount = FMath::Min(FirstEvents.Num(), ReplayEvents.Num());
    for (int32 Index = 0; Index < CompareCount; ++Index)
    {
        const FRicocheySimEventRecord& A = FirstEvents[Index];
        const FRicocheySimEventRecord& B = ReplayEvents[Index];
        if (A.Type != B.Type
            || !A.Ball.Equals(B.Ball, 0.0f)
            || A.Depth != B.Depth
            || A.Strength != B.Strength
            || A.Combo != B.Combo
            || A.Aux != B.Aux
            || A.bClutch != B.bClutch)
        {
            AddError(FString::Printf(TEXT("Event %d differs between identical replays"), Index));
            return true;
        }
    }
    TestEqual(TEXT("Replay fingerprint matches"), Replay.Fingerprint(), First.Fingerprint());

    // Le tampon d'evenements n'entre pas dans le fingerprint : une sim
    // identique jamais drainee garde exactement le meme fingerprint.
    FRicocheySimulation Undrained;
    Undrained.Reset(TEXT("RICOCHEY-EVENTS"), ERicocheyRunMode::Infinite);
    Undrained.SetWorldHalfExtents(FVector2D(564.0f, 260.0f));
    RunScriptedTicks(Undrained, 1800, nullptr);
    TestEqual(
        TEXT("Draining or not draining events never changes the fingerprint"),
        Undrained.Fingerprint(),
        First.Fingerprint());
    TestTrue(
        TEXT("The undrained buffer stays bounded by its safety cap"),
        Undrained.PendingEvents().Num() <= 256);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRicocheySimEventPaddleTest,
    "Ricochey.Simulation.EventPaddle",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheySimEventPaddleTest::RunTest(const FString& Parameters)
{
    FRicocheySimulation Simulation;
    Simulation.Reset(TEXT("RICOCHEY-EVENT-PADDLE"), ERicocheyRunMode::Episode1);
    Simulation.ResetStage(0, false);
    Simulation.SetWorldHalfExtents(FVector2D(564.0f, 260.0f));
    Simulation.ClearEvents();

    // Attrape centree : PaddleCatch sans clutch.
    Simulation.SetQaPaddleCollisionState(
        FVector2D::ZeroVector, FVector2D::ZeroVector, 0.5f, -1120.0f);
    Simulation.StepFixed(FRicocheyInputFrame{});
    TArray<FRicocheySimEventRecord> Events;
    Simulation.DrainEvents(Events);
    bool bSawCatch = false;
    bool bSawClutch = false;
    int32 CenterCatchQuality = INDEX_NONE;
    for (const FRicocheySimEventRecord& Event : Events)
    {
        if (Event.Type == ERicocheySimEvent::PaddleCatch)
        {
            bSawCatch = true;
            bSawClutch |= Event.bClutch;
            CenterCatchQuality = Event.Aux;
        }
    }
    TestTrue(TEXT("A covered ball emits PaddleCatch"), bSawCatch);
    TestFalse(TEXT("A centered catch is not a clutch"), bSawClutch);
    TestEqual(TEXT("A centered catch carries the clean-center presentation tier"),
        CenterCatchQuality,
        static_cast<int32>(ERicocheyPaddleCatchQuality::CleanCenter));

    // Rate reel : PaddleMiss emis avec la vie consommee.
    Simulation.SetQaPaddleCollisionState(
        FVector2D(0.90f, 0.70f), FVector2D(-1.0f, -1.0f), 0.5f, -1120.0f);
    const int32 LivesBefore = Simulation.GetState().Lives;
    Simulation.StepFixed(FRicocheyInputFrame{});
    Events.Reset();
    Simulation.DrainEvents(Events);
    bool bSawMiss = false;
    for (const FRicocheySimEventRecord& Event : Events)
    {
        bSawMiss |= Event.Type == ERicocheySimEvent::PaddleMiss;
    }
    TestTrue(TEXT("A real miss emits PaddleMiss"), bSawMiss);
    TestEqual(TEXT("The miss still consumes exactly one life"),
        Simulation.GetState().Lives, LivesBefore - 1);

    // Attrape au bord extreme du cadre : clutch PERFECT, sans bonus de score.
    Simulation.SetQaPaddleCollisionState(
        FVector2D(0.26f, 0.0f), FVector2D::ZeroVector, 0.5f, -1120.0f);
    const int32 ScoreBefore = Simulation.GetState().Score;
    const int32 ComboBefore = Simulation.GetState().Combo;
    Simulation.StepFixed(FRicocheyInputFrame{});
    Events.Reset();
    Simulation.DrainEvents(Events);
    bool bSawEdgeCatch = false;
    bool bEdgeWasClutch = false;
    int32 EdgeCatchQuality = INDEX_NONE;
    for (const FRicocheySimEventRecord& Event : Events)
    {
        if (Event.Type == ERicocheySimEvent::PaddleCatch)
        {
            bSawEdgeCatch = true;
            bEdgeWasClutch = Event.bClutch;
            EdgeCatchQuality = Event.Aux;
        }
    }
    TestTrue(TEXT("An edge catch still emits PaddleCatch"), bSawEdgeCatch);
    TestTrue(TEXT("An extreme edge catch carries the clutch flag"), bEdgeWasClutch);
    TestEqual(TEXT("An extreme edge catch carries the clutch presentation tier"),
        EdgeCatchQuality,
        static_cast<int32>(ERicocheyPaddleCatchQuality::ClutchEdge));
    TestEqual(TEXT("A clutch catch scores the combo plus the oracle PERFECT bonus of 120"),
        Simulation.GetState().Score,
        ScoreBefore + 50 * FMath::Min(ComboBefore + 1, 20) + 120);

    // Les resolutions de porte et d'obstacle emettent leurs evenements types.
    Simulation.ClearEvents();
    Simulation.RegisterGatePass();
    Simulation.RegisterGateHit(false);
    Simulation.ResolveObstacleLongitudinalHit(
        Simulation.GetState().Travel + Simulation.GetState().BallDepth + 100.0, false, true);
    Events.Reset();
    Simulation.DrainEvents(Events);
    bool bSawPass = false;
    bool bSawGateHit = false;
    bool bSawBumper = false;
    for (const FRicocheySimEventRecord& Event : Events)
    {
        bSawPass |= Event.Type == ERicocheySimEvent::GatePass;
        bSawGateHit |= Event.Type == ERicocheySimEvent::GateHit;
        bSawBumper |= Event.Type == ERicocheySimEvent::BumperHit;
    }
    TestTrue(TEXT("RegisterGatePass emits GatePass"), bSawPass);
    TestTrue(TEXT("RegisterGateHit emits GateHit"), bSawGateHit);
    TestTrue(TEXT("A bumper resolution emits BumperHit"), bSawBumper);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRicocheySimGoldenFingerprintTest,
    "Ricochey.Simulation.GoldenFingerprint",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheySimGoldenFingerprintTest::RunTest(const FString& Parameters)
{
    // Constantes d'or : verrouillent la derive inter-build de la simulation
    // sur un scenario synthetique independant du pack de niveaux.
    // - TRAJECTOIRE : ne doit changer QUE si la physique balle/raquette/RNG
    //   evolue volontairement (les refontes de bareme n'y touchent pas).
    // - COMPLETE : change avec toute mecanique d'etat ; regenerer a chaque
    //   chantier en le documentant (une mecanique = une regen).
    // Regen : lancer le test, lire les valeurs loggees, les recopier ici.
    // Historique : regen 16/07 « bases oracle vague 1 » (timer/score/bonus),
    // puis regen 16/07 « vague 2 feel » (spin persistant, chanfrein 45,
    // anti-blocage, rampes de vitesse par stage — game.gd:295-326, 1670-1719).
    constexpr uint64 GoldenTrajectoryWide = 0x268f39ecaf659a06ULL;
    constexpr uint64 GoldenTrajectoryPortrait = 0xbe79af3d437365ebULL;
    // Regen 2026-07-16 (phase 2) : l'empreinte COMPLETE mixe desormais
    // colle/perce/fast/balle collee — les goldens de trajectoire n'ont PAS
    // bouge, la physique existante est intacte.
    constexpr uint64 GoldenFullWide = 0x288831a28d459c4cULL;
    constexpr uint64 GoldenFullPortrait = 0xd24422fe022d70a1ULL;

    FRicocheySimulation Wide;
    Wide.Reset(TEXT("RICOCHEY-GOLDEN"), ERicocheyRunMode::Episode1);
    Wide.ResetStage(0, false);
    Wide.SetWorldHalfExtents(FVector2D(564.0f, 260.0f));
    RunScriptedTicks(Wide, 3600, nullptr);

    FRicocheySimulation Portrait;
    Portrait.Reset(TEXT("RICOCHEY-GOLDEN"), ERicocheyRunMode::Episode1);
    Portrait.ResetStage(0, false);
    Portrait.SetWorldHalfExtents(FVector2D(360.0f, 480.0f));
    RunScriptedTicks(Portrait, 3600, nullptr);

    AddInfo(FString::Printf(TEXT("Golden trajectory wide     0x%016llx"), Wide.TrajectoryFingerprint()));
    AddInfo(FString::Printf(TEXT("Golden trajectory portrait 0x%016llx"), Portrait.TrajectoryFingerprint()));
    AddInfo(FString::Printf(TEXT("Golden full wide           0x%016llx"), Wide.Fingerprint()));
    AddInfo(FString::Printf(TEXT("Golden full portrait       0x%016llx"), Portrait.Fingerprint()));
    TestEqual(TEXT("Wide trajectory fingerprint is stable across builds"),
        Wide.TrajectoryFingerprint(), GoldenTrajectoryWide);
    TestEqual(TEXT("Portrait trajectory fingerprint is stable across builds"),
        Portrait.TrajectoryFingerprint(), GoldenTrajectoryPortrait);
    TestEqual(TEXT("Wide full fingerprint is stable across builds"),
        Wide.Fingerprint(), GoldenFullWide);
    TestEqual(TEXT("Portrait full fingerprint is stable across builds"),
        Portrait.Fingerprint(), GoldenFullPortrait);
    return true;
}

#endif
