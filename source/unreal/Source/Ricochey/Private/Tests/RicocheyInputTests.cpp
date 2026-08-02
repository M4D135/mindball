#if WITH_DEV_AUTOMATION_TESTS

#include "GameFramework/InputSettings.h"
#include "InputCoreTypes.h"
#include "Misc/AutomationTest.h"
#include "RicocheyGamepadControls.h"

namespace
{
bool HasKey(const TArray<FInputActionKeyMapping>& Mappings, const FKey& Key)
{
    return Mappings.ContainsByPredicate([&Key](const FInputActionKeyMapping& Mapping)
    {
        return Mapping.Key == Key;
    });
}

bool HasAxisKey(const TArray<FInputAxisKeyMapping>& Mappings, const FKey& Key)
{
    return Mappings.ContainsByPredicate([&Key](const FInputAxisKeyMapping& Mapping)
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRicocheyGamepadMappingsTest,
    "Ricochey.Input.GamepadMappings",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheyGamepadMappingsTest::RunTest(const FString& Parameters)
{
    const UInputSettings* InputSettings = UInputSettings::GetInputSettings();
    TestNotNull(TEXT("Input settings are available"), InputSettings);
    if (InputSettings == nullptr)
    {
        return false;
    }

    TArray<FInputActionKeyMapping> AdvanceMappings;
    TArray<FInputActionKeyMapping> BoostMappings;
    TArray<FInputActionKeyMapping> PauseMappings;
    TArray<FInputActionKeyMapping> ConfirmMappings;
    TArray<FInputAxisKeyMapping> PaddleXMappings;
    TArray<FInputAxisKeyMapping> PaddleYMappings;
    InputSettings->GetActionMappingByName(TEXT("ControllerAdvance"), AdvanceMappings);
    InputSettings->GetActionMappingByName(TEXT("ControllerBoost"), BoostMappings);
    InputSettings->GetActionMappingByName(TEXT("ControllerPause"), PauseMappings);
    InputSettings->GetActionMappingByName(TEXT("MenuConfirm"), ConfirmMappings);
    InputSettings->GetAxisMappingByName(TEXT("GamepadPaddleX"), PaddleXMappings);
    InputSettings->GetAxisMappingByName(TEXT("GamepadPaddleY"), PaddleYMappings);

    TestTrue(TEXT("A/Cross advances"), HasKey(AdvanceMappings, EKeys::Gamepad_FaceButton_Bottom));
    TestTrue(TEXT("Right trigger advances"), HasKey(AdvanceMappings, EKeys::Gamepad_RightTrigger));
    TestTrue(TEXT("B/Circle boosts"), HasKey(BoostMappings, EKeys::Gamepad_FaceButton_Right));
    TestTrue(TEXT("Left trigger boosts"), HasKey(BoostMappings, EKeys::Gamepad_LeftTrigger));
    TestTrue(TEXT("Menu/Options pauses"), HasKey(PauseMappings, EKeys::Gamepad_Special_Right));
    TestTrue(TEXT("A/Cross confirms menus"), HasKey(ConfirmMappings, EKeys::Gamepad_FaceButton_Bottom));
    TestTrue(TEXT("Left stick steers horizontally"), HasAxisKey(PaddleXMappings, EKeys::Gamepad_LeftX));
    TestTrue(TEXT("Left stick steers vertically"), HasAxisKey(PaddleYMappings, EKeys::Gamepad_LeftY));
    TestTrue(TEXT("Right stick is an alternate horizontal control"), HasAxisKey(PaddleXMappings, EKeys::Gamepad_RightX));
    TestTrue(TEXT("Right stick is an alternate vertical control"), HasAxisKey(PaddleYMappings, EKeys::Gamepad_RightY));
    TestTrue(TEXT("D-pad steers horizontally"), HasAxisKey(PaddleXMappings, EKeys::Gamepad_DPad_Left));
    TestTrue(TEXT("D-pad steers vertically"), HasAxisKey(PaddleYMappings, EKeys::Gamepad_DPad_Up));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRicocheyGamepadResponseTest,
    "Ricochey.Input.GamepadResponse",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheyGamepadResponseTest::RunTest(const FString& Parameters)
{
    TestTrue(
        TEXT("Stick drift under the radial dead zone is rejected"),
        FRicocheyGamepadControls::ShapeStick(FVector2D(0.10, 0.05)).IsNearlyZero());

    const FVector2D Half = FRicocheyGamepadControls::ShapeStick(FVector2D(0.5, 0.0));
    TestTrue(TEXT("Half travel keeps precision"), Half.X > 0.25 && Half.X < 0.55);

    const FVector2D Full = FRicocheyGamepadControls::ShapeStick(FVector2D(1.0, 0.0));
    TestTrue(TEXT("Full travel reaches full speed"), FMath::IsNearlyEqual(Full.X, 1.0, 0.001));

    const FVector2D Diagonal =
        FRicocheyGamepadControls::ShapeStick(FVector2D(1.0, 1.0));
    TestTrue(TEXT("Diagonal travel stays circular"), Diagonal.Size() <= 1.001);
    TestTrue(TEXT("Diagonal axes remain balanced"), FMath::IsNearlyEqual(
        Diagonal.X, Diagonal.Y, 0.001));

    FVector2D At60Hz = FVector2D::ZeroVector;
    FVector2D At120Hz = FVector2D::ZeroVector;
    for (int32 Frame = 0; Frame < 60; ++Frame)
    {
        At60Hz = FRicocheyGamepadControls::SmoothStick(
            At60Hz, FVector2D(1.0, 0.0), 1.0f / 60.0f);
    }
    for (int32 Frame = 0; Frame < 120; ++Frame)
    {
        At120Hz = FRicocheyGamepadControls::SmoothStick(
            At120Hz, FVector2D(1.0, 0.0), 1.0f / 120.0f);
    }
    TestTrue(
        TEXT("Response is independent from render framerate"),
        FVector2D::Distance(At60Hz, At120Hz) < 0.002);

    const FVector2D Braked = FRicocheyGamepadControls::SmoothStick(
        FVector2D(1.0, 0.0), FVector2D::ZeroVector, 0.1f);
    TestTrue(TEXT("Released stick brakes promptly"), Braked.Size() < 0.05);

    FRicocheyGamepadDriveState Drive;
    Drive.SetAdvance(true);
    TestTrue(TEXT("Advance press is held"), Drive.IsAdvanceHeld());
    Drive.SetBoost(true);
    Drive.SetAdvance(false);
    TestFalse(TEXT("Advance release is independent"), Drive.IsAdvanceHeld());
    TestTrue(TEXT("Boost remains held during an advance release"), Drive.IsBoostHeld());
    Drive.SetBoost(false);
    TestFalse(TEXT("Boost release stops boost"), Drive.IsBoostHeld());
    Drive.SetAdvance(true);
    Drive.SetBoost(true);
    Drive.Reset();
    TestFalse(TEXT("Focus reset clears advance"), Drive.IsAdvanceHeld());
    TestFalse(TEXT("Focus reset clears boost"), Drive.IsBoostHeld());
    return true;
}

#endif
