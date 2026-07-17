#if WITH_DEV_AUTOMATION_TESTS

#include "GameFramework/InputSettings.h"
#include "InputCoreTypes.h"
#include "Misc/AutomationTest.h"

namespace
{
bool HasKey(const TArray<FInputActionKeyMapping>& Mappings, const FKey& Key)
{
    return Mappings.ContainsByPredicate([&Key](const FInputActionKeyMapping& Mapping)
    {
        return Mapping.Key == Key;
    });
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRicocheyDesktopMouseInputTest,
    "Ricochey.Input.DesktopMouse",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheyDesktopMouseInputTest::RunTest(const FString& Parameters)
{
    const UInputSettings* InputSettings = UInputSettings::GetInputSettings();
    TestNotNull(TEXT("Input settings are available"), InputSettings);
    if (InputSettings == nullptr)
    {
        return false;
    }

    TArray<FInputActionKeyMapping> AdvanceMappings;
    TArray<FInputActionKeyMapping> BoostMappings;
    InputSettings->GetActionMappingByName(TEXT("Advance"), AdvanceMappings);
    InputSettings->GetActionMappingByName(TEXT("Boost"), BoostMappings);
    TestTrue(TEXT("Left click advances on desktop"), HasKey(AdvanceMappings, EKeys::LeftMouseButton));
    TestTrue(TEXT("Right click boosts on desktop"), HasKey(BoostMappings, EKeys::RightMouseButton));
    TestTrue(TEXT("Q remains an advance shortcut"), HasKey(AdvanceMappings, EKeys::Q));
    TestTrue(TEXT("S remains a boost shortcut"), HasKey(BoostMappings, EKeys::S));
    return true;
}

#endif
