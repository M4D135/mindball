#include "RicocheyGamepadControls.h"

FVector2D FRicocheyGamepadControls::ShapeStick(const FVector2D& RawStick)
{
    const FVector2D Clamped = RawStick.GetClampedToMaxSize(1.0);
    const float Magnitude = static_cast<float>(Clamped.Size());
    if (Magnitude <= RadialDeadZone)
    {
        return FVector2D::ZeroVector;
    }

    const float Linear = FMath::Clamp(
        (Magnitude - RadialDeadZone) / (1.0f - RadialDeadZone),
        0.0f,
        1.0f);
    const float SmoothStep = Linear * Linear * (3.0f - 2.0f * Linear);
    // Fine precision near the centre without sacrificing full-speed travel.
    const float Response = FMath::Lerp(Linear, SmoothStep, 0.62f);
    return Clamped / Magnitude * Response;
}

FVector2D FRicocheyGamepadControls::SmoothStick(
    const FVector2D& CurrentStick,
    const FVector2D& TargetStick,
    const float DeltaSeconds)
{
    const float SafeDelta = FMath::Clamp(DeltaSeconds, 0.0f, 0.1f);
    const float ResponseRate = TargetStick.IsNearlyZero(0.001) ? 32.0f : 24.0f;
    const float Alpha = 1.0f - FMath::Exp(-ResponseRate * SafeDelta);
    FVector2D Result = FMath::Lerp(CurrentStick, TargetStick, Alpha);
    if (TargetStick.IsNearlyZero(0.001) && Result.SizeSquared() < 0.000004)
    {
        Result = FVector2D::ZeroVector;
    }
    return Result.GetClampedToMaxSize(1.0);
}

bool FRicocheyGamepadControls::HasDirectionalIntent(const FVector2D& RawStick)
{
    return RawStick.SizeSquared() >= IntentThreshold * IntentThreshold;
}
