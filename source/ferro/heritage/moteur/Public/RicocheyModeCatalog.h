#pragma once

#include "CoreMinimal.h"

enum class ERicocheyRunMode : uint8
{
    Episode1,
    Episode2,
    Episode3,
    Infinite,
    Daily
};

struct RICOCHEY_API FRicocheyModeDefinition
{
    ERicocheyRunMode Mode = ERicocheyRunMode::Episode1;
    FString Label;
    FString Kicker;
    FString Detail;
    FLinearColor Accent = FLinearColor::White;
    int32 PackSize = 0;
    bool bAvailable = false;
    bool bProcedural = false;
};

class RICOCHEY_API FRicocheyModeCatalog
{
public:
    static constexpr int32 FixedEpisodeSize = 50;

    static const TArray<FRicocheyModeDefinition>& MainModes();
    static const FRicocheyModeDefinition& Definition(ERicocheyRunMode Mode);
    static ERicocheyRunMode Step(ERicocheyRunMode Current, int32 Delta);
    static bool CanStart(ERicocheyRunMode Mode, bool bFullGameUnlocked = true);
};
