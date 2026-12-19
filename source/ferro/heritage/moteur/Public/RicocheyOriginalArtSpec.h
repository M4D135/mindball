#pragma once

#include "CoreMinimal.h"

// Contract copied from the Godot reference renderer.  These values are kept in
// one place so a future visual pass cannot silently replace Ricochey's two
// gameplay signatures with a generic paddle or ball.
struct RICOCHEY_API FRicocheyOriginalArtSpec
{
    static constexpr float PaddleHalfExtent = 105.0f;
    static constexpr float PaddleStroke = 7.0f;
    static constexpr float PaddleDepth = 0.6f;
    static constexpr float PaddleGlassOpacity = 0.07f;
    static constexpr int32 PaddleBorderPieceCount = 4;

    static constexpr float BallGameplayRadius = 40.0f;
    static constexpr float BallSourceRadius = 50.0f;
    static constexpr int32 BallDecorativeRingCount = 0;
    static constexpr int32 BallAttachedLightCount = 0;
    static constexpr int32 BallGhostCount = 0;
};
