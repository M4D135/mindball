#include "RicocheyTraversalValidator.h"

namespace
{
constexpr float HardRadius = 40.0f;
constexpr float ComfortRadius = 104.0f;
constexpr float LongitudinalSpeed = 1120.0f;
constexpr float FixedStepSeconds = 1.0f / FRicocheyTraversalValidator::FixedSampleRateHz;
constexpr float MinimumHardSafeWindow = 0.35f;
constexpr float MinimumComfortSafeWindow = 0.45f;
constexpr float GlobalLatticeSpacing = 64.0f;
constexpr float OpeningLatticeSpacing = 48.0f;
constexpr float ObstacleBoundaryOffset = 0.5f;
constexpr int32 MaximumAxisSegments = 24;
constexpr int32 OpeningPhaseSamples = 16;
constexpr int32 ObstaclePhaseSamples = 8;
constexpr int32 MaximumWitnessCandidates = 1024;

enum class ETraversalElementKind : uint8
{
    Gate,
    Obstacle,
};

struct FTraversalElement
{
    ETraversalElementKind Kind = ETraversalElementKind::Gate;
    int32 SourceIndex = INDEX_NONE;
    FString DisplayId;
    double StartZ = 0.0;
    double EndZ = 0.0;
    int32 StartTick = 0;
    int32 EndTick = 0;
    TArray<int64> ComponentPeriodTicks;
    bool bDynamic = false;

