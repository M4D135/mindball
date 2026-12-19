#pragma once

#include "CoreMinimal.h"
#include "RicocheyLevelData.h"

class RICOCHEY_API FRicocheyTraversalValidator final
{
public:
    static constexpr int32 FixedSampleRateHz = 120;

    // Joint dynamic periods are exact up to 30 seconds. Larger LCMs are
    // audited over a linear 30-second prefix; its endpoints are never joined.
    static constexpr int32 MaxJointPeriodTicks = 30 * FixedSampleRateHz;

    static FRicocheyPassabilityReport AuditStagePassability(
        const FRicocheyStageData& Stage,
        const FVector2D& WorldHalf);
};
