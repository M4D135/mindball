#include "RicocheyGateGeometry.h"

#include "Algo/Reverse.h"
#include "Components/SceneComponent.h"
#include "GameFramework/Actor.h"
#include "UObject/UObjectGlobals.h"

namespace
{
constexpr int32 FaceContourPoints = 64;
constexpr int32 FaceFillBands = 18;
// The sleeve must share the exact cut contour or the neon edge exposes gaps.
constexpr int32 SleeveContourPoints = FaceContourPoints;
constexpr int32 AabbContourPoints = 12;
constexpr float MinimumFaceSpan = 0.5f;
constexpr float MinimumSleeveSpan = 6.0f;
constexpr float WallEdgeEpsilon = 3.0f;
constexpr float ScanlineInset = 0.02f;
constexpr float UVScale = 0.01f;
constexpr double MinimumPolygonArea = 0.0001;

using FPolygon2D = TArray<FVector2D>;

struct FOpeningGeometry
{
    FRicocheyHoleData Hole;
    FVector2D HalfSize = FVector2D::ZeroVector;
    FVector2D AabbHalfSize = FVector2D::ZeroVector;
    FPolygon2D FaceContour;
    bool bAxisAlignedRectangle = false;
};

double Cross2D(const FVector2D& A, const FVector2D& B)
{
    return static_cast<double>(A.X) * static_cast<double>(B.Y)
        - static_cast<double>(A.Y) * static_cast<double>(B.X);
}

double SignedAreaTwice(const FPolygon2D& Polygon)
{
    double Area = 0.0;
    for (int32 Index = 0; Index < Polygon.Num(); ++Index)
    {
        Area += Cross2D(Polygon[Index], Polygon[(Index + 1) % Polygon.Num()]);
    }
    return Area;
}

bool HasUsableArea(const FPolygon2D& Polygon)
{
    return Polygon.Num() >= 3 && FMath::Abs(SignedAreaTwice(Polygon)) > MinimumPolygonArea * 2.0;
}

FPolygon2D CleanPolygon(const FPolygon2D& Polygon)
{
    FPolygon2D Clean;
    Clean.Reserve(Polygon.Num());
    for (const FVector2D& Point : Polygon)
    {
        if (Clean.IsEmpty() || !Point.Equals(Clean.Last(), UE_KINDA_SMALL_NUMBER))
        {
            Clean.Add(Point);
        }
    }
    if (Clean.Num() > 1 && Clean[0].Equals(Clean.Last(), UE_KINDA_SMALL_NUMBER))
    {
        Clean.Pop();
    }

    bool bRemovedPoint = true;
    while (bRemovedPoint && Clean.Num() >= 3)
    {
        bRemovedPoint = false;
        for (int32 Index = 0; Index < Clean.Num(); ++Index)
        {
            const FVector2D& Previous = Clean[(Index + Clean.Num() - 1) % Clean.Num()];
            const FVector2D& Current = Clean[Index];
            const FVector2D& Next = Clean[(Index + 1) % Clean.Num()];
            if (FMath::Abs(Cross2D(Current - Previous, Next - Current)) <= MinimumPolygonArea)
            {
                Clean.RemoveAt(Index);
                bRemovedPoint = true;
                break;
            }
        }
    }
    return Clean;
}

FPolygon2D RectanglePolygon(const float Left, const float Right, const float Top, const float Bottom)
{
    return {
        FVector2D(Left, Top),
        FVector2D(Right, Top),
        FVector2D(Right, Bottom),
        FVector2D(Left, Bottom),
    };
}

bool IsRound(const FRicocheyHoleData& Hole)
{
    return Hole.Shape.Equals(TEXT("round"), ESearchCase::IgnoreCase)
        || Hole.Shape.Equals(TEXT("circle"), ESearchCase::IgnoreCase)
        || Hole.Shape.Equals(TEXT("ellipse"), ESearchCase::IgnoreCase);
}

bool IsTriangle(const FRicocheyHoleData& Hole)
{
    return Hole.Shape.Equals(TEXT("triangle"), ESearchCase::IgnoreCase);
}

bool IsDiamond(const FRicocheyHoleData& Hole)
{
    return Hole.Shape.Equals(TEXT("losange"), ESearchCase::IgnoreCase)
        || Hole.Shape.Equals(TEXT("diamond"), ESearchCase::IgnoreCase);
}

bool IsExplicitRectangle(const FRicocheyHoleData& Hole)
{
    return Hole.Shape.IsEmpty() || Hole.Shape.Equals(TEXT("rect"), ESearchCase::IgnoreCase)
        || Hole.Shape.Equals(TEXT("rectangle"), ESearchCase::IgnoreCase);
}

FPolygon2D OpeningPolygon(const FRicocheyHoleData& Hole, const int32 PointBudget)
{
    const float HalfWidth = FMath::Max(0.0f, Hole.Width * 0.5f);
    const float HalfHeight = FMath::Max(0.0f, Hole.Height * 0.5f);
    if (HalfWidth <= UE_KINDA_SMALL_NUMBER || HalfHeight <= UE_KINDA_SMALL_NUMBER)
    {
        return {};
    }

    FPolygon2D Points;
    if (IsRound(Hole))
    {
        const int32 Count = FMath::Max(3, PointBudget);
        Points.Reserve(Count);
        for (int32 Index = 0; Index < Count; ++Index)
        {
            const float Angle = 2.0f * PI * static_cast<float>(Index) / static_cast<float>(Count);
            Points.Add(FVector2D(
                Hole.X + FMath::Cos(Angle) * HalfWidth,
                Hole.Y + FMath::Sin(Angle) * HalfHeight));
        }
    }
    else
    {
        FPolygon2D Corners;
        if (IsTriangle(Hole))
        {
            Corners = {
                FVector2D(Hole.X, Hole.Y - HalfHeight),
                FVector2D(Hole.X + HalfWidth, Hole.Y + HalfHeight),
                FVector2D(Hole.X - HalfWidth, Hole.Y + HalfHeight),
            };
        }
        else if (IsDiamond(Hole))
        {
            Corners = {
                FVector2D(Hole.X, Hole.Y - HalfHeight),
                FVector2D(Hole.X + HalfWidth, Hole.Y),
                FVector2D(Hole.X, Hole.Y + HalfHeight),
                FVector2D(Hole.X - HalfWidth, Hole.Y),
            };
        }
        else
        {
            Corners = RectanglePolygon(
                Hole.X - HalfWidth,
                Hole.X + HalfWidth,
                Hole.Y - HalfHeight,
                Hole.Y + HalfHeight);
            if (FMath::IsNearlyZero(Hole.Rotation))
            {
                return Corners;
            }
        }

        // Matches Level.opening_polygon: corners are always retained and each
        // straight edge receives an equal number of samples.
        const int32 PointsPerEdge = FMath::Max(
            1,
            FMath::CeilToInt(static_cast<float>(PointBudget) / static_cast<float>(Corners.Num())));
        Points.Reserve(PointsPerEdge * Corners.Num());
        for (int32 EdgeIndex = 0; EdgeIndex < Corners.Num(); ++EdgeIndex)
        {
            const FVector2D A = Corners[EdgeIndex];
            const FVector2D B = Corners[(EdgeIndex + 1) % Corners.Num()];
            for (int32 PointIndex = 0; PointIndex < PointsPerEdge; ++PointIndex)
            {
                Points.Add(FMath::Lerp(
                    A,
                    B,
                    static_cast<float>(PointIndex) / static_cast<float>(PointsPerEdge)));
            }
        }
    }

    if (!FMath::IsNearlyZero(Hole.Rotation))
    {
        const FVector2D Center(Hole.X, Hole.Y);
        for (FVector2D& Point : Points)
        {
            Point = Center + (Point - Center).GetRotated(Hole.Rotation);
        }
    }
    return Points;
}

FVector2D OpeningAabbHalfSize(const FRicocheyHoleData& Hole)
{
    const FVector2D HalfSize(
        FMath::Max(0.0f, Hole.Width * 0.5f),
        FMath::Max(0.0f, Hole.Height * 0.5f));
    if (FMath::IsNearlyZero(Hole.Rotation))
    {
        return HalfSize;
    }

    // Level.opening_aabb intentionally derives a rotated AABB from a 12-point
    // contour. The 1-unit seed is preserved for parity with the Godot code.
    FVector2D Extent(1.0f, 1.0f);
    for (const FVector2D& Point : OpeningPolygon(Hole, AabbContourPoints))
    {
        Extent.X = FMath::Max(Extent.X, FMath::Abs(Point.X - Hole.X));
        Extent.Y = FMath::Max(Extent.Y, FMath::Abs(Point.Y - Hole.Y));
    }
    return Extent;
}

bool OpeningXRange(const FPolygon2D& Polygon, const float Y, FVector2D& OutRange)
{
    float MinimumX = TNumericLimits<float>::Max();
    float MaximumX = -TNumericLimits<float>::Max();
    for (int32 Index = 0; Index < Polygon.Num(); ++Index)
    {
        const FVector2D A = Polygon[Index];
        const FVector2D B = Polygon[(Index + 1) % Polygon.Num()];
        if (!((A.Y <= Y && B.Y >= Y) || (A.Y >= Y && B.Y <= Y)))
        {
            continue;
        }

        const float DeltaY = B.Y - A.Y;
        if (FMath::Abs(DeltaY) < 0.0001f)
        {
            MinimumX = FMath::Min(MinimumX, FMath::Min(A.X, B.X));
            MaximumX = FMath::Max(MaximumX, FMath::Max(A.X, B.X));
        }
        else
        {
            const float Alpha = FMath::Clamp((Y - A.Y) / DeltaY, 0.0f, 1.0f);
            const float X = FMath::Lerp(A.X, B.X, Alpha);
            MinimumX = FMath::Min(MinimumX, X);
            MaximumX = FMath::Max(MaximumX, X);
        }
    }

    if (MinimumX == TNumericLimits<float>::Max())
    {
        return false;
    }
    OutRange = FVector2D(MinimumX, MaximumX);
    return true;
}

FPolygon2D ClipHalfPlane(
    const FPolygon2D& Polygon,
    const FVector2D& EdgeStart,
    const FVector2D& EdgeEnd,
    const double Orientation,
    const bool bKeepInside)
{
    FPolygon2D Output;
    if (Polygon.IsEmpty())
    {
        return Output;
    }

    const FVector2D Edge = EdgeEnd - EdgeStart;
    auto Score = [&Edge, &EdgeStart, Orientation](const FVector2D& Point)
    {
        return Cross2D(Edge, Point - EdgeStart) * Orientation;
    };
    auto IsKept = [bKeepInside](const double Value)
    {
        return bKeepInside ? Value >= -UE_DOUBLE_KINDA_SMALL_NUMBER : Value <= UE_DOUBLE_KINDA_SMALL_NUMBER;
    };

    FVector2D Previous = Polygon.Last();
    double PreviousScore = Score(Previous);
    bool bPreviousKept = IsKept(PreviousScore);
    for (const FVector2D& Current : Polygon)
    {
        const double CurrentScore = Score(Current);
        const bool bCurrentKept = IsKept(CurrentScore);
        if (bCurrentKept != bPreviousKept)
        {
            const double Denominator = PreviousScore - CurrentScore;
            if (FMath::Abs(Denominator) > UE_DOUBLE_SMALL_NUMBER)
            {
                const double Alpha = FMath::Clamp(PreviousScore / Denominator, 0.0, 1.0);
                Output.Add(FMath::Lerp(Previous, Current, Alpha));
            }
        }
        if (bCurrentKept)
        {
            Output.Add(Current);
        }
        Previous = Current;
        PreviousScore = CurrentScore;
        bPreviousKept = bCurrentKept;
    }
    return CleanPolygon(Output);
}

FPolygon2D IntersectConvex(const FPolygon2D& Subject, const FPolygon2D& ConvexClip)
{
    FPolygon2D Result = CleanPolygon(Subject);
    if (!HasUsableArea(Result) || !HasUsableArea(ConvexClip))
    {
        return {};
    }

    const double Orientation = SignedAreaTwice(ConvexClip) >= 0.0 ? 1.0 : -1.0;
    for (int32 EdgeIndex = 0; EdgeIndex < ConvexClip.Num() && !Result.IsEmpty(); ++EdgeIndex)
    {
        Result = ClipHalfPlane(
            Result,
            ConvexClip[EdgeIndex],
            ConvexClip[(EdgeIndex + 1) % ConvexClip.Num()],
            Orientation,
            true);
    }
    return HasUsableArea(Result) ? Result : FPolygon2D{};
}

TArray<FPolygon2D> SubtractConvex(const FPolygon2D& Subject, const FPolygon2D& ConvexMask)
{
    TArray<FPolygon2D> Result;
    if (!HasUsableArea(Subject))
    {
        return Result;
    }
    if (!HasUsableArea(ConvexMask))
    {
        Result.Add(Subject);
        return Result;
    }

    const double Orientation = SignedAreaTwice(ConvexMask) >= 0.0 ? 1.0 : -1.0;
    TArray<FPolygon2D> Candidates;
    Candidates.Add(Subject);
    for (int32 EdgeIndex = 0; EdgeIndex < ConvexMask.Num() && !Candidates.IsEmpty(); ++EdgeIndex)
    {
        TArray<FPolygon2D> NextCandidates;
        const FVector2D EdgeStart = ConvexMask[EdgeIndex];
        const FVector2D EdgeEnd = ConvexMask[(EdgeIndex + 1) % ConvexMask.Num()];
        for (const FPolygon2D& Candidate : Candidates)
        {
            FPolygon2D Outside = ClipHalfPlane(
                Candidate,
                EdgeStart,
                EdgeEnd,
                Orientation,
                false);
            if (HasUsableArea(Outside))
            {
                Result.Add(MoveTemp(Outside));
            }

            FPolygon2D Inside = ClipHalfPlane(
                Candidate,
                EdgeStart,
                EdgeEnd,
                Orientation,
                true);
            if (HasUsableArea(Inside))
            {
                NextCandidates.Add(MoveTemp(Inside));
            }
        }
        Candidates = MoveTemp(NextCandidates);
    }
    // Candidates now contain Subject intersect ConvexMask and are discarded.
    return Result;
}

void SubtractMask(TArray<FPolygon2D>& Pieces, const FPolygon2D& Mask)
{
    if (!HasUsableArea(Mask) || Pieces.IsEmpty())
    {
        return;
    }

    TArray<FPolygon2D> Result;
    for (const FPolygon2D& Piece : Pieces)
    {
        Result.Append(SubtractConvex(Piece, Mask));
    }
    Pieces = MoveTemp(Result);
}

FVector ToUnrealPosition(const FVector2D& Point, const float Depth)
{
    return FVector(Depth, Point.X, -Point.Y);
}

void AppendPlanarPolygon(
    FRicocheyGateMeshData& Mesh,
    const FPolygon2D& SourcePolygon,
    const float Depth,
    const FVector& Normal,
    const FVector2D& UVOrigin,
    const bool bReverseWinding)
{
    FPolygon2D Polygon = CleanPolygon(SourcePolygon);
    if (!HasUsableArea(Polygon))
    {
        return;
    }
    if (SignedAreaTwice(Polygon) < 0.0)
    {
        Algo::Reverse(Polygon);
    }
    if (bReverseWinding)
    {
        Algo::Reverse(Polygon);
    }

    const int32 BaseVertex = Mesh.Vertices.Num();
    for (const FVector2D& Point : Polygon)
    {
        Mesh.Vertices.Add(ToUnrealPosition(Point, Depth));
        Mesh.Normals.Add(Normal);
        Mesh.UV0.Add((Point - UVOrigin) * UVScale);
        Mesh.Tangents.Emplace(FVector(0.0, 1.0, 0.0), false);
    }
    for (int32 Index = 1; Index + 1 < Polygon.Num(); ++Index)
    {
        Mesh.Triangles.Add(BaseVertex);
        Mesh.Triangles.Add(BaseVertex + Index);
        Mesh.Triangles.Add(BaseVertex + Index + 1);
    }
}

void AppendBothFaces(
    FRicocheyGateMeshData& Mesh,
    const FPolygon2D& Polygon,
    const float Thickness,
    const FVector2D& UVOrigin)
{
    AppendPlanarPolygon(Mesh, Polygon, 0.0f, FVector(-1.0, 0.0, 0.0), UVOrigin, false);
    AppendPlanarPolygon(Mesh, Polygon, Thickness, FVector(1.0, 0.0, 0.0), UVOrigin, true);
}

void AppendMaskedFacePatch(
    FRicocheyGateMeshData& Mesh,
    const FPolygon2D& Patch,
    const FPolygon2D& WallPolygon,
    const TArray<FPolygon2D>& OpeningMasks,
    const TArray<FPolygon2D>& AdditionalMasks,
    const float Thickness,
    const FVector2D& UVOrigin)
{
    FPolygon2D Clipped = IntersectConvex(Patch, WallPolygon);
    if (!HasUsableArea(Clipped))
    {
        return;
    }

    TArray<FPolygon2D> Pieces;
    Pieces.Add(MoveTemp(Clipped));
    for (const FPolygon2D& Mask : OpeningMasks)
    {
        SubtractMask(Pieces, Mask);
    }
    for (const FPolygon2D& Mask : AdditionalMasks)
    {
        SubtractMask(Pieces, Mask);
    }
    for (const FPolygon2D& Piece : Pieces)
    {
        AppendBothFaces(Mesh, Piece, Thickness, UVOrigin);
    }
}

void AppendSleeveQuad(
    FRicocheyGateMeshData& Mesh,
    const FVector2D& A,
    const FVector2D& B,
    const float Thickness)
{
    const float EdgeLength = FVector2D::Distance(A, B);
    if (EdgeLength <= UE_KINDA_SMALL_NUMBER)
    {
        return;
    }

    const FVector P0 = ToUnrealPosition(A, 0.0f);
    const FVector P1 = ToUnrealPosition(B, 0.0f);
    const FVector P2 = ToUnrealPosition(B, Thickness);
    const FVector P3 = ToUnrealPosition(A, Thickness);
    const FVector Normal = FVector::CrossProduct(P1 - P0, P2 - P0).GetSafeNormal();
    const FVector Tangent = (P1 - P0).GetSafeNormal();
    if (Normal.IsNearlyZero() || Tangent.IsNearlyZero())
    {
        return;
    }

    const int32 BaseVertex = Mesh.Vertices.Num();
    Mesh.Vertices.Append({P0, P1, P2, P3});
    Mesh.Triangles.Append({
        BaseVertex,
        BaseVertex + 1,
        BaseVertex + 2,
        BaseVertex,
        BaseVertex + 2,
        BaseVertex + 3,
    });
    Mesh.Normals.Append({Normal, Normal, Normal, Normal});
    Mesh.UV0.Append({
        FVector2D(0.0f, 0.0f),
        FVector2D(EdgeLength * UVScale, 0.0f),
        FVector2D(EdgeLength * UVScale, Thickness * UVScale),
        FVector2D(0.0f, Thickness * UVScale),
    });
    Mesh.Tangents.Emplace(Tangent, false);
    Mesh.Tangents.Emplace(Tangent, false);
    Mesh.Tangents.Emplace(Tangent, false);
    Mesh.Tangents.Emplace(Tangent, false);
}

bool IsFinitePoint(const FVector2D& Point)
{
    return FMath::IsFinite(Point.X) && FMath::IsFinite(Point.Y);
}
}