    int64 StableKey() const
    {
        return (static_cast<int64>(Kind) << 32) | static_cast<uint32>(SourceIndex);
    }
};

struct FTraversalCluster
{
    TArray<FTraversalElement> Elements;
    double StartZ = 0.0;
    double EndZ = 0.0;
};

struct FPeriodDomain
{
    int32 HorizonTicks = 0;
    bool bHasDynamics = false;
    bool bCapped = false;
};

struct FClusterOutcome
{
    FString ItemId;
    FString Description;
    TArray<int64> ElementKeys;
    double SortZ = 0.0;
    float SafeWindowSeconds = 0.0f;
    float ResidenceSeconds = 0.0f;
    bool bPeriodCapped = false;
    bool bCandidateCapped = false;
};

struct FPendingIssue
{
    FRicocheyPassabilityIssue Issue;
    double SortZ = 0.0;
};

int64 GreatestCommonDivisor(int64 A, int64 B)
{
    A = FMath::Abs(A);
    B = FMath::Abs(B);
    while (B != 0)
    {
        const int64 Remainder = A % B;
        A = B;
        B = Remainder;
    }
    return A;
}

int64 QuantizeSecondsToTicks(const double Seconds, const int64 MinimumTicks)
{
    if (!FMath::IsFinite(Seconds))
    {
        return MinimumTicks;
    }
    const double RawTicks = FMath::Max(0.0, Seconds)
        * FRicocheyTraversalValidator::FixedSampleRateHz;
    if (RawTicks >= static_cast<double>(TNumericLimits<int32>::Max()))
    {
        return TNumericLimits<int32>::Max();
    }
    return FMath::Max(MinimumTicks, static_cast<int64>(RawTicks + 0.5));
}

int64 OpeningPeriodTicks(const FRicocheyHoleData& Hole)
{
    if (Hole.Mode.Equals(TEXT("elevator"), ESearchCase::IgnoreCase)
        || Hole.Mode.Equals(TEXT("iris"), ESearchCase::IgnoreCase)
        || Hole.Mode.Equals(TEXT("grow"), ESearchCase::IgnoreCase))
    {
        const float Period = Hole.Period != 0.0f ? FMath::Abs(Hole.Period) : 3.0f;
        return QuantizeSecondsToTicks(Period, 1);
    }
    if (Hole.Mode.Equals(TEXT("slider"), ESearchCase::IgnoreCase)
        || Hole.Mode.Equals(TEXT("slide"), ESearchCase::IgnoreCase))
    {
        if (FMath::IsNearlyZero(Hole.Amplitude))
        {
            return 0;
        }
        const float Period = Hole.Period != 0.0f ? FMath::Abs(Hole.Period) : 3.0f;
        return QuantizeSecondsToTicks(Period, 1);
    }
    if (Hole.Mode.Equals(TEXT("porte"), ESearchCase::IgnoreCase)
        || Hole.Mode.Equals(TEXT("door"), ESearchCase::IgnoreCase))
    {
        const int64 OpenTicks = QuantizeSecondsToTicks(FMath::Max(0.1f, Hole.OpenTime), 1);
        const int64 CloseTicks = QuantizeSecondsToTicks(FMath::Max(0.1f, Hole.CloseTime), 1);
        const int64 TransitionTicks = QuantizeSecondsToTicks(
            FMath::Max(0.05f, Hole.TransitionTime),
            1);
        return OpenTicks + CloseTicks + TransitionTicks * 2;
    }
    return 0;
}

int64 ObstaclePeriodTicks(const FRicocheyObstacleData& Obstacle)
{
    if (Obstacle.Mode.Equals(TEXT("move_ab"), ESearchCase::IgnoreCase))
    {
        if (FMath::IsNearlyEqual(Obstacle.X, Obstacle.X2)
            && FMath::IsNearlyEqual(Obstacle.Y, Obstacle.Y2))
        {
            return 0;
        }
        const int64 TravelTicks = QuantizeSecondsToTicks(
            FMath::Max(0.1f, Obstacle.TravelTime),
            1);
        const int64 PauseTicks = QuantizeSecondsToTicks(
            FMath::Max(0.0f, Obstacle.PauseTime),
            0);
        return 2 * (TravelTicks + PauseTicks);
    }
    if (Obstacle.Mode.Equals(TEXT("move_x"), ESearchCase::IgnoreCase)
        || Obstacle.Mode.Equals(TEXT("move_y"), ESearchCase::IgnoreCase))
    {
        if (FMath::IsNearlyZero(Obstacle.Amplitude) || FMath::IsNearlyZero(Obstacle.Speed))
        {
            return 0;
        }
        return QuantizeSecondsToTicks(2.0 * PI / FMath::Abs(Obstacle.Speed), 1);
    }
    return 0;
}

float EvaluationTimeSeconds(const int64 AbsoluteTick, const int64 PeriodTicks)
{
    if (PeriodTicks <= 0)
    {
        return 0.0f;
    }
    int64 WrappedTick = AbsoluteTick % PeriodTicks;
    if (WrappedTick < 0)
    {
        WrappedTick += PeriodTicks;
    }
    return static_cast<float>(WrappedTick) * FixedStepSeconds;
}

FString ElementDisplayId(
    const ETraversalElementKind Kind,
    const int32 SourceIndex,
    const FString& AuthoredId)
{
    if (!AuthoredId.IsEmpty())
    {
        return AuthoredId;
    }
    return Kind == ETraversalElementKind::Gate
        ? FString::Printf(TEXT("gate[%d]"), SourceIndex)
        : FString::Printf(TEXT("obstacle[%d]"), SourceIndex);
}

TArray<FTraversalCluster> BuildClusters(
    const FRicocheyStageData& Stage,
    const float Radius)
{
    TArray<FTraversalElement> Elements;
    Elements.Reserve(Stage.Gates.Num() + Stage.Obstacles.Num());
    for (int32 GateIndex = 0; GateIndex < Stage.Gates.Num(); ++GateIndex)
    {
        const FRicocheyGateData& Gate = Stage.Gates[GateIndex];
        const float Thickness = FMath::Clamp(Gate.Thickness, 40.0f, 700.0f);
        FTraversalElement& Element = Elements.AddDefaulted_GetRef();
        Element.Kind = ETraversalElementKind::Gate;
        Element.SourceIndex = GateIndex;
        Element.DisplayId = ElementDisplayId(Element.Kind, GateIndex, Gate.Id);
        Element.StartZ = static_cast<double>(Gate.Z) - Radius;
        Element.EndZ = static_cast<double>(Gate.Z) + Thickness + Radius;
        Element.ComponentPeriodTicks.Reserve(Gate.Holes.Num());
        for (const FRicocheyHoleData& Hole : Gate.Holes)
        {
            const int64 PeriodTicks = OpeningPeriodTicks(Hole);
            Element.ComponentPeriodTicks.Add(PeriodTicks);
            Element.bDynamic |= PeriodTicks > 0;
        }
    }
    for (int32 ObstacleIndex = 0; ObstacleIndex < Stage.Obstacles.Num(); ++ObstacleIndex)
    {
        const FRicocheyObstacleData& Obstacle = Stage.Obstacles[ObstacleIndex];
        const float Depth = FMath::Clamp(Obstacle.Depth, 10.0f, 700.0f);
        FTraversalElement& Element = Elements.AddDefaulted_GetRef();
        Element.Kind = ETraversalElementKind::Obstacle;
        Element.SourceIndex = ObstacleIndex;
        Element.DisplayId = ElementDisplayId(Element.Kind, ObstacleIndex, Obstacle.Id);
        Element.StartZ = static_cast<double>(Obstacle.Z) - Radius;
        Element.EndZ = static_cast<double>(Obstacle.Z) + Depth + Radius;
        const int64 PeriodTicks = ObstaclePeriodTicks(Obstacle);
        Element.ComponentPeriodTicks.Add(PeriodTicks);
        Element.bDynamic = PeriodTicks > 0;
    }

    Elements.Sort([](const FTraversalElement& A, const FTraversalElement& B)
    {
        if (A.StartZ != B.StartZ)
        {
            return A.StartZ < B.StartZ;
        }
        if (A.EndZ != B.EndZ)
        {
            return A.EndZ < B.EndZ;
        }
        if (A.Kind != B.Kind)
        {
            return static_cast<uint8>(A.Kind) < static_cast<uint8>(B.Kind);
        }
        const int32 IdOrder = A.DisplayId.Compare(B.DisplayId, ESearchCase::CaseSensitive);
        return IdOrder != 0 ? IdOrder < 0 : A.SourceIndex < B.SourceIndex;
    });

    TArray<FTraversalCluster> Clusters;
    for (const FTraversalElement& Element : Elements)
    {
        if (Clusters.IsEmpty() || Element.StartZ > Clusters.Last().EndZ + UE_DOUBLE_SMALL_NUMBER)
        {
            FTraversalCluster& Cluster = Clusters.AddDefaulted_GetRef();
            Cluster.StartZ = Element.StartZ;
            Cluster.EndZ = Element.EndZ;
        }
        FTraversalCluster& Cluster = Clusters.Last();
        Cluster.Elements.Add(Element);
        Cluster.EndZ = FMath::Max(Cluster.EndZ, Element.EndZ);
    }

    const double TicksPerUnit = FRicocheyTraversalValidator::FixedSampleRateHz
        / static_cast<double>(LongitudinalSpeed);
    for (FTraversalCluster& Cluster : Clusters)
    {
        for (FTraversalElement& Element : Cluster.Elements)
        {
            Element.StartTick = FMath::Max(
                0,
                FMath::FloorToInt((Element.StartZ - Cluster.StartZ) * TicksPerUnit + 1.0e-9));
            const int32 ResidenceTicks = FMath::Max(
                1,
                FMath::CeilToInt((Element.EndZ - Element.StartZ) * TicksPerUnit - 1.0e-9));
            Element.EndTick = Element.StartTick + ResidenceTicks;
        }
    }
    return Clusters;
}

void GatherElementPeriods(const FTraversalElement& Element, TArray<int64>& OutPeriods)
{
    for (const int64 PeriodTicks : Element.ComponentPeriodTicks)
    {
        if (PeriodTicks > 0)
        {
            OutPeriods.Add(PeriodTicks);
        }
    }
}

FPeriodDomain BuildPeriodDomain(const FTraversalCluster& Cluster)
{
    TArray<int64> Periods;
    for (const FTraversalElement& Element : Cluster.Elements)
    {
        GatherElementPeriods(Element, Periods);
    }

    FPeriodDomain Domain;
    Domain.bHasDynamics = !Periods.IsEmpty();
    if (!Domain.bHasDynamics)
    {
        return Domain;
    }

    int64 JointPeriod = 1;
    for (const int64 Period : Periods)
    {
        const int64 Divisor = GreatestCommonDivisor(JointPeriod, Period);
        const int64 Factor = Period / FMath::Max<int64>(1, Divisor);
        if (Factor > FRicocheyTraversalValidator::MaxJointPeriodTicks / JointPeriod)
        {
            Domain.bCapped = true;
            break;
        }
        JointPeriod *= Factor;
        if (JointPeriod > FRicocheyTraversalValidator::MaxJointPeriodTicks)
        {
            Domain.bCapped = true;
            break;
        }
    }
    Domain.HorizonTicks = Domain.bCapped
        ? FRicocheyTraversalValidator::MaxJointPeriodTicks
        : static_cast<int32>(JointPeriod);
    return Domain;
}

bool ElementAllowsWitness(
    const FRicocheyStageData& Stage,
    const FTraversalElement& Element,
    const FVector2D& Witness,
    const int64 AbsoluteTick,
    const FVector2D& WorldHalf,
    const float Radius)
{
    if (Element.Kind == ETraversalElementKind::Gate)
    {
        const FRicocheyGateData& Gate = Stage.Gates[Element.SourceIndex];
        for (int32 HoleIndex = 0; HoleIndex < Gate.Holes.Num(); ++HoleIndex)
        {
            const FRicocheyHoleData& SourceHole = Gate.Holes[HoleIndex];
            const int64 PeriodTicks = Element.ComponentPeriodTicks[HoleIndex];
            const FRicocheyHoleData Hole = FRicocheyLevelPack::EffectiveOpening(
                SourceHole,
                EvaluationTimeSeconds(AbsoluteTick, PeriodTicks),
                WorldHalf);
            if (FRicocheyLevelPack::OpeningAdmits(Hole, Witness, Radius))
            {
                return true;
            }
        }
        return false;
    }

    const FRicocheyObstacleData& Obstacle = Stage.Obstacles[Element.SourceIndex];
    return !FRicocheyLevelPack::ObstacleContainsBall(
        Obstacle,
        Witness,
        EvaluationTimeSeconds(AbsoluteTick, Element.ComponentPeriodTicks[0]),
        WorldHalf,
        Radius);
}

class FWitnessCandidates
{
public:
    FWitnessCandidates(const float InLimitX, const float InLimitY)
        : LimitX(InLimitX)
        , LimitY(InLimitY)
    {
    }

