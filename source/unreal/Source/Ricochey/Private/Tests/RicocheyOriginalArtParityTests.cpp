#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "RicocheyOriginalArtSpec.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRicocheyOriginalArtParityTest,
    "Ricochey.Art.OriginalBallAndPaddleContract",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheyOriginalArtParityTest::RunTest(const FString& Parameters)
{
    TestEqual(TEXT("Original paddle is a complete four-sided square"),
        FRicocheyOriginalArtSpec::PaddleBorderPieceCount, 4);
    TestEqual(TEXT("Original paddle is 210 units square"),
        FRicocheyOriginalArtSpec::PaddleHalfExtent * 2.0f, 210.0f);
    TestEqual(TEXT("Original paddle border is seven units thick"),
        FRicocheyOriginalArtSpec::PaddleStroke, 7.0f);
    TestTrue(TEXT("Original paddle glass remains subtle"),
        FRicocheyOriginalArtSpec::PaddleGlassOpacity > 0.0f
        && FRicocheyOriginalArtSpec::PaddleGlassOpacity <= 0.07f);
    TestEqual(TEXT("Original gameplay ball radius is 40 units"),
        FRicocheyOriginalArtSpec::BallGameplayRadius, 40.0f);
    TestEqual(TEXT("Original ball has no decorative ring geometry"),
        FRicocheyOriginalArtSpec::BallDecorativeRingCount, 0);
    TestEqual(TEXT("Original ball has no attached light"),
        FRicocheyOriginalArtSpec::BallAttachedLightCount, 0);
    TestEqual(TEXT("Original ball has no ghost trail"),
        FRicocheyOriginalArtSpec::BallGhostCount, 0);
    return true;
}

#endif