void FRicocheyGateMeshData::Reset()
{
    Vertices.Reset();
    Triangles.Reset();
    Normals.Reset();
    UV0.Reset();
    Tangents.Reset();
}

bool FRicocheyGateMeshData::IsConsistent() const
{
    if (Vertices.IsEmpty()
        || Vertices.Num() != Normals.Num()
        || Vertices.Num() != UV0.Num()
        || Vertices.Num() != Tangents.Num()
        || Triangles.IsEmpty()
        || Triangles.Num() % 3 != 0)
    {
        return false;
    }
    for (const int32 VertexIndex : Triangles)
    {
        if (!Vertices.IsValidIndex(VertexIndex))
        {
            return false;
        }
    }
    return true;
}

bool FRicocheyGateGeometry::BuildWallMesh(
    const FBox2D& WallBounds,
    const float Thickness,
    const TArray<FRicocheyHoleData>& EvaluatedHoles,
    FRicocheyGateMeshData& OutMesh)
{
    OutMesh.Reset();
    if (!WallBounds.bIsValid
        || !IsFinitePoint(WallBounds.Min)
        || !IsFinitePoint(WallBounds.Max)
        || !FMath::IsFinite(Thickness)
        || WallBounds.Max.X - WallBounds.Min.X <= MinimumFaceSpan
        || WallBounds.Max.Y - WallBounds.Min.Y <= MinimumFaceSpan)
    {
        return false;
    }

    const float SlabThickness = FMath::Clamp(Thickness, MinimumThickness, MaximumThickness);
    const FPolygon2D WallPolygon = RectanglePolygon(
        WallBounds.Min.X,
        WallBounds.Max.X,
        WallBounds.Min.Y,
        WallBounds.Max.Y);

    TArray<FOpeningGeometry> Openings;
    Openings.Reserve(EvaluatedHoles.Num());
    TArray<FPolygon2D> OpeningMasks;
    OpeningMasks.Reserve(EvaluatedHoles.Num());
    TArray<float> YBreaks = {WallBounds.Min.Y, WallBounds.Max.Y};
    for (const FRicocheyHoleData& Hole : EvaluatedHoles)
    {
        if (!FMath::IsFinite(Hole.X)
            || !FMath::IsFinite(Hole.Y)
            || !FMath::IsFinite(Hole.Width)
            || !FMath::IsFinite(Hole.Height)
            || !FMath::IsFinite(Hole.Rotation))
        {
            continue;
        }

        FOpeningGeometry Opening;
        Opening.Hole = Hole;
        Opening.HalfSize = FVector2D(
            FMath::Max(0.0f, Hole.Width * 0.5f),
            FMath::Max(0.0f, Hole.Height * 0.5f));
        if (Opening.HalfSize.X <= UE_KINDA_SMALL_NUMBER
            || Opening.HalfSize.Y <= UE_KINDA_SMALL_NUMBER)
        {
            continue;
        }
        Opening.AabbHalfSize = OpeningAabbHalfSize(Hole);
        Opening.FaceContour = OpeningPolygon(Hole, FaceContourPoints);
        if (!HasUsableArea(Opening.FaceContour))
        {
            continue;
        }
        Opening.bAxisAlignedRectangle = IsExplicitRectangle(Hole)
            && FMath::IsNearlyZero(Hole.Rotation);

        YBreaks.Add(FMath::Clamp(
            Hole.Y - Opening.AabbHalfSize.Y,
            WallBounds.Min.Y,
            WallBounds.Max.Y));
        YBreaks.Add(FMath::Clamp(
            Hole.Y + Opening.AabbHalfSize.Y,
            WallBounds.Min.Y,
            WallBounds.Max.Y));
        OpeningMasks.Add(Opening.FaceContour);
        Openings.Add(MoveTemp(Opening));
    }

    YBreaks.Sort();
    const TArray<FPolygon2D> NoAdditionalMasks;
    for (int32 BandIndex = 0; BandIndex + 1 < YBreaks.Num(); ++BandIndex)
    {
        const float Y0 = YBreaks[BandIndex];
        const float Y1 = YBreaks[BandIndex + 1];
        if (Y1 - Y0 < MinimumFaceSpan)
        {
            continue;
        }

        const float MidY = (Y0 + Y1) * 0.5f;
        TArray<FVector2D> Covers;
        Covers.Reserve(Openings.Num());
        for (const FOpeningGeometry& Opening : Openings)
        {
            if (Opening.Hole.Y - Opening.AabbHalfSize.Y <= MidY
                && Opening.Hole.Y + Opening.AabbHalfSize.Y >= MidY)
            {
                Covers.Add(FVector2D(
                    FMath::Clamp(
                        Opening.Hole.X - Opening.AabbHalfSize.X,
                        WallBounds.Min.X,
                        WallBounds.Max.X),
                    FMath::Clamp(
                        Opening.Hole.X + Opening.AabbHalfSize.X,
                        WallBounds.Min.X,
                        WallBounds.Max.X)));
            }
        }
        Covers.Sort([](const FVector2D& A, const FVector2D& B)
        {
            return A.X < B.X;
        });

        float Cursor = WallBounds.Min.X;
        for (const FVector2D& Cover : Covers)
        {
            if (Cover.X > Cursor + MinimumFaceSpan)
            {
                AppendMaskedFacePatch(
                    OutMesh,
                    RectanglePolygon(Cursor, Cover.X, Y0, Y1),
                    WallPolygon,
                    OpeningMasks,
                    NoAdditionalMasks,
                    SlabThickness,
                    WallBounds.Min);
            }
            Cursor = FMath::Max(Cursor, Cover.Y);
        }
        if (WallBounds.Max.X > Cursor + MinimumFaceSpan)
        {
            AppendMaskedFacePatch(
                OutMesh,
                RectanglePolygon(Cursor, WallBounds.Max.X, Y0, Y1),
                WallPolygon,
                OpeningMasks,
                NoAdditionalMasks,
                SlabThickness,
                WallBounds.Min);
        }
    }

    // The AABB pass above removes shaped openings as rectangles. Restore the
    // AABB-minus-shape area with the same 18 scanline trapezoid bands and
    // 24-point contour used by main3d.gd. Masks preserve the true union when
    // openings or their AABBs overlap.
    TArray<FPolygon2D> EarlierAabbMasks;
    EarlierAabbMasks.Reserve(Openings.Num());
    for (const FOpeningGeometry& Opening : Openings)
    {
        const float AabbLeft = Opening.Hole.X - Opening.AabbHalfSize.X;
        const float AabbRight = Opening.Hole.X + Opening.AabbHalfSize.X;
        const float AabbTop = Opening.Hole.Y - Opening.AabbHalfSize.Y;
        const float AabbBottom = Opening.Hole.Y + Opening.AabbHalfSize.Y;
        const FPolygon2D OpeningAabb = RectanglePolygon(AabbLeft, AabbRight, AabbTop, AabbBottom);

        if (!Opening.bAxisAlignedRectangle)
        {
            for (int32 BandIndex = 0; BandIndex < FaceFillBands; ++BandIndex)
            {
                const float Y0 = FMath::Lerp(
                    AabbTop,
                    AabbBottom,
                    static_cast<float>(BandIndex) / static_cast<float>(FaceFillBands));
                const float Y1 = FMath::Lerp(
                    AabbTop,
                    AabbBottom,
                    static_cast<float>(BandIndex + 1) / static_cast<float>(FaceFillBands));
                FVector2D Range0;
                FVector2D Range1;
                const bool bHasRange0 = OpeningXRange(Opening.FaceContour, Y0 + ScanlineInset, Range0);
                const bool bHasRange1 = OpeningXRange(Opening.FaceContour, Y1 - ScanlineInset, Range1);

                if (!bHasRange0 && !bHasRange1)
                {
                    AppendMaskedFacePatch(
                        OutMesh,
                        RectanglePolygon(AabbLeft, AabbRight, Y0, Y1),
                        WallPolygon,
                        OpeningMasks,
                        EarlierAabbMasks,
                        SlabThickness,
                        WallBounds.Min);
                    continue;
                }

                if (!bHasRange0)
                {
                    Range0 = Range1;
                }
                if (!bHasRange1)
                {
                    Range1 = Range0;
                }
                if (FMath::Min(Range0.X, Range1.X) > AabbLeft + MinimumFaceSpan)
                {
                    AppendMaskedFacePatch(
                        OutMesh,
                        {
                            FVector2D(AabbLeft, Y0),
                            FVector2D(Range0.X, Y0),
                            FVector2D(Range1.X, Y1),
                            FVector2D(AabbLeft, Y1),
                        },
                        WallPolygon,
                        OpeningMasks,
                        EarlierAabbMasks,
                        SlabThickness,
                        WallBounds.Min);
                }
                if (FMath::Max(Range0.Y, Range1.Y) < AabbRight - MinimumFaceSpan)
                {
                    AppendMaskedFacePatch(
                        OutMesh,
                        {
                            FVector2D(Range0.Y, Y0),
                            FVector2D(AabbRight, Y0),
                            FVector2D(AabbRight, Y1),
                            FVector2D(Range1.Y, Y1),
                        },
                        WallPolygon,
                        OpeningMasks,
                        EarlierAabbMasks,
                        SlabThickness,
                        WallBounds.Min);
                }
            }
        }
        EarlierAabbMasks.Add(OpeningAabb);
    }

    for (const FOpeningGeometry& Opening : Openings)
    {
        const float Left = FMath::Max(WallBounds.Min.X, Opening.Hole.X - Opening.HalfSize.X);
        const float Right = FMath::Min(WallBounds.Max.X, Opening.Hole.X + Opening.HalfSize.X);
        const float Top = FMath::Max(WallBounds.Min.Y, Opening.Hole.Y - Opening.HalfSize.Y);
        const float Bottom = FMath::Min(WallBounds.Max.Y, Opening.Hole.Y + Opening.HalfSize.Y);
        if (Right - Left <= MinimumSleeveSpan || Bottom - Top <= MinimumSleeveSpan)
        {
            continue;
        }

        if (!Opening.bAxisAlignedRectangle)
        {
            const FPolygon2D SleeveContour = OpeningPolygon(Opening.Hole, SleeveContourPoints);
            for (int32 PointIndex = 0; PointIndex < SleeveContour.Num(); ++PointIndex)
            {
                AppendSleeveQuad(
                    OutMesh,
                    SleeveContour[PointIndex],
                    SleeveContour[(PointIndex + 1) % SleeveContour.Num()],
                    SlabThickness);
            }
            continue;
        }

        // Exact four-edge rectangle, with the Godot edge suppression retained
        // when an opening is flush with the outer wall boundary.
        const FPolygon2D Rectangle = RectanglePolygon(Left, Right, Top, Bottom);
        for (int32 EdgeIndex = 0; EdgeIndex < Rectangle.Num(); ++EdgeIndex)
        {
            const bool bAtOuterEdge = (EdgeIndex == 0 && Top <= WallBounds.Min.Y + WallEdgeEpsilon)
                || (EdgeIndex == 1 && Right >= WallBounds.Max.X - WallEdgeEpsilon)
                || (EdgeIndex == 2 && Bottom >= WallBounds.Max.Y - WallEdgeEpsilon)
                || (EdgeIndex == 3 && Left <= WallBounds.Min.X + WallEdgeEpsilon);
            if (!bAtOuterEdge)
            {
                AppendSleeveQuad(
                    OutMesh,
                    Rectangle[EdgeIndex],
                    Rectangle[(EdgeIndex + 1) % Rectangle.Num()],
                    SlabThickness);
            }
        }
    }

    if (!OutMesh.IsConsistent())
    {
        OutMesh.Reset();
        return false;
    }
    return true;
}