    void Add(const FVector2D& Source, const bool bClampToCorridor = false)
    {
        if (!FMath::IsFinite(Source.X) || !FMath::IsFinite(Source.Y))
        {
            return;
        }
        FVector2D Candidate = Source;
        if (bClampToCorridor)
        {
            Candidate.X = FMath::Clamp(static_cast<float>(Candidate.X), -LimitX, LimitX);
            Candidate.Y = FMath::Clamp(static_cast<float>(Candidate.Y), -LimitY, LimitY);
        }
        else if (FMath::Abs(static_cast<float>(Candidate.X)) > LimitX + KINDA_SMALL_NUMBER
            || FMath::Abs(static_cast<float>(Candidate.Y)) > LimitY + KINDA_SMALL_NUMBER)
        {
            return;
        }

        const FIntPoint Key(
            FMath::RoundToInt(Candidate.X * 16.0),
            FMath::RoundToInt(Candidate.Y * 16.0));
        if (Seen.Contains(Key))
        {
            return;
        }
        if (Points.Num() >= MaximumWitnessCandidates)
        {
            bCapped = true;
            return;
        }
        Seen.Add(Key);
        Points.Add(Candidate);
    }

    void AddLattice(
        const float MinX,
        const float MaxX,
        const float MinY,
        const float MaxY,
        const float Spacing)
    {
        if (MinX > MaxX || MinY > MaxY)
        {
            return;
        }
        const float Width = MaxX - MinX;
        const float Height = MaxY - MinY;
        const int32 XSegments = Width <= KINDA_SMALL_NUMBER
            ? 0
            : FMath::Clamp(FMath::CeilToInt(Width / Spacing), 1, MaximumAxisSegments);
        const int32 YSegments = Height <= KINDA_SMALL_NUMBER
            ? 0
            : FMath::Clamp(FMath::CeilToInt(Height / Spacing), 1, MaximumAxisSegments);
        for (int32 YIndex = 0; YIndex <= YSegments; ++YIndex)
        {
            const float Y = YSegments == 0
                ? MinY
                : FMath::Lerp(MinY, MaxY, static_cast<float>(YIndex) / YSegments);
            for (int32 XIndex = 0; XIndex <= XSegments; ++XIndex)
            {
                const float X = XSegments == 0
                    ? MinX
                    : FMath::Lerp(MinX, MaxX, static_cast<float>(XIndex) / XSegments);
                Add(FVector2D(X, Y));
            }
        }
    }

