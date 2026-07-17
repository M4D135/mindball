#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "RicocheyLevelData.h"

namespace
{
constexpr float HardRadius = 40.0f;
const FVector2D PortraitWorld(360.0f, 480.0f);

FRicocheyGateData DoorGate(const float Thickness)
{
    FRicocheyGateData Gate;
    Gate.Id = TEXT("residence_door");
    Gate.Z = 1000.0f;
    Gate.Thickness = Thickness;

    FRicocheyHoleData& Hole = Gate.Holes.AddDefaulted_GetRef();
    Hole.Shape = TEXT("rect");
    Hole.Mode = TEXT("door");
    Hole.Axis = TEXT("x");
    Hole.Width = 520.0f;
    Hole.Height = 760.0f;
    Hole.OpenTime = 0.50f;
    Hole.CloseTime = 0.10f;
    Hole.TransitionTime = 0.05f;
    Hole.Phase = 0.30f;
    return Gate;
}

FRicocheyPassabilityReport AuditGate(const FRicocheyGateData& Gate)
{
    FRicocheyStageData Stage;
    Stage.Gates.Add(Gate);
    return FRicocheyLevelPack::AuditStagePassability(Stage, PortraitWorld);
}

FRicocheyObstacleData FullHeightObstacle(const FString& Id, const float X)
{
    FRicocheyObstacleData Obstacle;
    Obstacle.Id = Id;
    Obstacle.Z = 1000.0f;
    Obstacle.X = X;
    Obstacle.Y = 0.0f;
    Obstacle.Width = 320.0f;
    Obstacle.Height = 1000.0f;
    Obstacle.Depth = 220.0f;
    Obstacle.Shape = TEXT("box");
    Obstacle.Mode = TEXT("fixed");
    return Obstacle;
}

FString ReportSignature(const FRicocheyPassabilityReport& Report)
{
    FString Signature = FString::Printf(
        TEXT("%d|%d|%d|%d|%.9f|%.9f"),
        Report.AuditedGates,
        Report.AuditedObstacles,
        Report.HardFailures,
        Report.ComfortWarnings,
        Report.NarrowestHardWindowSeconds,
        Report.NarrowestComfortWindowSeconds);
    for (const FRicocheyPassabilityIssue& Issue : Report.Issues)
    {
        Signature += FString::Printf(
            TEXT("|%s|%s|%.9f|%d"),
            *Issue.ItemId,
            *Issue.Message,
            Issue.SafeWindowSeconds,
            Issue.bHardFailure ? 1 : 0);
    }
    return Signature;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRicocheyTraversalDoorResidenceTest,
    "Ricochey.Traversal.DoorResidenceAndThicknessBounds",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheyTraversalDoorResidenceTest::RunTest(const FString& Parameters)
{
    const FRicocheyGateData ThickGate = DoorGate(700.0f);
    const FRicocheyHoleData& Hole = ThickGate.Holes[0];
    const float ResidenceSeconds = (700.0f + 2.0f * HardRadius) / 1120.0f;
    TestTrue(TEXT("The door admits the witness at the front face"),
        FRicocheyLevelPack::OpeningAdmits(
            FRicocheyLevelPack::EffectiveOpening(Hole, 0.0f, PortraitWorld),
            FVector2D::ZeroVector,
            HardRadius));
    TestFalse(TEXT("The same door is closed midway through the slab"),
        FRicocheyLevelPack::OpeningAdmits(
            FRicocheyLevelPack::EffectiveOpening(Hole, ResidenceSeconds * 0.5f, PortraitWorld),
            FVector2D::ZeroVector,
            HardRadius));
    TestTrue(TEXT("The door admits the witness again at the back face"),
        FRicocheyLevelPack::OpeningAdmits(
            FRicocheyLevelPack::EffectiveOpening(Hole, ResidenceSeconds, PortraitWorld),
            FVector2D::ZeroVector,
            HardRadius));

    const FRicocheyPassabilityReport Thin = AuditGate(DoorGate(40.0f));
    const FRicocheyPassabilityReport Thick = AuditGate(ThickGate);
    TestEqual(TEXT("A 40-unit slab retains a playable hard entry window"), Thin.HardFailures, 0);
    TestTrue(TEXT("A 700-unit slab fails when no witness survives its full residence"),
        Thick.HardFailures > 0);

    const FRicocheyPassabilityReport ClampedThin = AuditGate(DoorGate(-50.0f));
    const FRicocheyPassabilityReport ClampedThick = AuditGate(DoorGate(900.0f));
    TestTrue(TEXT("Thickness below 40 uses the runtime 40-unit boundary"),
        FMath::IsNearlyEqual(
            Thin.NarrowestHardWindowSeconds,
            ClampedThin.NarrowestHardWindowSeconds));
    TestTrue(TEXT("Thickness above 700 uses the runtime 700-unit boundary"),
        FMath::IsNearlyEqual(
            Thick.NarrowestHardWindowSeconds,
            ClampedThick.NarrowestHardWindowSeconds));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRicocheyTraversalClusterWitnessTest,
    "Ricochey.Traversal.OverlappingClusterCommonWitness",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheyTraversalClusterWitnessTest::RunTest(const FString& Parameters)
{
    const FRicocheyObstacleData Left = FullHeightObstacle(TEXT("left_route_only"), -160.0f);
    const FRicocheyObstacleData Right = FullHeightObstacle(TEXT("right_route_only"), 160.0f);

    FRicocheyStageData LeftOnly;
    LeftOnly.Obstacles.Add(Left);
    FRicocheyStageData RightOnly;
    RightOnly.Obstacles.Add(Right);
    TestEqual(TEXT("The left obstacle is individually avoidable"),
        FRicocheyLevelPack::AuditStagePassability(LeftOnly, PortraitWorld).HardFailures,
        0);
    TestEqual(TEXT("The right obstacle is individually avoidable"),
        FRicocheyLevelPack::AuditStagePassability(RightOnly, PortraitWorld).HardFailures,
        0);

    FRicocheyStageData Combined;
    Combined.Obstacles.Add(Left);
    Combined.Obstacles.Add(Right);
    const FRicocheyPassabilityReport Report = FRicocheyLevelPack::AuditStagePassability(
        Combined,
        PortraitWorld);
    TestTrue(TEXT("Overlapping individually avoidable obstacles fail without a common witness"),
        Report.HardFailures > 0);
    TestEqual(TEXT("Both obstacles remain counted by the public report"), Report.AuditedObstacles, 2);
    TestTrue(TEXT("The cluster diagnostic names both authored elements"),
        !Report.Issues.IsEmpty()
        && Report.Issues[0].ItemId.Contains(TEXT("left_route_only"))
        && Report.Issues[0].ItemId.Contains(TEXT("right_route_only")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRicocheyTraversalComfortCorridorTest,
    "Ricochey.Traversal.ComfortRadiusErodesCorridor",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheyTraversalComfortCorridorTest::RunTest(const FString& Parameters)
{
    FRicocheyStageData Stage;
    FRicocheyObstacleData& Obstacle = Stage.Obstacles.AddDefaulted_GetRef();
    Obstacle.Id = TEXT("comfort_wall");
    Obstacle.Z = 1000.0f;
    Obstacle.Width = 306.0f;
    Obstacle.Height = 1000.0f;
    Obstacle.Depth = 220.0f;
    Obstacle.Shape = TEXT("box");
    Obstacle.Mode = TEXT("fixed");

    const FRicocheyPassabilityReport Report = FRicocheyLevelPack::AuditStagePassability(
        Stage,
        PortraitWorld);
    TestEqual(TEXT("The physical 40-unit sphere can use the wall-side route"),
        Report.HardFailures,
        0);
    TestTrue(TEXT("The 104-unit comfort sphere cannot borrow space outside its eroded corridor"),
        Report.ComfortWarnings > 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRicocheyTraversalDeterminismTest,
    "Ricochey.Traversal.DeterministicSortedDiagnostics",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheyTraversalDeterminismTest::RunTest(const FString& Parameters)
{
    FRicocheyStageData Stage;
    FRicocheyGateData& Late = Stage.Gates.AddDefaulted_GetRef();
    Late.Id = TEXT("z_late");
    Late.Z = 2000.0f;
    Late.Thickness = 40.0f;
    FRicocheyGateData& Early = Stage.Gates.AddDefaulted_GetRef();
    Early.Id = TEXT("z_early");
    Early.Z = 1000.0f;
    Early.Thickness = 40.0f;

    const FRicocheyPassabilityReport First = FRicocheyLevelPack::AuditStagePassability(
        Stage,
        PortraitWorld);
    const FString ExpectedSignature = ReportSignature(First);
    for (int32 Attempt = 0; Attempt < 4; ++Attempt)
    {
        TestEqual(TEXT("Repeated audits are byte-stable at report precision"),
            ReportSignature(FRicocheyLevelPack::AuditStagePassability(Stage, PortraitWorld)),
            ExpectedSignature);
    }
    TestEqual(TEXT("Both closed gates produce hard diagnostics"), First.HardFailures, 2);
    TestTrue(TEXT("Diagnostics are sorted by traversal depth, not source-array order"),
        First.Issues.Num() == 2
        && First.Issues[0].ItemId == TEXT("z_early")
        && First.Issues[1].ItemId == TEXT("z_late"));
    return true;
}

#endif
