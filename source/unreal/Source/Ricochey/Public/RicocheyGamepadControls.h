#pragma once

#include "CoreMinimal.h"

struct RICOCHEY_API FRicocheyGamepadDriveState final
{
    void SetAdvance(const bool bPressed) { bAdvanceHeld = bPressed; }
    void SetBoost(const bool bPressed) { bBoostHeld = bPressed; }
    void Reset()
    {
        bAdvanceHeld = false;
        bBoostHeld = false;
    }

    bool IsAdvanceHeld() const { return bAdvanceHeld; }
    bool IsBoostHeld() const { return bBoostHeld; }

private:
    bool bAdvanceHeld = false;
    bool bBoostHeld = false;
};

/**
 * Pure, deterministic gamepad response used by the player controller and its
 * automation tests. Unreal's legacy per-axis dead zone is deliberately kept
 * very small; this class applies one radial dead zone so diagonal movement
 * remains circular and predictable.
 */
struct RICOCHEY_API FRicocheyGamepadControls final
{
    static constexpr float RadialDeadZone = 0.14f;
    static constexpr float IntentThreshold = 0.06f;
    static constexpr float MovementGain = 1.12f;

    static FVector2D ShapeStick(const FVector2D& RawStick);
    static FVector2D SmoothStick(
        const FVector2D& CurrentStick,
        const FVector2D& TargetStick,
        float DeltaSeconds);
    static bool HasDirectionalIntent(const FVector2D& RawStick);
};