    TArray<FVector2D> Points;
    bool bCapped = false;

private:
    float LimitX = 0.0f;
    float LimitY = 0.0f;
    TSet<FIntPoint> Seen;
};

void AddOpeningCenters(
    const FRicocheyStageData& Stage,
    const FTraversalCluster& Cluster,
    const FVector2D& WorldHalf,
    FWitnessCandidates& Candidates)
{
    for (const FTraversalElement& Element : Cluster.Elements)
    {
        if (Element.Kind != ETraversalElementKind::Gate)
        {
            continue;
        }
        for (const FRicocheyHoleData& Hole : Stage.Gates[Element.SourceIndex].Holes)
        {
            const int64 PeriodTicks = OpeningPeriodTicks(Hole);
            const int32 SampleCount = PeriodTicks > 0
                ? FMath::Min<int64>(OpeningPhaseSamples, PeriodTicks)
                : 1;
            for (int32 SampleIndex = 0; SampleIndex < SampleCount; ++SampleIndex)
            {
                const int64 Tick = PeriodTicks > 0
                    ? PeriodTicks * SampleIndex / SampleCount
                    : 0;
                const FRicocheyHoleData Effective = FRicocheyLevelPack::EffectiveOpening(
                    Hole,
                    EvaluationTimeSeconds(Tick, PeriodTicks),
                    WorldHalf);
                Candidates.Add(FRicocheyLevelPack::OpeningPassCenter(Effective), true);
            }
        }
    }
}

void AddOpeningLattices(
    const FRicocheyStageData& Stage,
    const FTraversalCluster& Cluster,
    const FVector2D& WorldHalf,
    const float LimitX,
    const float LimitY,
    FWitnessCandidates& Candidates)
{
    for (const FTraversalElement& Element : Cluster.Elements)
    {
        if (Element.Kind != ETraversalElementKind::Gate)
        {
            continue;
        }
        for (const FRicocheyHoleData& Hole : Stage.Gates[Element.SourceIndex].Holes)
        {
            const FRicocheyHoleData Adapted = FRicocheyLevelPack::AdaptOpeningToWorld(Hole, WorldHalf);
            const float Rotation = FMath::DegreesToRadians(Adapted.Rotation);
            const float Cos = FMath::Abs(FMath::Cos(Rotation));
            const float Sin = FMath::Abs(FMath::Sin(Rotation));
            const float BoundX = Cos * Adapted.Width * 0.5f + Sin * Adapted.Height * 0.5f;
            const float BoundY = Sin * Adapted.Width * 0.5f + Cos * Adapted.Height * 0.5f;
            const bool bHorizontalSlider = (Hole.Mode.Equals(TEXT("slider"), ESearchCase::IgnoreCase)
                    || Hole.Mode.Equals(TEXT("slide"), ESearchCase::IgnoreCase))
                && !Hole.Axis.Equals(TEXT("y"), ESearchCase::IgnoreCase);
            const bool bVerticalSlider = (Hole.Mode.Equals(TEXT("slider"), ESearchCase::IgnoreCase)
                    || Hole.Mode.Equals(TEXT("slide"), ESearchCase::IgnoreCase))
                && Hole.Axis.Equals(TEXT("y"), ESearchCase::IgnoreCase);
            const float SweepX = bHorizontalSlider ? FMath::Abs(Adapted.Amplitude) : 0.0f;
            const float SweepY = bVerticalSlider ? FMath::Abs(Adapted.Amplitude) : 0.0f;
            Candidates.AddLattice(
                FMath::Max(-LimitX, Adapted.X - BoundX - SweepX),
                FMath::Min(LimitX, Adapted.X + BoundX + SweepX),
                FMath::Max(-LimitY, Adapted.Y - BoundY - SweepY),
                FMath::Min(LimitY, Adapted.Y + BoundY + SweepY),
                OpeningLatticeSpacing);
        }
    }
}

void AddObstacleFeatures(
    const FRicocheyStageData& Stage,
    const FTraversalCluster& Cluster,
    const FVector2D& WorldHalf,
    const float Radius,
    FWitnessCandidates& Candidates)
{
    for (const FTraversalElement& Element : Cluster.Elements)
    {
        if (Element.Kind != ETraversalElementKind::Obstacle)
        {
            continue;
        }
        const FRicocheyObstacleData& Obstacle = Stage.Obstacles[Element.SourceIndex];
        const int64 PeriodTicks = ObstaclePeriodTicks(Obstacle);
        const int32 SampleCount = PeriodTicks > 0
            ? FMath::Min<int64>(ObstaclePhaseSamples, PeriodTicks)
            : 1;
        const float HalfWidth = FMath::Max(1.0f, Obstacle.Width * 0.5f + Radius)
            + ObstacleBoundaryOffset;
        const float HalfHeight = FMath::Max(1.0f, Obstacle.Height * 0.5f + Radius)
            + ObstacleBoundaryOffset;
        for (int32 SampleIndex = 0; SampleIndex < SampleCount; ++SampleIndex)
        {
            const int64 Tick = PeriodTicks > 0
                ? PeriodTicks * SampleIndex / SampleCount
                : 0;
            const FVector2D Center = FRicocheyLevelPack::EffectiveObstacleCenter(
                Obstacle,
                EvaluationTimeSeconds(Tick, PeriodTicks),
                WorldHalf);
            Candidates.Add(Center + FVector2D(HalfWidth, 0.0f).GetRotated(Obstacle.Angle), true);
            Candidates.Add(Center + FVector2D(-HalfWidth, 0.0f).GetRotated(Obstacle.Angle), true);
            Candidates.Add(Center + FVector2D(0.0f, HalfHeight).GetRotated(Obstacle.Angle), true);
            Candidates.Add(Center + FVector2D(0.0f, -HalfHeight).GetRotated(Obstacle.Angle), true);
        }
    }
}

FWitnessCandidates BuildWitnessCandidates(
    const FRicocheyStageData& Stage,
    const FTraversalCluster& Cluster,
    const FVector2D& WorldHalf,
    const float Radius)
{
    const float LimitX = FMath::Max(0.0f, static_cast<float>(WorldHalf.X) - Radius);
    const float LimitY = FMath::Max(0.0f, static_cast<float>(WorldHalf.Y) - Radius);
    FWitnessCandidates Candidates(LimitX, LimitY);
    if (WorldHalf.X + KINDA_SMALL_NUMBER < Radius
        || WorldHalf.Y + KINDA_SMALL_NUMBER < Radius)
    {
        return Candidates;
    }

    bool bContainsGate = false;
    for (const FTraversalElement& Element : Cluster.Elements)
    {
        bContainsGate |= Element.Kind == ETraversalElementKind::Gate;
    }
    if (bContainsGate)
    {
        AddOpeningCenters(Stage, Cluster, WorldHalf, Candidates);
    }

    const FVector2D CanonicalPoints[] = {
        FVector2D(-LimitX, -LimitY),
        FVector2D(LimitX, -LimitY),
        FVector2D(-LimitX, LimitY),
        FVector2D(LimitX, LimitY),
        FVector2D::ZeroVector,
        FVector2D(-LimitX, 0.0f),
        FVector2D(LimitX, 0.0f),
        FVector2D(0.0f, -LimitY),
        FVector2D(0.0f, LimitY),
    };
    for (const FVector2D& Point : CanonicalPoints)
    {
        Candidates.Add(Point);
    }

    AddObstacleFeatures(Stage, Cluster, WorldHalf, Radius, Candidates);
    if (bContainsGate)
    {
        AddOpeningLattices(Stage, Cluster, WorldHalf, LimitX, LimitY, Candidates);
    }
    else
    {
        Candidates.AddLattice(
            -LimitX,
            LimitX,
            -LimitY,
            LimitY,
            GlobalLatticeSpacing);
    }
    return Candidates;
}

bool ApplyDynamicElement(
    const FRicocheyStageData& Stage,
    const FTraversalElement& Element,
    const FVector2D& Witness,
    const FVector2D& WorldHalf,
    const float Radius,
    const FPeriodDomain& Domain,
    TArray<uint8>& CandidateSafe,
    TArray<uint8>& ValidityScratch)
{
    const int32 HorizonTicks = Domain.HorizonTicks;
    const int32 TimelineTicks = Domain.bCapped
        ? HorizonTicks + Element.EndTick + 1
        : HorizonTicks;
    ValidityScratch.SetNumUninitialized(TimelineTicks);
    for (int32 Tick = 0; Tick < TimelineTicks; ++Tick)
    {
        ValidityScratch[Tick] = ElementAllowsWitness(
            Stage,
            Element,
            Witness,
            Tick,
            WorldHalf,
            Radius) ? 1 : 0;
    }

    auto IsInvalid = [&ValidityScratch, &Domain, HorizonTicks](const int32 Tick)
    {
        const int32 Index = Domain.bCapped ? Tick : Tick % HorizonTicks;
        return ValidityScratch[Index] == 0 ? 1 : 0;
    };

    int32 InvalidCount = 0;
    for (int32 Tick = Element.StartTick; Tick <= Element.EndTick; ++Tick)
    {
        InvalidCount += IsInvalid(Tick);
    }

    bool bAnySafe = false;
    for (int32 EntryTick = 0; EntryTick < HorizonTicks; ++EntryTick)
    {
        if (InvalidCount > 0)
        {
            CandidateSafe[EntryTick] = 0;
        }
        else
        {
            bAnySafe |= CandidateSafe[EntryTick] != 0;
        }
        if (EntryTick + 1 < HorizonTicks)
        {
            InvalidCount -= IsInvalid(EntryTick + Element.StartTick);
            InvalidCount += IsInvalid(EntryTick + Element.EndTick + 1);
        }
    }
    return bAnySafe;
}

int32 LongestSafeRunTicks(const TArray<uint8>& Samples, const bool bCircular)
{
    if (Samples.IsEmpty())
    {
        return 0;
    }
    bool bAllSafe = true;
    for (const uint8 Sample : Samples)
    {
        bAllSafe &= Sample != 0;
    }
    if (bAllSafe)
    {
        return Samples.Num();
    }

    const int32 IterationCount = bCircular ? Samples.Num() * 2 : Samples.Num();
    int32 Longest = 0;
    int32 Current = 0;
    for (int32 Index = 0; Index < IterationCount; ++Index)
    {
        if (Samples[Index % Samples.Num()] != 0)
        {
            Current = FMath::Min(Current + 1, Samples.Num());
            Longest = FMath::Max(Longest, Current);
        }
        else
        {
            Current = 0;
        }
    }
    return Longest;
}

FString ClusterItemId(const FTraversalCluster& Cluster)
{
    TArray<FString> Ids;
    Ids.Reserve(Cluster.Elements.Num());
    for (const FTraversalElement& Element : Cluster.Elements)
    {
        Ids.Add(Element.DisplayId);
    }
    return FString::Join(Ids, TEXT(" + "));
}

FString ClusterDescription(const FTraversalCluster& Cluster)
{
    if (Cluster.Elements.Num() > 1)
    {
        return FString::Printf(TEXT("Traversal cluster (%d items)"), Cluster.Elements.Num());
    }
    return Cluster.Elements[0].Kind == ETraversalElementKind::Gate
        ? TEXT("Gate")
        : TEXT("Obstacle");
}

FClusterOutcome AuditCluster(
    const FRicocheyStageData& Stage,
    const FTraversalCluster& Cluster,
    const FVector2D& WorldHalf,
    const float Radius)
{
    FClusterOutcome Outcome;
    Outcome.ItemId = ClusterItemId(Cluster);
    Outcome.Description = ClusterDescription(Cluster);
    Outcome.SortZ = Cluster.StartZ;
    Outcome.ResidenceSeconds = static_cast<float>((Cluster.EndZ - Cluster.StartZ) / LongitudinalSpeed);
    for (const FTraversalElement& Element : Cluster.Elements)
    {
        Outcome.ElementKeys.Add(Element.StableKey());
    }

    const FPeriodDomain Domain = BuildPeriodDomain(Cluster);
    Outcome.bPeriodCapped = Domain.bCapped;
    FWitnessCandidates Candidates = BuildWitnessCandidates(Stage, Cluster, WorldHalf, Radius);
    Outcome.bCandidateCapped = Candidates.bCapped;
    if (Candidates.Points.IsEmpty())
    {
        return Outcome;
    }

    if (!Domain.bHasDynamics)
    {
        for (const FVector2D& Witness : Candidates.Points)
        {
            bool bAdmitted = true;
            for (const FTraversalElement& Element : Cluster.Elements)
            {
                if (!ElementAllowsWitness(Stage, Element, Witness, 0, WorldHalf, Radius))
                {
                    bAdmitted = false;
                    break;
                }
            }
            if (bAdmitted)
            {
                Outcome.SafeWindowSeconds = FRicocheyTraversalValidator::MaxJointPeriodTicks
                    * FixedStepSeconds;
                return Outcome;
            }
        }
        return Outcome;
    }

    TArray<uint8> GlobalSafe;
    TArray<uint8> CandidateSafe;
    TArray<uint8> ValidityScratch;
    GlobalSafe.Init(0, Domain.HorizonTicks);
    int32 SafeEntryCount = 0;
    for (const FVector2D& Witness : Candidates.Points)
    {
        bool bStaticElementsAllow = true;
        for (const FTraversalElement& Element : Cluster.Elements)
        {
            if (!Element.bDynamic
                && !ElementAllowsWitness(Stage, Element, Witness, 0, WorldHalf, Radius))
            {
                bStaticElementsAllow = false;
                break;
            }
        }
        if (!bStaticElementsAllow)
        {
            continue;
        }

        CandidateSafe.Init(1, Domain.HorizonTicks);
        bool bCandidateHasSafeEntry = true;
        for (const FTraversalElement& Element : Cluster.Elements)
        {
            if (!Element.bDynamic)
            {
                continue;
            }
            bCandidateHasSafeEntry = ApplyDynamicElement(
                Stage,
                Element,
                Witness,
                WorldHalf,
                Radius,
                Domain,
                CandidateSafe,
                ValidityScratch);
            if (!bCandidateHasSafeEntry)
            {
                break;
            }
        }
        if (!bCandidateHasSafeEntry)
        {
            continue;
        }

        for (int32 Tick = 0; Tick < Domain.HorizonTicks; ++Tick)
        {
            if (CandidateSafe[Tick] != 0 && GlobalSafe[Tick] == 0)
            {
                GlobalSafe[Tick] = 1;
                ++SafeEntryCount;
            }
        }
        if (SafeEntryCount == Domain.HorizonTicks)
        {
            break;
        }
    }

    Outcome.SafeWindowSeconds = LongestSafeRunTicks(GlobalSafe, !Domain.bCapped)
        * FixedStepSeconds;
    return Outcome;
}

TArray<FClusterOutcome> AuditRadius(
    const FRicocheyStageData& Stage,
    const FVector2D& WorldHalf,
    const float Radius)
{
    const TArray<FTraversalCluster> Clusters = BuildClusters(Stage, Radius);
    TArray<FClusterOutcome> Outcomes;
    Outcomes.Reserve(Clusters.Num());
    for (const FTraversalCluster& Cluster : Clusters)
    {
        Outcomes.Add(AuditCluster(Stage, Cluster, WorldHalf, Radius));
    }
    return Outcomes;
}

FString AuditLimitSuffix(const FClusterOutcome& Outcome)
{
    FString Suffix;
    if (Outcome.bPeriodCapped)
    {
        Suffix += FString::Printf(
            TEXT("; %.0fs joint-period cap audited linearly without endpoint wrap"),
            FRicocheyTraversalValidator::MaxJointPeriodTicks * FixedStepSeconds);
    }
    if (Outcome.bCandidateCapped)
    {
        Suffix += FString::Printf(
            TEXT("; witness set capped at %d deterministic candidates"),
            MaximumWitnessCandidates);
    }
    return Suffix;
}
}

