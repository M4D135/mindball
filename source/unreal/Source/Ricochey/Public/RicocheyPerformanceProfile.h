#pragma once

#include "CoreMinimal.h"

struct RICOCHEY_API FRicocheyPerformanceProfile
{
    static bool ApplyHighProfile();
    static void ApplyFluidProfile();
    static bool ApplyForCurrentHardware();
    static bool IsUltraHardware();
    static FString AdapterName();
    static float RecommendedTsrHistoryPercentage(const FIntPoint& OutputResolution);
    static int32 RecommendedFogGridPixelSize(const FIntPoint& OutputResolution);
    static int32 RecommendedFogGridSizeZ(const FIntPoint& OutputResolution);
};
