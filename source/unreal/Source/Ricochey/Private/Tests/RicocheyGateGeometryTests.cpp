#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "RicocheyGateGeometry.h"

namespace
{
double Cross2D(const FVector2D& A, const FVector2D& B)
{
    return static_cast<double>(A.X) * static_cast<double>(B.Y)
        - static_cast<double>(A.Y) * static_cast<double>(B.X);
}

bool TriangleContains(
    const FVector2D& Point,
    const FVector2D& A,
    const FVector2D& B,
    const FVector2D& C)
{
    const double C0 = Cross2D(B - A, Point - A);
    const double C1 = Cross2D(C - B, Point - B);
    const double C2 = Cross2D(A - C, Point - C);
    constexpr double Epsilon = 0.001;
    const bool bHasNegative = C0 < -Epsilon || C1 < -Epsilon || C2 < -Epsilon;
    const bool bHasPositive = C0 > Epsilon || C1 > Epsilon || C2 > Epsilon;
    return !(bHasNegative && bHasPositive);
}

FVector2D ToLevelPoint(const FVector& Position)
{
    return FVector2D(Position.Y, -Position.Z);
}

bool FrontFaceCoversPoint(const FRicocheyGateMeshData& Mesh, const FVector2D& Point)
{
    for (int32 Triangle = 0; Triangle + 2 < Mesh.Triangles.Num(); Triangle += 3)
    {
        const FVector& A3 = Mesh.Vertices[Mesh.Triangles[Triangle]];
        const FVector& B3 = Mesh.Vertices[Mesh.Triangles[Triangle + 1]];
        const FVector& C3 = Mesh.Vertices[Mesh.Triangles[Triangle + 2]];
        if (!FMath::IsNearlyZero(A3.X, 0.01f)
            || !FMath::IsNearlyZero(B3.X, 0.01f)
            || !FMath::IsNearlyZero(C3.X, 0.01f))
        {
            continue;
        }
        if (TriangleContains(Point, ToLevelPoint(A3), ToLevelPoint(B3), ToLevelPoint(C3)))
        {
            return true;
        }
    }
    return false;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRicocheyGateGeometryTest,
    "Ricochey.Rendering.GateGeometry",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheyGateGeometryTest::RunTest(const FString& Parameters)
{
    const FBox2D Bounds(FVector2D(-360.0f, -480.0f), FVector2D(360.0f, 480.0f));

    FRicocheyGateMeshData Solid;
    TestTrue(TEXT("A solid wall tessellates"),
        FRicocheyGateGeometry::BuildWallMesh(Bounds, 180.0f, {}, Solid));
    TestTrue(TEXT("A solid wall covers its centre"),
        FrontFaceCoversPoint(Solid, FVector2D::ZeroVector));

    FRicocheyHoleData Rectangle;
    Rectangle.Shape = TEXT("rect");
    Rectangle.Width = 300.0f;
    Rectangle.Height = 280.0f;
    FRicocheyGateMeshData RectangularOpening;
    TestTrue(TEXT("A rectangular opening tessellates"),
        FRicocheyGateGeometry::BuildWallMesh(Bounds, 650.0f, {Rectangle}, RectangularOpening));
    TestTrue(TEXT("Generated arrays remain consistent"), RectangularOpening.IsConsistent());
    TestFalse(TEXT("The rectangular opening centre is empty"),
        FrontFaceCoversPoint(RectangularOpening, FVector2D::ZeroVector));
    TestTrue(TEXT("The wall remains present beside the rectangular opening"),
        FrontFaceCoversPoint(RectangularOpening, FVector2D(260.0f, 0.0f)));

    float MaximumDepth = 0.0f;
    for (const FVector& Vertex : RectangularOpening.Vertices)
    {
        MaximumDepth = FMath::Max(MaximumDepth, static_cast<float>(Vertex.X));
    }
    TestTrue(TEXT("The requested 650-unit sleeve depth is preserved"),
        FMath::IsNearlyEqual(MaximumDepth, 650.0f, 0.01f));

    FRicocheyHoleData Triangle;
    Triangle.Shape = TEXT("triangle");
    Triangle.X = -120.0f;
    Triangle.Y = 80.0f;
    Triangle.Width = 420.0f;
    Triangle.Height = 380.0f;
    Triangle.Rotation = 17.0f;
    FRicocheyHoleData Round;
    Round.Shape = TEXT("round");
    Round.X = 170.0f;
    Round.Y = -120.0f;
    Round.Width = 260.0f;
    Round.Height = 300.0f;
    FRicocheyGateMeshData ShapedOpenings;
    TestTrue(TEXT("Overlapping shaped openings tessellate"),
        FRicocheyGateGeometry::BuildWallMesh(Bounds, 900.0f, {Triangle, Round}, ShapedOpenings));
    TestFalse(TEXT("The triangle pass centre remains empty"),
        FrontFaceCoversPoint(ShapedOpenings, FRicocheyLevelPack::OpeningPassCenter(Triangle)));
    TestFalse(TEXT("The round pass centre remains empty"),
        FrontFaceCoversPoint(ShapedOpenings, FRicocheyLevelPack::OpeningPassCenter(Round)));

    MaximumDepth = 0.0f;
    for (const FVector& Vertex : ShapedOpenings.Vertices)
    {
        MaximumDepth = FMath::Max(MaximumDepth, static_cast<float>(Vertex.X));
    }
    TestTrue(TEXT("Gate thickness clamps to the Godot 700-unit maximum"),
        FMath::IsNearlyEqual(MaximumDepth, FRicocheyGateGeometry::MaximumThickness, 0.01f));
    return true;
}

#endif
