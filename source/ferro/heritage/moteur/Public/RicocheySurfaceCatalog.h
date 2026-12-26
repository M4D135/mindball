#pragma once

#include "CoreMinimal.h"

struct RICOCHEY_API FRicocheySurfacePreset
{
    FName Token;
    FLinearColor BaseTint = FLinearColor::White;
    float ThemeInfluence = 0.0f;
    float PatternScale = 1.0f;
    float RoughnessScale = 1.0f;
    float MetallicScale = 1.0f;
    float EmissiveStrength = 0.0f;

    float AcousticReflectivity = 0.5f;
    float ImpactFundamentalHz = 440.0f;
    float ImpactOvertoneRatio = 2.0f;
    float ImpactNoiseMix = 0.15f;
    float ImpactDecaySeconds = 0.24f;
    float ImpactPitchDrop = 0.0f;
};

class RICOCHEY_API FRicocheySurfaceCatalog
{
public:
    static const FRicocheySurfacePreset& Resolve(const FString& Token);
    static FString EffectiveToken(
        const FString& GateCover,
        const FString& ThemeWall,
        int32 StageIndex,
        int32 GateIndex);
    static TArray<FName> Tokens();
    static FString TextureObjectPath(FName Token, const TCHAR* Suffix);
};
