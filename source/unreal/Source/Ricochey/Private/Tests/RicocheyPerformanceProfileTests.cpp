#include "Misc/AutomationTest.h"
#include "Misc/ConfigCacheIni.h"
#include "RicocheyPerformanceProfile.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRicocheyAdaptiveTsrHistoryTest,
    "Ricochey.Performance.AdaptiveTsrHistory",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheyAdaptiveTsrHistoryTest::RunTest(const FString& Parameters)
{
    TestEqual(
        TEXT("1080p keeps the maximum 200 percent history"),
        FRicocheyPerformanceProfile::RecommendedTsrHistoryPercentage(FIntPoint(1920, 1080)),
        200.0f);
    TestEqual(
        TEXT("1440p is capped at a safe 150 percent history"),
        FRicocheyPerformanceProfile::RecommendedTsrHistoryPercentage(FIntPoint(2560, 1440)),
        150.0f);
    TestEqual(
        TEXT("4K uses a native-sized history"),
        FRicocheyPerformanceProfile::RecommendedTsrHistoryPercentage(FIntPoint(3840, 2160)),
        100.0f);
    TestEqual(
        TEXT("Ultrawide output stays inside the Vulkan-safe history budget"),
        FRicocheyPerformanceProfile::RecommendedTsrHistoryPercentage(FIntPoint(3440, 1440)),
        130.0f);
    TestEqual(
        TEXT("Invalid dimensions remain bounded"),
        FRicocheyPerformanceProfile::RecommendedTsrHistoryPercentage(FIntPoint::ZeroValue),
        200.0f);
    TestEqual(
        TEXT("Capture-sized output keeps the densest fog grid"),
        FRicocheyPerformanceProfile::RecommendedFogGridPixelSize(FIntPoint(1376, 1032)),
        2);
    TestEqual(
        TEXT("1440p fog avoids a greater-than-four-gigabyte transient heap"),
        FRicocheyPerformanceProfile::RecommendedFogGridPixelSize(FIntPoint(2560, 1440)),
        3);
    TestEqual(
        TEXT("1440p retains deep volumetric slices"),
        FRicocheyPerformanceProfile::RecommendedFogGridSizeZ(FIntPoint(2560, 1440)),
        320);
    TestEqual(
        TEXT("4K fog uses the conservative Vulkan grid"),
        FRicocheyPerformanceProfile::RecommendedFogGridPixelSize(FIntPoint(3840, 2160)),
        5);
    TestEqual(
        TEXT("4K fog keeps useful depth resolution"),
        FRicocheyPerformanceProfile::RecommendedFogGridSizeZ(FIntPoint(3840, 2160)),
        256);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRicocheyTsrProjectDefaultTest,
    "Ricochey.Performance.TsrProjectDefault",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheyTsrProjectDefaultTest::RunTest(const FString& Parameters)
{
    int32 AntiAliasingMethod = INDEX_NONE;
    const bool bFound = GConfig != nullptr
        && GConfig->GetInt(
            TEXT("/Script/Engine.RendererSettings"),
            TEXT("r.AntiAliasingMethod"),
            AntiAliasingMethod,
            GEngineIni);
    TestTrue(TEXT("The project renderer config declares an anti-aliasing method"), bFound);
    TestEqual(
        TEXT("Linux master defaults to TSR (r.AntiAliasingMethod=4)"),
        AntiAliasingMethod,
        4);
    return true;
}

#endif