FRicocheyPassabilityReport FRicocheyTraversalValidator::AuditStagePassability(
    const FRicocheyStageData& Stage,
    const FVector2D& WorldHalf)
{
    FRicocheyPassabilityReport Report;
    Report.AuditedGates = Stage.Gates.Num();
    Report.AuditedObstacles = Stage.Obstacles.Num();
    if (Report.AuditedGates + Report.AuditedObstacles == 0)
    {
        return Report;
    }

    const TArray<FClusterOutcome> HardOutcomes = AuditRadius(Stage, WorldHalf, HardRadius);
    const TArray<FClusterOutcome> ComfortOutcomes = AuditRadius(Stage, WorldHalf, ComfortRadius);
    Report.NarrowestHardWindowSeconds = TNumericLimits<float>::Max();
    Report.NarrowestComfortWindowSeconds = TNumericLimits<float>::Max();

    TSet<int64> HardFailedElements;
    TArray<FPendingIssue> PendingIssues;
    for (const FClusterOutcome& Outcome : HardOutcomes)
    {
        Report.NarrowestHardWindowSeconds = FMath::Min(
            Report.NarrowestHardWindowSeconds,
            Outcome.SafeWindowSeconds);
        if (Outcome.SafeWindowSeconds + KINDA_SMALL_NUMBER >= MinimumHardSafeWindow)
        {
            continue;
        }

        ++Report.HardFailures;
        for (const int64 Key : Outcome.ElementKeys)
        {
            HardFailedElements.Add(Key);
        }
        FPendingIssue& Pending = PendingIssues.AddDefaulted_GetRef();
        Pending.SortZ = Outcome.SortZ;
        Pending.Issue.ItemId = Outcome.ItemId;
        Pending.Issue.SafeWindowSeconds = Outcome.SafeWindowSeconds;
        Pending.Issue.bHardFailure = true;
        Pending.Issue.Message = FString::Printf(
            TEXT("%s keeps no common transverse witness for the %.3fs Z residence: "
                 "safe entry window %.3fs is below %.2fs%s"),
            *Outcome.Description,
            Outcome.ResidenceSeconds,
            Outcome.SafeWindowSeconds,
            MinimumHardSafeWindow,
            *AuditLimitSuffix(Outcome));
    }

    for (const FClusterOutcome& Outcome : ComfortOutcomes)
    {
        Report.NarrowestComfortWindowSeconds = FMath::Min(
            Report.NarrowestComfortWindowSeconds,
            Outcome.SafeWindowSeconds);
        if (Outcome.SafeWindowSeconds + KINDA_SMALL_NUMBER >= MinimumComfortSafeWindow)
        {
            continue;
        }

        bool bCoveredByHardFailure = false;
        for (const int64 Key : Outcome.ElementKeys)
        {
            bCoveredByHardFailure |= HardFailedElements.Contains(Key);
        }
        if (bCoveredByHardFailure)
        {
            continue;
        }

        ++Report.ComfortWarnings;
        FPendingIssue& Pending = PendingIssues.AddDefaulted_GetRef();
        Pending.SortZ = Outcome.SortZ;
        Pending.Issue.ItemId = Outcome.ItemId;
        Pending.Issue.SafeWindowSeconds = Outcome.SafeWindowSeconds;
        Pending.Issue.Message = FString::Printf(
            TEXT("%s offers only %.3fs with both corridor and geometry eroded by "
                 "the 104-unit comfort radius (minimum %.2fs, %.3fs Z residence%s)"),
            *Outcome.Description,
            Outcome.SafeWindowSeconds,
            MinimumComfortSafeWindow,
            Outcome.ResidenceSeconds,
            *AuditLimitSuffix(Outcome));
    }

    PendingIssues.Sort([](const FPendingIssue& A, const FPendingIssue& B)
    {
        if (A.SortZ != B.SortZ)
        {
            return A.SortZ < B.SortZ;
        }
        if (A.Issue.bHardFailure != B.Issue.bHardFailure)
        {
            return A.Issue.bHardFailure;
        }
        const int32 IdOrder = A.Issue.ItemId.Compare(B.Issue.ItemId, ESearchCase::CaseSensitive);
        if (IdOrder != 0)
        {
            return IdOrder < 0;
        }
        return A.Issue.Message.Compare(B.Issue.Message, ESearchCase::CaseSensitive) < 0;
    });
    Report.Issues.Reserve(PendingIssues.Num());
    for (FPendingIssue& Pending : PendingIssues)
    {
        Report.Issues.Add(MoveTemp(Pending.Issue));
    }
    return Report;
}