UProceduralMeshComponent* FRicocheyGateGeometry::CreateWallComponent(
    AActor* Owner,
    USceneComponent* AttachParent,
    const FName ComponentName)
{
    if (!IsValid(Owner))
    {
        return nullptr;
    }

    const FName BaseName = ComponentName.IsNone() ? FName(TEXT("RicocheyGateMesh")) : ComponentName;
    const FName UniqueName = MakeUniqueObjectName(
        Owner,
        UProceduralMeshComponent::StaticClass(),
        BaseName);
    UProceduralMeshComponent* Component = NewObject<UProceduralMeshComponent>(Owner, UniqueName);
    if (Component == nullptr)
    {
        return nullptr;
    }

    Component->SetMobility(EComponentMobility::Movable);
    // This visual mesh never creates physics collision; async cooking only
    // added an avoidable frame of latency when a dynamic opening rebuilt.
    Component->bUseAsyncCooking = false;
    if (USceneComponent* Parent = AttachParent != nullptr ? AttachParent : Owner->GetRootComponent())
    {
        Component->SetupAttachment(Parent);
    }
    Owner->AddInstanceComponent(Component);
    Component->RegisterComponent();
    return Component;
}

bool FRicocheyGateGeometry::UpdateWallComponent(
    UProceduralMeshComponent* Component,
    const int32 SectionIndex,
    const FBox2D& WallBounds,
    const float Thickness,
    const TArray<FRicocheyHoleData>& EvaluatedHoles,
    const bool bCreateCollision)
{
    if (!IsValid(Component) || SectionIndex < 0)
    {
        return false;
    }

    FRicocheyGateMeshData Mesh;
    if (!BuildWallMesh(WallBounds, Thickness, EvaluatedHoles, Mesh))
    {
        Component->ClearMeshSection(SectionIndex);
        return false;
    }

    TArray<FLinearColor> VertexColors;
    Component->CreateMeshSection_LinearColor(
        SectionIndex,
        Mesh.Vertices,
        Mesh.Triangles,
        Mesh.Normals,
        Mesh.UV0,
        VertexColors,
        Mesh.Tangents,
        bCreateCollision);
    return true;
}
