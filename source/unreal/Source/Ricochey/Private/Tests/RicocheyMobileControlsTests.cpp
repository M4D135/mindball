#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "RicocheyMobileControls.h"

namespace
{
FRicocheyMobileTouchSample Touch(
    const int32 FingerIndex,
    const float X,
    const float Y,
    const bool bUi = false,
    const bool bCanAim = true,
    const bool bStarted = true,
    const bool bFirstMove = false,
    const bool bMoved = false)
{
    FRicocheyMobileTouchSample Result;
    Result.FingerIndex = FingerIndex;
    Result.ScreenPosition = FVector2D(X, Y);
    Result.bUiTouch = bUi;
    Result.bCanAim = bCanAim;
    Result.bStartedThisFrame = bStarted;
    Result.bFirstMoveThisFrame = bFirstMove;
    Result.bMovedThisFrame = bMoved;
    return Result;
}

bool Near(const FVector2D& A, const FVector2D& B, const double Tolerance = 0.001)
{
    return A.Equals(B, Tolerance);
}

static const TCHAR* EventTypeName(const ERicocheyMobileTouchTrackerEventType Type)
{
    switch (Type)
    {
    case ERicocheyMobileTouchTrackerEventType::Started:
        return TEXT("STARTED");
    case ERicocheyMobileTouchTrackerEventType::TouchFirstMove:
        return TEXT("FIRST_MOVE");
    case ERicocheyMobileTouchTrackerEventType::Moved:
        return TEXT("MOVED");
    case ERicocheyMobileTouchTrackerEventType::Ended:
        return TEXT("ENDED");
    case ERicocheyMobileTouchTrackerEventType::CaptureLost:
        return TEXT("CAPTURE_LOST");
    default:
        return TEXT("UNKNOWN");
    }
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRicocheyMobilePolicyParityTest,
    "Ricochey.Input.Mobile.ExplicitDrivePolicy",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheyMobilePolicyParityTest::RunTest(const FString& Parameters)
{
    static_cast<void>(Parameters);
    const FRicocheyMobileDrive NormalOne = FRicocheyMobileControls::Drive(
        ERicocheyMobileControlMode::Normal, true, 1);
    const FRicocheyMobileDrive NormalTwo = FRicocheyMobileControls::Drive(
        ERicocheyMobileControlMode::Normal, true, 2);
    const FRicocheyMobileDrive NormalThree = FRicocheyMobileControls::Drive(
        ERicocheyMobileControlMode::Normal, true, 3);
    TestFalse(TEXT("NORMAL: one finger aims only"), NormalOne.bAdvance);
    TestFalse(TEXT("NORMAL: two aiming fingers never advance"), NormalTwo.bAdvance);
    TestFalse(TEXT("NORMAL: two aiming fingers never boost"), NormalTwo.bBoost);
    TestFalse(TEXT("NORMAL: three aiming fingers never advance"), NormalThree.bAdvance);
    TestFalse(TEXT("NORMAL: three aiming fingers never boost"), NormalThree.bBoost);

    const FRicocheyMobileDrive SimpleReleased = FRicocheyMobileControls::Drive(
        ERicocheyMobileControlMode::OneFinger, true, 0);
    const FRicocheyMobileDrive SimpleHeld = FRicocheyMobileControls::Drive(
        ERicocheyMobileControlMode::OneFinger, true, 1);
    const FRicocheyMobileDrive SimpleSecond = FRicocheyMobileControls::Drive(
        ERicocheyMobileControlMode::OneFinger, true, 2);
    TestFalse(TEXT("ONE FINGER: release stops immediately"), SimpleReleased.bAdvance);
    TestFalse(TEXT("ONE FINGER: aiming touch never advances"), SimpleHeld.bAdvance);
    TestFalse(TEXT("ONE FINGER: aiming touch never boosts"), SimpleHeld.bBoost);
    TestFalse(TEXT("ONE FINGER: extra aiming touches still never advance"), SimpleSecond.bAdvance);
    TestFalse(TEXT("ONE FINGER: extra aiming touches still never boost"), SimpleSecond.bBoost);

    const FRicocheyMobileDrive ThrottleIdle =
        FRicocheyMobileControls::DriveFromThrottleLevel(true, 0);
    const FRicocheyMobileDrive ThrottleAdvance =
        FRicocheyMobileControls::DriveFromThrottleLevel(true, 1);
    const FRicocheyMobileDrive ThrottleBoost =
        FRicocheyMobileControls::DriveFromThrottleLevel(true, 2);
    const FRicocheyMobileDrive ThrottlePaused =
        FRicocheyMobileControls::DriveFromThrottleLevel(false, 2);
    TestFalse(TEXT("Throttle idle is stopped"), ThrottleIdle.bAdvance);
    TestTrue(TEXT("Throttle level 1 advances"), ThrottleAdvance.bAdvance);
    TestFalse(TEXT("Throttle level 1 does not boost"), ThrottleAdvance.bBoost);
    TestTrue(TEXT("Throttle level 2 advances"), ThrottleBoost.bAdvance);
    TestTrue(TEXT("Throttle level 2 boosts"), ThrottleBoost.bBoost);
    TestFalse(TEXT("Paused throttle cannot advance"), ThrottlePaused.bAdvance);
    TestFalse(TEXT("Paused throttle cannot boost"), ThrottlePaused.bBoost);

    const FRicocheyMobileDrive ExplicitAdvance = FRicocheyMobileControls::MergeHybridDrive(
        SimpleHeld, false, false, true, false);
    TestTrue(TEXT("ONE FINGER: held AVANCE action advances"), ExplicitAdvance.bAdvance);
    TestFalse(TEXT("ONE FINGER: held AVANCE action does not boost"), ExplicitAdvance.bBoost);
    const FRicocheyMobileDrive ExplicitBoost = FRicocheyMobileControls::MergeHybridDrive(
        SimpleHeld, false, false, false, true);
    TestTrue(TEXT("ONE FINGER: held BOOST action also advances"), ExplicitBoost.bAdvance);
    TestTrue(TEXT("ONE FINGER: held BOOST action boosts"), ExplicitBoost.bBoost);

    const FRicocheyMobileDrive CockpitIdle =
        FRicocheyMobileControls::DriveFromCockpitButtons(true, false, false, false);
    const FRicocheyMobileDrive CockpitLeft =
        FRicocheyMobileControls::DriveFromCockpitButtons(true, true, false, false);
    const FRicocheyMobileDrive CockpitRight =
        FRicocheyMobileControls::DriveFromCockpitButtons(true, false, false, true);
    const FRicocheyMobileDrive CockpitBoth =
        FRicocheyMobileControls::DriveFromCockpitButtons(true, true, false, true);
    const FRicocheyMobileDrive CockpitBoost =
        FRicocheyMobileControls::DriveFromCockpitButtons(true, false, true, false);
    const FRicocheyMobileDrive CockpitLeftAndBoost =
        FRicocheyMobileControls::DriveFromCockpitButtons(true, true, true, false);
    const FRicocheyMobileDrive CockpitBoostReleasedButLeftHeld =
        FRicocheyMobileControls::DriveFromCockpitButtons(true, true, false, false);
    const FRicocheyMobileDrive CockpitAllReleased =
        FRicocheyMobileControls::DriveFromCockpitButtons(true, false, false, false);
    const FRicocheyMobileDrive CockpitPaused =
        FRicocheyMobileControls::DriveFromCockpitButtons(false, true, true, true);
    TestFalse(TEXT("Cockpit: no held button stays stopped"), CockpitIdle.bAdvance);
    TestTrue(TEXT("Cockpit: left button advances"), CockpitLeft.bAdvance);
    TestFalse(TEXT("Cockpit: left button does not boost"), CockpitLeft.bBoost);
    TestTrue(TEXT("Cockpit: right button advances"), CockpitRight.bAdvance);
    TestFalse(TEXT("Cockpit: right button does not boost"), CockpitRight.bBoost);
    TestTrue(TEXT("Cockpit: both side buttons still advance"), CockpitBoth.bAdvance);
    TestFalse(TEXT("Cockpit: both side buttons still do not boost"), CockpitBoth.bBoost);
    TestTrue(TEXT("Cockpit: center boost also advances"), CockpitBoost.bAdvance);
    TestTrue(TEXT("Cockpit: center button boosts"), CockpitBoost.bBoost);
    TestTrue(TEXT("Cockpit: side and center can be held by independent fingers"),
        CockpitLeftAndBoost.bAdvance && CockpitLeftAndBoost.bBoost);
    TestTrue(TEXT("Cockpit: releasing center preserves the held side advance"),
        CockpitBoostReleasedButLeftHeld.bAdvance);
    TestFalse(TEXT("Cockpit: releasing center clears boost immediately"),
        CockpitBoostReleasedButLeftHeld.bBoost);
    TestFalse(TEXT("Cockpit: releasing every button cannot latch advance"),
        CockpitAllReleased.bAdvance);
    TestFalse(TEXT("Cockpit: releasing every button cannot latch boost"),
        CockpitAllReleased.bBoost);
    TestFalse(TEXT("Cockpit: paused buttons cannot advance"), CockpitPaused.bAdvance);
    TestFalse(TEXT("Cockpit: paused buttons cannot boost"), CockpitPaused.bBoost);

    const FRicocheyMobileDrive Paused = FRicocheyMobileControls::Drive(
        ERicocheyMobileControlMode::OneFinger, false, 2);
    TestFalse(TEXT("Paused gameplay never advances"), Paused.bAdvance);
    TestFalse(TEXT("Paused gameplay never boosts"), Paused.bBoost);

    // Les ecrans de fin sont pauses dans Unreal, mais l'oracle Godot accepte
    // toujours un tap court hors HUD pour rejouer.
    FRicocheyMobileTouchTracker PausedTracker;
    PausedTracker.Reset(FVector2D::ZeroVector);
    PausedTracker.Update(
        2.00, 0.0f, FVector2D::ZeroVector, FVector2D(1000.0f, 1000.0f),
        ERicocheyMobileControlMode::Normal, false,
        {Touch(0, 500.0f, 500.0f)});
    const FRicocheyMobileFrame PausedTap = PausedTracker.Update(
        2.10, 0.0f, FVector2D::ZeroVector, FVector2D(1000.0f, 1000.0f),
        ERicocheyMobileControlMode::Normal, false, {});
    TestTrue(TEXT("Paused short tap still emits replay pulse"), PausedTap.bLaunchPulse);
    TestFalse(TEXT("Paused short tap never advances"), PausedTap.bAdvance);
    TestFalse(TEXT("Paused short tap never boosts"), PausedTap.bBoost);

    TestEqual(TEXT("Touch settings schema migrates to three cockpit buttons v5"),
        FRicocheyMobileControls::SettingsVersion, 5);
    TestFalse(TEXT("Gameplay touch end must reach the scene viewport"),
        FRicocheyMobileControls::ShouldConsumeTouchEnd(false));
    TestTrue(TEXT("HUD touch end remains consumed by Slate"),
        FRicocheyMobileControls::ShouldConsumeTouchEnd(true));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRicocheyMobileVirtualThrottleStylesTest,
    "Ricochey.Input.Mobile.VirtualThrottleStyles",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheyMobileVirtualThrottleStylesTest::RunTest(const FString& Parameters)
{
    static_cast<void>(Parameters);
    TestEqual(TEXT("Ten selectable throttle styles"),
        FRicocheyMobileControls::ThrottleStyleCount, 10);
    TestEqual(TEXT("Three selectable throttle positions"),
        FRicocheyMobileControls::ThrottlePositionCount, 3);
    TestEqual(TEXT("Style clamps low"),
        FRicocheyMobileControls::ClampThrottleStyle(-7), 0);
    TestEqual(TEXT("Style clamps high"),
        FRicocheyMobileControls::ClampThrottleStyle(99), 9);
    TestEqual(TEXT("Position clamps low"),
        FRicocheyMobileControls::ClampThrottlePosition(-2), 0);
    TestEqual(TEXT("Position clamps high"),
        FRicocheyMobileControls::ClampThrottlePosition(8), 2);
    TestTrue(
        TEXT("Slate capture flush preserves a throttle-only gesture"),
        FRicocheyMobileControls::ShouldPreserveCapturedGesture(true, false, true, true));
    TestFalse(
        TEXT("Application deactivation still clears the throttle"),
        FRicocheyMobileControls::ShouldPreserveCapturedGesture(true, false, true, false));
    TestFalse(
        TEXT("Pause still clears the throttle"),
        FRicocheyMobileControls::ShouldPreserveCapturedGesture(true, true, true, true));
    TestFalse(
        TEXT("A flush without a captured gesture does not preserve stale input"),
        FRicocheyMobileControls::ShouldPreserveCapturedGesture(true, false, false, true));
    TestFalse(
        TEXT("Paddle drag never takes exclusive Slate capture"),
        FRicocheyMobileControls::UsesExclusiveSlateCapture(
            ERicocheySlateTouchRole::Paddle));
    TestFalse(
        TEXT("AVANCER/BOOST never steals the paddle Slate capture"),
        FRicocheyMobileControls::UsesExclusiveSlateCapture(
            ERicocheySlateTouchRole::CockpitDrive));
    TestFalse(
        TEXT("A regular HUD switch never steals the paddle Slate capture"),
        FRicocheyMobileControls::UsesExclusiveSlateCapture(
            ERicocheySlateTouchRole::OtherHud));

    FRicocheyCockpitTouchState TouchState;
    TouchState.Press(11, ERicocheyCockpitTouchButton::AdvanceLeft);
    TestTrue(
        TEXT("AVANCER is held by its own pointer"),
        TouchState.ResolveDrive(true).bAdvance);
    TouchState.HandleSlateTransition(true);
    TestTrue(
        TEXT("Internal focus/capture transition preserves AVANCER"),
        TouchState.ResolveDrive(true).bAdvance);
    TouchState.Release(22);
    TestTrue(
        TEXT("Ending an unrelated paddle pointer cannot release AVANCER"),
        TouchState.ResolveDrive(true).bAdvance);
    TouchState.Press(22, ERicocheyCockpitTouchButton::Boost);
    TestTrue(
        TEXT("A second pointer can hold BOOST without replacing AVANCER"),
        TouchState.ResolveDrive(true).bAdvance && TouchState.ResolveDrive(true).bBoost);
    TouchState.Release(22);
    TestTrue(
        TEXT("Releasing BOOST preserves the independent AVANCER pointer"),
        TouchState.ResolveDrive(true).bAdvance && !TouchState.ResolveDrive(true).bBoost);
    TouchState.HandleSlateTransition(false);
    TestFalse(
        TEXT("Real application deactivation clears every cockpit pointer"),
        TouchState.ResolveDrive(true).bAdvance || TouchState.ResolveDrive(true).bBoost);

    FRicocheyCockpitTouchState RecycledPointerState;
    RecycledPointerState.Press(7, ERicocheyCockpitTouchButton::Boost);
    RecycledPointerState.Press(7, ERicocheyCockpitTouchButton::AdvanceRight);
    TestTrue(
        TEXT("A recycled pointer receives only its newest cockpit role"),
        RecycledPointerState.ResolveDrive(true).bAdvance
            && !RecycledPointerState.ResolveDrive(true).bBoost);
    RecycledPointerState.Release(7);
    TestFalse(
        TEXT("The matching global END clears a recycled pointer"),
        RecycledPointerState.ResolveDrive(true).bAdvance
            || RecycledPointerState.ResolveDrive(true).bBoost);

    const FVector2D LowerPress(0.50, 0.76);
    const FVector2D UpperPress(0.50, 0.18);
    for (int32 Style = 0; Style < FRicocheyMobileControls::ThrottleStyleCount; ++Style)
    {
        const bool bRelative = FRicocheyMobileControls::IsRelativeThrottleStyle(Style);
        int32 Level = FRicocheyMobileControls::ResolveThrottleLevel(
            Style,
            LowerPress,
            LowerPress,
            0,
            true);
        TestEqual(
            *FString::Printf(TEXT("Style %d lower press starts ADVANCE"), Style),
            Level,
            static_cast<int32>(ERicocheyThrottleLevel::Advance));

        if (bRelative)
        {
            Level = FRicocheyMobileControls::ResolveThrottleLevel(
                Style,
                LowerPress,
                FVector2D(0.50, 0.44),
                Level,
                false);
            TestEqual(
                *FString::Printf(TEXT("Relative style %d upward slide reaches BOOST"), Style),
                Level,
                static_cast<int32>(ERicocheyThrottleLevel::Boost));
            Level = FRicocheyMobileControls::ResolveThrottleLevel(
                Style,
                LowerPress,
                FVector2D(0.50, 0.72),
                Level,
                false);
            TestEqual(
                *FString::Printf(TEXT("Relative style %d downward return reaches ADVANCE"), Style),
                Level,
                static_cast<int32>(ERicocheyThrottleLevel::Advance));
        }
        else
        {
            Level = FRicocheyMobileControls::ResolveThrottleLevel(
                Style,
                UpperPress,
                UpperPress,
                0,
                true);
            TestEqual(
                *FString::Printf(TEXT("Split style %d upper press reaches BOOST"), Style),
                Level,
                static_cast<int32>(ERicocheyThrottleLevel::Boost));
            Level = FRicocheyMobileControls::ResolveThrottleLevel(
                Style,
                UpperPress,
                LowerPress,
                Level,
                false);
            TestEqual(
                *FString::Printf(TEXT("Split style %d lower zone returns ADVANCE"), Style),
                Level,
                static_cast<int32>(ERicocheyThrottleLevel::Advance));
        }

        const FRicocheyMobileDrive Released =
            FRicocheyMobileControls::DriveFromThrottleLevel(true, 0);
        TestFalse(
            *FString::Printf(TEXT("Style %d release cannot latch advance"), Style),
            Released.bAdvance);
        TestFalse(
            *FString::Printf(TEXT("Style %d release cannot latch boost"), Style),
            Released.bBoost);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRicocheyMobileTouchEventRegistryTest,
    "Ricochey.Input.Mobile.TouchEventRegistry",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheyMobileTouchEventRegistryTest::RunTest(const FString& Parameters)
{
    static_cast<void>(Parameters);
    constexpr ERicocheyMobileControlMode Mode = ERicocheyMobileControlMode::Normal;
    const FVector2D Viewport(1000.0f, 1000.0f);
    FRicocheyMobileTouchTracker Tracker;
    Tracker.Reset(FVector2D::ZeroVector);

    auto CheckEvent = [this](const FRicocheyMobileTouchTrackerEvent& Event,
        const ERicocheyMobileTouchTrackerEventType Type,
        const int32 FingerIndex,
        const bool bUi,
        const bool bCanAim,
        const int32 TouchCount,
        const int32 Primary,
        const bool bAdvance,
        const bool bBoost)
    {
        TestEqual(
            FString::Printf(TEXT("event type %s"), EventTypeName(Type)),
            Event.Type,
            Type);
        TestEqual(TEXT("event pointer"), Event.FingerIndex, FingerIndex);
        TestEqual(TEXT("event ui flag"), Event.bUiTouch, bUi);
        TestEqual(TEXT("event can-aim"), Event.bCanAim, bCanAim);
        TestEqual(TEXT("event touch count"), Event.GameplayTouchCount, TouchCount);
        TestEqual(TEXT("event primary"), Event.PrimaryFingerIndex, Primary);
        TestEqual(TEXT("event advance"), Event.bAdvance, bAdvance);
        TestEqual(TEXT("event boost"), Event.bBoost, bBoost);
    };

    Tracker.Update(
        0.00, 0.0f, FVector2D::ZeroVector, Viewport, Mode, true,
        {Touch(0, 500.0f, 500.0f, false, true, true)});
    const TArray<FRicocheyMobileTouchTrackerEvent>& E0 = Tracker.GetEventLog();
    TestEqual(TEXT("1-finger sequence: one START"), E0.Num(), 1);
    if (E0.Num() > 0)
    {
        CheckEvent(E0[0], ERicocheyMobileTouchTrackerEventType::Started, 0, false, true, 1, 0, false, false);
    }

    Tracker.ClearEventLog();
    Tracker.Update(
        0.10, 0.10f, FVector2D::ZeroVector, Viewport, Mode, true,
        {Touch(0, 500.0f, 500.0f), Touch(1, 760.0f, 700.0f, false, true, true)});
    const TArray<FRicocheyMobileTouchTrackerEvent>& E1 = Tracker.GetEventLog();
    TestEqual(TEXT("2-finger sequence: second START"), E1.Num(), 1);
    if (E1.Num() > 0)
    {
        CheckEvent(E1[0], ERicocheyMobileTouchTrackerEventType::Started, 1, false, true, 2, 0, false, false);
    }

    Tracker.ClearEventLog();
    Tracker.NotifyReleased(1, 0.20);
    Tracker.Update(
        0.20, 0.0f, FVector2D::ZeroVector, Viewport, Mode, true,
        {Touch(0, 500.0f, 500.0f)});
    const TArray<FRicocheyMobileTouchTrackerEvent>& E2 = Tracker.GetEventLog();
    TestEqual(TEXT("release keeps the touch count state at stop"), E2.Num(), 1);
    if (E2.Num() > 0)
    {
        CheckEvent(E2[0], ERicocheyMobileTouchTrackerEventType::Ended, 1, false, true, 1, 0, false, false);
    }

    Tracker.ClearEventLog();
    Tracker.NotifyReleased(0, 0.30);
    Tracker.Update(
        0.30, 0.0f, FVector2D::ZeroVector, Viewport, Mode, true, {});
    const TArray<FRicocheyMobileTouchTrackerEvent>& E3 = Tracker.GetEventLog();
    TestEqual(TEXT("zero-touch sequence: final END"), E3.Num(), 1);
    if (E3.Num() > 0)
    {
        CheckEvent(E3[0], ERicocheyMobileTouchTrackerEventType::Ended, 0, false, true, 0, INDEX_NONE, false, false);
    }

    Tracker.Reset(FVector2D::ZeroVector);
    Tracker.Update(
        0.40, 0.0f, FVector2D::ZeroVector, Viewport, Mode, true,
        {
            Touch(0, 500.0f, 500.0f, false, true, true),
            Touch(1, 760.0f, 700.0f, false, true, true),
            Touch(2, 200.0f, 700.0f, false, true, true),
        });
    const TArray<FRicocheyMobileTouchTrackerEvent>& E4 = Tracker.GetEventLog();
    TestEqual(TEXT("3-touch sequence: three START events"), E4.Num(), 3);
    if (E4.Num() > 2)
    {
        // Tous les événements d'une même image publient son état final.
        CheckEvent(E4[0], ERicocheyMobileTouchTrackerEventType::Started, 0, false, true, 3, 0, false, false);
        CheckEvent(E4[1], ERicocheyMobileTouchTrackerEventType::Started, 1, false, true, 3, 0, false, false);
        CheckEvent(E4[2], ERicocheyMobileTouchTrackerEventType::Started, 2, false, true, 3, 0, false, false);
    }

    Tracker.ClearEventLog();
    Tracker.NotifyReleased(2, 0.45);
    Tracker.NotifyReleased(1, 0.45);
    Tracker.Update(
        0.45, 0.0f, FVector2D::ZeroVector, Viewport, Mode, true,
        {Touch(0, 500.0f, 500.0f)});
    const TArray<FRicocheyMobileTouchTrackerEvent>& E5 = Tracker.GetEventLog();
    TestEqual(TEXT("2->1 transition after ordered releases"), E5.Num(), 2);
    if (E5.Num() > 1)
    {
        CheckEvent(E5[0], ERicocheyMobileTouchTrackerEventType::Ended, 1, false, true, 1, 0, false, false);
        CheckEvent(E5[1], ERicocheyMobileTouchTrackerEventType::Ended, 2, false, true, 1, 0, false, false);
    }

    Tracker.ClearEventLog();
    Tracker.Reset(FVector2D::ZeroVector);
    Tracker.Update(
        0.50, 0.0f, FVector2D::ZeroVector, Viewport, Mode, true,
        {Touch(0, 500.0f, 500.0f, false, true, true)});
    const TArray<FRicocheyMobileTouchTrackerEvent>& E5a = Tracker.GetEventLog();
    TestEqual(TEXT("touch-start state is preserved before capture lost"), E5a.Num(), 1);

    Tracker.ClearEventLog();
    Tracker.Update(
        0.52, 0.02f, FVector2D::ZeroVector, Viewport, Mode, true,
        {Touch(0, 520.0f, 500.0f, false, true, false, true, true)});
    const TArray<FRicocheyMobileTouchTrackerEvent>& E5b = Tracker.GetEventLog();
    TestEqual(TEXT("first move is emitted as TouchFirstMove + optional Moved"), E5b.Num(), 2);
    if (E5b.Num() > 1)
    {
        CheckEvent(E5b[0], ERicocheyMobileTouchTrackerEventType::TouchFirstMove, 0, false, true, 1, 0, false, false);
        CheckEvent(E5b[1], ERicocheyMobileTouchTrackerEventType::Moved, 0, false, true, 1, 0, false, false);
    }

    Tracker.ClearEventLog();
    Tracker.NotifyCaptureLost(0, 0.55);
    Tracker.Update(
        0.55, 0.0f, FVector2D::ZeroVector, Viewport, Mode, true, {});
    const TArray<FRicocheyMobileTouchTrackerEvent>& E6 = Tracker.GetEventLog();
    TestEqual(TEXT("capture lost emits CAPTURE_LOST terminal event"), E6.Num(), 1);
    if (E6.Num() > 0)
    {
        CheckEvent(E6[0], ERicocheyMobileTouchTrackerEventType::CaptureLost, 0, false, true, 0, INDEX_NONE, false, false);
    }

    Tracker.ClearEventLog();
    Tracker.Update(
        0.60, 0.0f, FVector2D::ZeroVector, Viewport, Mode, true,
        {Touch(0, 500.0f, 500.0f, false, true, true)});
    Tracker.ClearEventLog();
    Tracker.NotifyCaptureLost(0, 0.65);
    Tracker.NotifyReleased(0, 0.65);
    Tracker.Update(
        0.65, 0.0f, FVector2D::ZeroVector, Viewport, Mode, true, {});
    const TArray<FRicocheyMobileTouchTrackerEvent>& E7 = Tracker.GetEventLog();
    TestEqual(TEXT("capture-lost + release same frame stays one terminal event"), E7.Num(), 1);
    if (E7.Num() > 0)
    {
        TestTrue(TEXT("terminal touch event is ENDED or CAPTURE_LOST"),
            E7[0].Type == ERicocheyMobileTouchTrackerEventType::Ended
            || E7[0].Type == ERicocheyMobileTouchTrackerEventType::CaptureLost);
    }

    Tracker.Update(
        0.70, 0.0f, FVector2D::ZeroVector, Viewport, Mode, true,
        {
            Touch(0, 500.0f, 500.0f, false, true, true),
            Touch(1, 760.0f, 700.0f, false, true, true),
        });
    Tracker.Reset(FVector2D::ZeroVector);
    Tracker.ClearEventLog();
    const FRicocheyMobileFrame ResetFrame = Tracker.Update(
        0.80, 0.0f, FVector2D::ZeroVector, Viewport, Mode, true, {});
    TestEqual(TEXT("focus lost resets gameplay touch count"), ResetFrame.GameplayTouchCount, 0);
    TestEqual(TEXT("focus lost resets primary finger"), ResetFrame.PrimaryFingerIndex, INDEX_NONE);
    TestFalse(TEXT("focus lost resets advance"), ResetFrame.bAdvance);
    TestFalse(TEXT("focus lost resets boost"), ResetFrame.bBoost);
    TestEqual(TEXT("focus reset clears event log"), Tracker.GetEventLog().Num(), 0);

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRicocheyMobileNormalHumanSequenceTest,
    "Ricochey.Input.Mobile.HumanSequence.Normal",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheyMobileNormalHumanSequenceTest::RunTest(const FString& Parameters)
{
    static_cast<void>(Parameters);
    constexpr ERicocheyMobileControlMode Mode = ERicocheyMobileControlMode::Normal;
    const FVector2D Viewport(1000.0f, 1000.0f);
    FRicocheyMobileTouchTracker Tracker;
    Tracker.Reset(FVector2D::ZeroVector);

    FRicocheyMobileFrame Frame = Tracker.Update(
        0.00, 0.0f, FVector2D::ZeroVector, Viewport, Mode, true,
        {Touch(0, 500.0f, 500.0f)});
    TestEqual(TEXT("First physical finger owns aim"), Frame.PrimaryFingerIndex, 0);
    TestEqual(TEXT("One gameplay finger counted"), Frame.GameplayTouchCount, 1);
    TestFalse(TEXT("One finger does not move corridor"), Frame.bAdvance);

    Frame = Tracker.Update(
        0.10, 0.10f, Frame.PaddleTarget, Viewport, Mode, true,
        {Touch(0, 600.0f, 450.0f)});
    TestTrue(TEXT("Relative drag gain and inverted screen Y match Unreal space"),
        Near(Frame.PaddleTarget, FVector2D(0.30f, 0.15f)));

    Frame = Tracker.Update(
        0.20, 0.10f, Frame.PaddleTarget, Viewport, Mode, true,
        {Touch(0, 600.0f, 450.0f), Touch(1, 760.0f, 700.0f)});
    TestFalse(TEXT("Second aiming finger never starts advance"), Frame.bAdvance);
    TestFalse(TEXT("Second aiming finger never starts boost"), Frame.bBoost);

    Frame = Tracker.Update(
        0.30, 0.10f, Frame.PaddleTarget, Viewport, Mode, true,
        {Touch(0, 600.0f, 450.0f), Touch(1, 760.0f, 700.0f), Touch(2, 200.0f, 700.0f)});
    TestFalse(TEXT("Third aiming finger never starts boost"), Frame.bBoost);

    Frame = Tracker.Update(
        0.40, 0.10f, Frame.PaddleTarget, Viewport, Mode, true,
        {Touch(1, 760.0f, 700.0f)});
    const FVector2D FrozenTarget = Frame.PaddleTarget;
    TestEqual(TEXT("Lifting primary does not promote an already-held secondary"),
        Frame.PrimaryFingerIndex, INDEX_NONE);
    TestFalse(TEXT("Remaining single secondary stops advance"), Frame.bAdvance);

    Frame = Tracker.Update(
        0.45, 0.05f, FrozenTarget, Viewport, Mode, true,
        {Touch(1, 100.0f, 100.0f)});
    TestEqual(TEXT("Moving old secondary cannot teleport paddle"),
        Frame.PrimaryFingerIndex, INDEX_NONE);
    TestTrue(TEXT("Paddle freezes when primary lifts"), Near(Frame.PaddleTarget, FrozenTarget));

    Frame = Tracker.Update(
        0.50, 0.05f, FrozenTarget, Viewport, Mode, true,
        {Touch(1, 100.0f, 100.0f), Touch(2, 400.0f, 400.0f)});
    TestEqual(TEXT("A genuinely new finger may become primary"), Frame.PrimaryFingerIndex, 2);
    TestFalse(TEXT("Two gameplay fingers still never advance"), Frame.bAdvance);

    // Un doigt HUD ne participe jamais au tracker de visee.
    Tracker.Reset(FVector2D::ZeroVector);
    Frame = Tracker.Update(
        1.00, 0.0f, FVector2D::ZeroVector, Viewport, Mode, true,
        {Touch(0, 50.0f, 950.0f, true), Touch(1, 500.0f, 500.0f)});
    TestEqual(TEXT("HUD touch excluded from gameplay count"), Frame.GameplayTouchCount, 1);
    TestEqual(TEXT("Gameplay finger, not HUD finger, owns aim"), Frame.PrimaryFingerIndex, 1);
    TestFalse(TEXT("Pause touch cannot accidentally advance"), Frame.bAdvance);
    Frame = Tracker.Update(
        1.10, 0.10f, Frame.PaddleTarget, Viewport, Mode, true,
        {Touch(0, 50.0f, 950.0f, true), Touch(1, 500.0f, 500.0f), Touch(2, 800.0f, 500.0f)});
    TestEqual(TEXT("Only two real gameplay fingers counted"), Frame.GameplayTouchCount, 2);
    TestFalse(TEXT("Two real aiming fingers never advance"), Frame.bAdvance);
    TestFalse(TEXT("HUD contact never creates a false third-finger boost"), Frame.bBoost);

    // Rotation : reinitialiser sur la position courante puis revoir le doigt
    // encore pose ne doit produire aucun saut de coordonnees.
    Tracker.Reset(Frame.PaddleTarget);
    const FVector2D BeforeRotate = Frame.PaddleTarget;
    Frame = Tracker.Update(
        1.20, 0.0f, BeforeRotate, FVector2D(1000.0f, 600.0f), Mode, true,
        {Touch(1, 500.0f, 300.0f)});
    TestTrue(TEXT("Orientation reanchors without paddle jump"),
        Near(Frame.PaddleTarget, BeforeRotate));

    // Regression iPhone reelle : la simulation peut etre un pas fixe derriere
    // la cible tactile au moment d'un nouveau TouchStarted. Le retoucher ne
    // doit surtout pas remplacer la cible persistante par ce snapshot obsolete.
    const FVector2D PersistedTarget(0.55f, -0.35f);
    Tracker.Reset(PersistedTarget);
    Frame = Tracker.Update(
        2.00, 0.0f, FVector2D::ZeroVector, Viewport, Mode, true,
        {Touch(0, 830.0f, 220.0f)});
    TestTrue(TEXT("Touch-down never recenters paddle from a stale simulation frame"),
        Near(Frame.PaddleTarget, PersistedTarget));
    Frame = Tracker.Update(
        2.05, 0.05f, FVector2D::ZeroVector, Viewport, Mode, true,
        {Touch(0, 880.0f, 270.0f)});
    TestTrue(TEXT("Only finger delta moves paddle after retouch"),
        Near(Frame.PaddleTarget, FVector2D(0.70f, -0.50f)));

    // UIKit peut livrer START + FIRST_MOVE + MOVE avant le premier Tick Unreal.
    // La position de départ physique doit rester l'ancre du glissé maintenu,
    // même si le snapshot reçu contient déjà la position courante.
    const FVector2D BatchedAnchor(-0.20f, -0.10f);
    Tracker.Reset(BatchedAnchor);
    FRicocheyMobileTouchSample Batched = Touch(
        9, 760.0f, 420.0f, false, true, true, true, true);
    Batched.StartScreenPosition = FVector2D(500.0f, 500.0f);
    Batched.bHasStartScreenPosition = true;
    Frame = Tracker.Update(
        3.00, 0.0f, BatchedAnchor, Viewport, Mode, true, {Batched});
    TestTrue(TEXT("Coalesced first drag keeps the physical touch-down anchor"),
        Near(Frame.PaddleTarget, FVector2D(0.58f, 0.14f)));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRicocheyMobileBoostReleaseRegressionTest,
    "Ricochey.Input.Mobile.HumanSequence.BoostReleaseNoLatch",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheyMobileBoostReleaseRegressionTest::RunTest(const FString& Parameters)
{
    static_cast<void>(Parameters);
    constexpr ERicocheyMobileControlMode Mode = ERicocheyMobileControlMode::Normal;
    const FVector2D Viewport(1170.0f, 2532.0f);
    FRicocheyMobileTouchTracker Tracker;
    Tracker.Reset(FVector2D(0.42f, -0.18f));

    FRicocheyMobileFrame Frame = Tracker.Update(
        0.00, 0.0f, FVector2D(0.42f, -0.18f), Viewport, Mode, true,
        {Touch(0, 500.0f, 900.0f), Touch(1, 850.0f, 1600.0f), Touch(2, 250.0f, 1900.0f)});
    TestFalse(TEXT("Three aiming fingers cannot engage advance"), Frame.bAdvance);
    TestFalse(TEXT("Three aiming fingers cannot engage boost"), Frame.bBoost);

    const FRicocheyMobileDrive HeldThrottleBoost =
        FRicocheyMobileControls::DriveFromThrottleLevel(true, 2);
    TestTrue(TEXT("Held virtual throttle engages advance"), HeldThrottleBoost.bAdvance);
    TestTrue(TEXT("Held virtual throttle engages boost"), HeldThrottleBoost.bBoost);

    Tracker.NotifyReleased(2, 0.005);
    Frame = Tracker.Update(
        0.005, 0.005f, Frame.PaddleTarget, Viewport, Mode, true,
        {Touch(0, 500.0f, 900.0f, false, true, false),
         Touch(1, 850.0f, 1600.0f, false, true, false)});
    TestEqual(TEXT("Releasing third finger leaves exactly two contacts"),
        Frame.GameplayTouchCount, 2);
    TestFalse(TEXT("Three-to-two aiming transition remains stopped"), Frame.bAdvance);
    TestFalse(TEXT("Three-to-two aiming transition remains without boost"), Frame.bBoost);

    Tracker.NotifyReleased(1, 0.008);
    Frame = Tracker.Update(
        0.008, 0.003f, Frame.PaddleTarget, Viewport, Mode, true,
        {Touch(0, 500.0f, 900.0f, false, true, false)});
    TestEqual(TEXT("Releasing second finger leaves exactly one contact"),
        Frame.GameplayTouchCount, 1);
    TestFalse(TEXT("Two-to-one transition cuts advance immediately"), Frame.bAdvance);
    TestFalse(TEXT("Two-to-one transition keeps boost off"), Frame.bBoost);

    Tracker.Reset(FVector2D(0.42f, -0.18f));
    Frame = Tracker.Update(
        0.009, 0.0f, FVector2D(0.42f, -0.18f), Viewport, Mode, true,
        {Touch(0, 500.0f, 900.0f), Touch(1, 850.0f, 1600.0f), Touch(2, 250.0f, 1900.0f)});
    Frame = Tracker.Update(
        0.01, 0.01f, Frame.PaddleTarget, Viewport, Mode, true, {});
    TestEqual(TEXT("All gameplay contacts are released"), Frame.GameplayTouchCount, 0);
    TestFalse(TEXT("Boost release stops boost on the very next frame"), Frame.bBoost);
    TestFalse(TEXT("Boost release stops advance on the very next frame"), Frame.bAdvance);

    for (int32 FrameIndex = 0; FrameIndex < 240; ++FrameIndex)
    {
        Frame = Tracker.Update(
            0.02 + FrameIndex / 120.0,
            1.0f / 120.0f,
            Frame.PaddleTarget,
            Viewport,
            Mode,
            true,
            {});
    }
    TestFalse(TEXT("Release remains stopped after two seconds at 120 Hz"), Frame.bAdvance);
    TestFalse(TEXT("Boost cannot relatch without a new contact"), Frame.bBoost);

    FRicocheyMobileDrive StoppedTouch;
    const FRicocheyMobileDrive ReleasedThrottle =
        FRicocheyMobileControls::DriveFromThrottleLevel(true, 0);
    TestFalse(TEXT("Virtual throttle END clears advance atomically"), ReleasedThrottle.bAdvance);
    TestFalse(TEXT("Virtual throttle END clears boost atomically"), ReleasedThrottle.bBoost);
    const FRicocheyMobileDrive IosDrive = FRicocheyMobileControls::MergeHybridDrive(
        StoppedTouch,
        false,
        false,
        false,
        false);
    TestFalse(TEXT("Released explicit actions keep advance stopped"), IosDrive.bAdvance);
    TestFalse(TEXT("Released explicit actions keep boost stopped"), IosDrive.bBoost);

    const FRicocheyMobileDrive ExternalKeyboardBoost = FRicocheyMobileControls::MergeHybridDrive(
        StoppedTouch,
        false,
        true,
        false,
        false);
    TestTrue(TEXT("External keyboard boost remains available on iOS"), ExternalKeyboardBoost.bBoost);
    TestTrue(TEXT("Boost always implies advance"), ExternalKeyboardBoost.bAdvance);

    const FRicocheyMobileDrive HeldActionBoost = FRicocheyMobileControls::MergeHybridDrive(
        StoppedTouch,
        false,
        false,
        false,
        true);
    TestTrue(TEXT("A held BOOST action drives only while present"), HeldActionBoost.bBoost);
    const FRicocheyMobileDrive ReleasedActionBoost = FRicocheyMobileControls::MergeHybridDrive(
        StoppedTouch,
        false,
        false,
        false,
        false);
    TestFalse(TEXT("Releasing BOOST clears it on the next frame"), ReleasedActionBoost.bBoost);
    TestFalse(TEXT("Releasing BOOST cannot leave auto-advance"), ReleasedActionBoost.bAdvance);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRicocheyMobilePaddleGrabRegressionTest,
    "Ricochey.Input.Mobile.HumanSequence.PaddleOnlyNoTeleport",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheyMobilePaddleGrabRegressionTest::RunTest(const FString& Parameters)
{
    static_cast<void>(Parameters);
    constexpr ERicocheyMobileControlMode Mode = ERicocheyMobileControlMode::Normal;
    const FVector2D Viewport(1170.0f, 2532.0f);
    FRicocheyMobileTouchTracker Tracker;
    Tracker.Reset(FVector2D(0.35f, -0.20f));

    FRicocheyMobileFrame Frame = Tracker.Update(
        0.00, 0.0f, FVector2D(0.35f, -0.20f), Viewport, Mode, true,
        {Touch(0, 585.0f, 1266.0f, false, true)});
    TestEqual(TEXT("A touch starting on the paddle owns aim"), Frame.PrimaryFingerIndex, 0);
    TestTrue(TEXT("Paddle contact never recenters on touch-down"),
        Near(Frame.PaddleTarget, FVector2D(0.35f, -0.20f)));

    Frame = Tracker.Update(
        0.10, 0.10f, Frame.PaddleTarget, Viewport, Mode, true,
        {Touch(0, 685.0f, 1166.0f, false, true)});
    const FVector2D MovedTarget = Frame.PaddleTarget;
    TestFalse(TEXT("A real drag changed the target"),
        Near(MovedTarget, FVector2D(0.35f, -0.20f)));

    // L'Ended evenementiel precede le poll iOS. Le meme index peut etre
    // recycle immediatement tres loin : il doit repartir sans ancienne ancre.
    Tracker.NotifyReleased(0, 0.11);
    Frame = Tracker.Update(
        0.12, 0.01f, MovedTarget, Viewport, Mode, true,
        {Touch(0, 1000.0f, 2300.0f, false, false)});
    TestEqual(TEXT("Touch outside paddle cannot take aim"), Frame.PrimaryFingerIndex, INDEX_NONE);
    TestTrue(TEXT("Reused finger index cannot teleport paddle"),
        Near(Frame.PaddleTarget, MovedTarget));
    TestFalse(TEXT("One off-paddle touch cannot auto-advance"), Frame.bAdvance);

    Frame = Tracker.Update(
        0.13, 0.01f, Frame.PaddleTarget, Viewport, Mode, true,
        {
            Touch(0, 1000.0f, 2300.0f, false, false),
            Touch(1, 900.0f, 2200.0f, false, false),
            Touch(2, 800.0f, 2100.0f, false, false),
        });
    TestEqual(TEXT("Off-paddle fingers never steal aim"), Frame.PrimaryFingerIndex, INDEX_NONE);
    TestFalse(TEXT("Off-paddle fingers never advance"), Frame.bAdvance);
    TestFalse(TEXT("Off-paddle fingers never boost"), Frame.bBoost);

    Tracker.NotifyReleased(0, 0.14);
    Tracker.NotifyReleased(1, 0.14);
    Tracker.NotifyReleased(2, 0.14);
    Frame = Tracker.Update(
        0.15, 0.01f, Frame.PaddleTarget, Viewport, Mode, true, {});
    TestEqual(TEXT("Event releases remove every gameplay finger immediately"),
        Frame.GameplayTouchCount, 0);
    TestFalse(TEXT("Event releases stop advance immediately"), Frame.bAdvance);
    TestFalse(TEXT("Event releases stop boost immediately"), Frame.bBoost);

    const FVector2D BeforeFreshGrab = Frame.PaddleTarget;
    Frame = Tracker.Update(
        0.20, 0.05f, BeforeFreshGrab, Viewport, Mode, true,
        {Touch(4, 650.0f, 1200.0f, false, true)});
    TestEqual(TEXT("Fresh paddle contact can aim again"), Frame.PrimaryFingerIndex, 4);
    TestTrue(TEXT("Fresh paddle contact starts from current target without jump"),
        Near(Frame.PaddleTarget, BeforeFreshGrab));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRicocheyMobileSimpleHumanSequenceTest,
    "Ricochey.Input.Mobile.HumanSequence.OneFinger",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheyMobileSimpleHumanSequenceTest::RunTest(const FString& Parameters)
{
    static_cast<void>(Parameters);
    constexpr ERicocheyMobileControlMode Mode = ERicocheyMobileControlMode::OneFinger;
    const FVector2D Viewport(1170.0f, 2532.0f);
    FRicocheyMobileTouchTracker Tracker;
    Tracker.Reset(FVector2D::ZeroVector);

    FRicocheyMobileFrame Frame = Tracker.Update(
        0.00, 0.0f, FVector2D::ZeroVector, Viewport, Mode, true,
        {Touch(0, 585.0f, 1266.0f)});
    TestFalse(TEXT("Held first finger aims without advancing"), Frame.bAdvance);
    TestFalse(TEXT("Held first finger aims without boosting"), Frame.bBoost);

    Frame = Tracker.Update(
        0.10, 0.10f, Frame.PaddleTarget, Viewport, Mode, true, {});
    TestFalse(TEXT("Release remains stopped"), Frame.bAdvance);
    TestTrue(TEXT("First short tap emits launch/replay pulse"), Frame.bLaunchPulse);

    Tracker.Update(
        0.25, 0.15f, Frame.PaddleTarget, Viewport, Mode, true,
        {Touch(0, 585.0f, 1266.0f)});
    Frame = Tracker.Update(
        0.35, 0.10f, Frame.PaddleTarget, Viewport, Mode, true, {});
    TestTrue(TEXT("A second short tap remains a launch/replay action"), Frame.bLaunchPulse);
    TestFalse(TEXT("A double tap never starts propulsion"), Frame.bAdvance);
    TestFalse(TEXT("A double tap never starts boost"), Frame.bBoost);

    Frame = Tracker.Update(
        1.25, 0.90f, Frame.PaddleTarget, Viewport, Mode, true,
        {Touch(7, 700.0f, 2400.0f, true)});
    TestEqual(TEXT("Explicit HUD button is not a gameplay finger"), Frame.GameplayTouchCount, 0);
    TestFalse(TEXT("HUD provenance alone does not create propulsion"), Frame.bAdvance);
    TestFalse(TEXT("HUD provenance alone does not create boost"), Frame.bBoost);

    // Un maintien ou un vrai glisse n'est pas interprete comme tap.
    Tracker.Reset(FVector2D::ZeroVector);
    Tracker.Update(
        2.00, 0.0f, FVector2D::ZeroVector, Viewport, Mode, true,
        {Touch(0, 100.0f, 100.0f)});
    Frame = Tracker.Update(
        2.30, 0.30f, Frame.PaddleTarget, Viewport, Mode, true, {});
    TestFalse(TEXT("Long hold does not launch on release"), Frame.bLaunchPulse);

    Tracker.Reset(FVector2D::ZeroVector);
    Tracker.Update(
        3.00, 0.0f, FVector2D::ZeroVector, Viewport, Mode, true,
        {Touch(0, 100.0f, 100.0f)});
    Tracker.Update(
        3.05, 0.05f, FVector2D::ZeroVector, Viewport, Mode, true,
        {Touch(0, 112.0f, 100.0f)});
    Tracker.Update(
        3.10, 0.05f, FVector2D::ZeroVector, Viewport, Mode, true,
        {Touch(0, 124.0f, 100.0f)});
    Frame = Tracker.Update(
        3.15, 0.05f, FVector2D::ZeroVector, Viewport, Mode, true, {});
    TestFalse(TEXT("Cumulative drag over 20 px is not a tap"), Frame.bLaunchPulse);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRicocheyMobileHapticCadenceTest,
    "Ricochey.Input.Mobile.HapticCadence",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheyMobileHapticCadenceTest::RunTest(const FString& Parameters)
{
    static_cast<void>(Parameters);
    const FRicocheyHapticProfile Light =
        FRicocheyMobileControls::TuneHaptic(0.10f, 0.30f, true);
    const FRicocheyHapticProfile Medium =
        FRicocheyMobileControls::TuneHaptic(0.50f, 0.30f, true);
    const FRicocheyHapticProfile Heavy =
        FRicocheyMobileControls::TuneHaptic(0.95f, 0.30f, true);
    TestTrue(TEXT("Mobile light pulse is crisp"), Light.DurationSeconds <= 0.025f);
    TestTrue(TEXT("Mobile medium pulse is short"), Medium.DurationSeconds <= 0.050f);
    TestTrue(TEXT("Mobile heavy pulse stays under 80 ms"), Heavy.DurationSeconds <= 0.080f);
    TestTrue(TEXT("Haptic strength remains ordered"),
        Light.Amplitude < Medium.Amplitude && Medium.Amplitude < Heavy.Amplitude);

    TestTrue(TEXT("First haptic always plays"),
        FRicocheyMobileControls::ShouldPlayHaptic(10.0, -1.0, Light.Amplitude, 0.0f, Light.MinimumGapSeconds));
    TestFalse(TEXT("Repeated light haptic inside cooldown is suppressed"),
        FRicocheyMobileControls::ShouldPlayHaptic(
            10.01, 10.0, Light.Amplitude, Light.Amplitude, Light.MinimumGapSeconds));
    TestTrue(TEXT("Heavy impact preempts a recent light pulse"),
        FRicocheyMobileControls::ShouldPlayHaptic(
            10.01, 10.0, Heavy.Amplitude, Light.Amplitude, Heavy.MinimumGapSeconds));
    TestTrue(TEXT("Pulse plays again after cooldown"),
        FRicocheyMobileControls::ShouldPlayHaptic(
            10.20, 10.0, Light.Amplitude, Light.Amplitude, Light.MinimumGapSeconds));

    const FRicocheyHapticProfile Desktop =
        FRicocheyMobileControls::TuneHaptic(0.63f, 0.24f, false);
    TestEqual(TEXT("Desktop amplitude is preserved"), Desktop.Amplitude, 0.63f, 0.001f);
    TestEqual(TEXT("Desktop duration is preserved"), Desktop.DurationSeconds, 0.24f, 0.001f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRicocheyCockpitResetNoResurrectionTest,
    "Ricochey.Input.Mobile.CockpitResetCannotResurrectDrive",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheyCockpitResetNoResurrectionTest::RunTest(const FString& Parameters)
{
    static_cast<void>(Parameters);
    // REGRESSION 18/07 : le controleur vidait ses verrous (rotation de l'ecran
    // avec un pouce encore pose) SANS vider le latch du cockpit. Les deux etats
    // divergeaient : le bouton restait dessine allume mais n'agissait plus, et
    // le moindre evenement suivant — y compris le RELACHE d'un AUTRE doigt —
    // republiait le role perime et RALLUMAIT la commande toute seule.
    // Invariant vise : apres un Reset, plus rien ne peut ressusciter la
    // commande sans un NOUVEL appui.
    FRicocheyCockpitTouchState Cockpit;
    Cockpit.Press(1, ERicocheyCockpitTouchButton::AdvanceLeft);
    Cockpit.Press(2, ERicocheyCockpitTouchButton::Boost);
    FRicocheyMobileDrive Drive = Cockpit.ResolveDrive(true);
    TestTrue(TEXT("Two thumbs drive advance"), Drive.bAdvance);
    TestTrue(TEXT("Two thumbs drive boost"), Drive.bBoost);

    // Rotation : le correctif fait passer CancelTouchActions -> Reset().
    Cockpit.Reset();
    Drive = Cockpit.ResolveDrive(true);
    TestFalse(TEXT("Reset clears advance"), Drive.bAdvance);
    TestFalse(TEXT("Reset clears boost"), Drive.bBoost);
    TestFalse(TEXT("Reset leaves no pressed button"), Cockpit.HasAnyPressed());

    // LE bug : relacher un doigt encore reference republiait le role restant.
    Cockpit.Release(2);
    Drive = Cockpit.ResolveDrive(true);
    TestFalse(TEXT("Releasing a stale finger cannot re-ignite advance"), Drive.bAdvance);
    TestFalse(TEXT("Releasing a stale finger cannot re-ignite boost"), Drive.bBoost);

    Cockpit.Release(1);
    Drive = Cockpit.ResolveDrive(true);
    TestFalse(TEXT("Releasing the last stale finger stays inert"), Drive.bAdvance);
    TestFalse(TEXT("Releasing the last stale finger stays inert (boost)"), Drive.bBoost);

    // Seul un NOUVEL appui reactive la commande.
    Cockpit.Press(3, ERicocheyCockpitTouchButton::AdvanceRight);
    Drive = Cockpit.ResolveDrive(true);
    TestTrue(TEXT("A fresh press re-arms advance"), Drive.bAdvance);
    TestFalse(TEXT("A fresh advance press does not boost"), Drive.bBoost);
    return true;
}

#endif
