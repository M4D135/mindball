#pragma once

#include "CoreMinimal.h"
#include "ProceduralMeshComponent.h"
#include "RicocheyLevelData.h"

class AActor;
class USceneComponent;

/** Complete set of arrays consumed by UProceduralMeshComponent. */
struct RICOCHEY_API FRicocheyGateMeshData
{
    TArray<FVector> Vertices;
    TArray<int32> Triangles;
    TArray<FVector> Normals;
    TArray<FVector2D> UV0;
    TArray<FProcMeshTangent> Tangents;

    void Reset();
    bool IsConsistent() const;
};

/**
 * Builds the solid slab used by a Ricochey gate.
 *
 * Input coordinates match level data: X points right and Y points down. The
 * generated Unreal mesh uses +X for depth, +Y for Ricochey X and -Z for
 * Ricochey Y. Its front face is at depth 0 and its rear face is at the
 * clamped thickness.
 */
class RICOCHEY_API FRicocheyGateGeometry final
{
public:
    static constexpr float MinimumThickness = 40.0f;
    static constexpr float MaximumThickness = 700.0f;

    /**
     * Tessellates both slab faces and every opening sleeve.
     * EvaluatedHoles must already contain the effective animated positions and
     * sizes; this function deliberately performs no time-based evaluation.
     */
    static bool BuildWallMesh(
        const FBox2D& WallBounds,
        float Thickness,
        const TArray<FRicocheyHoleData>& EvaluatedHoles,
        FRicocheyGateMeshData& OutMesh);

    /** Creates, attaches and registers a movable runtime component. */
    static UProceduralMeshComponent* CreateWallComponent(
        AActor* Owner,
        USceneComponent* AttachParent,
        FName ComponentName = NAME_None);

    /**
     * Rebuilds SectionIndex from the supplied wall. The section is cleared and
     * false is returned if the input cannot produce a valid mesh.
     */
    static bool UpdateWallComponent(
        UProceduralMeshComponent* Component,
        int32 SectionIndex,
        const FBox2D& WallBounds,
        float Thickness,
        const TArray<FRicocheyHoleData>& EvaluatedHoles,
        bool bCreateCollision = false);

private:
    FRicocheyGateGeometry() = delete;
};
