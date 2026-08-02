#include "RicocheyMobileControls.h"

DEFINE_LOG_CATEGORY_STATIC(LogRicocheyTouch, Log, All);

namespace
{
const TCHAR* LexTouchEventType(const ERicocheyMobileTouchTrackerEventType Type)
{
    switch (Type)
    {
    case ERicocheyMobileTouchTrackerEventType::Started:
        return TEXT("START");
    case ERicocheyMobileTouchTrackerEventType::TouchFirstMove:
        return TEXT("FIRST_MOVE");
    case ERicocheyMobileTouchTrackerEventType::Moved:
        return TEXT("MOVE");
    case ERicocheyMobileTouchTrackerEventType::Ended:
        return TEXT("END");
    case ERicocheyMobileTouchTrackerEventType::CaptureLost:
        return TEXT("CAPTURE_LOST");
    default:
        return TEXT("UNKNOWN");
    }
}
}

void FRicocheyCockpitTouchState::Press(
    const int32 PointerIndex,
    const ERicocheyCockpitTouchButton Button)
{
    if (PointerIndex != INDEX_NONE)
    {
        PointerRoles.Add(PointerIndex, Button);
    }
}

void FRicocheyCockpitTouchState::Release(const int32 PointerIndex)
{
    PointerRoles.Remove(PointerIndex);
}

void FRicocheyCockpitTouchState::Reset()
{
    PointerRoles.Reset();
}

void FRicocheyCockpitTouchState::HandleSlateTransition(
    const bool bApplicationActive)
{
    if (!bApplicationActive)
    {
        Reset();
    }
}

bool FRicocheyCockpitTouchState::IsPressed(
    const ERicocheyCockpitTouchButton Button) const
{
    for (const TPair<int32, ERicocheyCockpitTouchButton>& Pair : PointerRoles)
    {
        if (Pair.Value == Button)
        {
            return true;
        }
    }
    return false;
}

bool FRicocheyCockpitTouchState::HasAnyPressed() const
{
    return !PointerRoles.IsEmpty();
}

int32 FRicocheyCockpitTouchState::NumPressed() const
{
    return PointerRoles.Num();
}

FRicocheyMobileDrive FRicocheyCockpitTouchState::ResolveDrive(
    const bool bPlaying) const
{
    return FRicocheyMobileControls::DriveFromCockpitButtons(
        bPlaying,
        IsPressed(ERicocheyCockpitTouchButton::AdvanceLeft),
        IsPressed(ERicocheyCockpitTouchButton::Boost),
        IsPressed(ERicocheyCockpitTouchButton::AdvanceRight));
}

FRicocheyMobileDrive FRicocheyMobileControls::Drive(
    const ERicocheyMobileControlMode Mode,
    const bool bPlaying,
    const int32 GameplayTouchCount)
{
    static_cast<void>(Mode);
    static_cast<void>(GameplayTouchCount);
    FRicocheyMobileDrive Result;
    if (!bPlaying)
    {
        return Result;
    }

    // Depuis la v4, aucun contact de visee ne propulse le tunnel. Depuis la
    // v5, les trois boutons de cockpit forment une voie HUD indépendante.
    return Result;
}

FRicocheyMobileDrive FRicocheyMobileControls::DriveFromThrottleLevel(
    const bool bPlaying,
    const int32 ThrottleLevel)
{
    FRicocheyMobileDrive Result;
    if (!bPlaying)
    {
        return Result;
    }

    const int32 Level = FMath::Clamp(
        ThrottleLevel,
        static_cast<int32>(ERicocheyThrottleLevel::Idle),
        static_cast<int32>(ERicocheyThrottleLevel::Boost));
    Result.bBoost = Level >= static_cast<int32>(ERicocheyThrottleLevel::Boost);
    Result.bAdvance = Level >= static_cast<int32>(ERicocheyThrottleLevel::Advance)
        || Result.bBoost;
    return Result;
}

FRicocheyMobileDrive FRicocheyMobileControls::DriveFromCockpitButtons(
    const bool bPlaying,
    const bool bAdvanceLeft,
    const bool bBoost,
    const bool bAdvanceRight)
{
    FRicocheyMobileDrive Result;
    if (!bPlaying)
    {
        return Result;
    }

    Result.bBoost = bBoost;
    Result.bAdvance = bAdvanceLeft || bAdvanceRight || bBoost;
    return Result;
}

int32 FRicocheyMobileControls::ClampThrottleStyle(const int32 StyleIndex)
{
    return FMath::Clamp(StyleIndex, 0, ThrottleStyleCount - 1);
}

int32 FRicocheyMobileControls::ClampThrottlePosition(const int32 PositionIndex)
{
    return FMath::Clamp(PositionIndex, 0, ThrottlePositionCount - 1);
}

bool FRicocheyMobileControls::IsRelativeThrottleStyle(const int32 StyleIndex)
{
    // Les styles pairs sont des leviers a glissement relatif. Les styles
    // impairs sont des pads a deux zones. Le dessin peut changer librement :
    // les deux familles partagent cette seule machine d'etat testable.
    return ClampThrottleStyle(StyleIndex) % 2 == 0;
}

bool FRicocheyMobileControls::ShouldPreserveCapturedGesture(
    const bool bGameplayScreen,
    const bool bPaused,
    const bool bHasCapturedGesture,
    const bool bApplicationActive)
{
    return bGameplayScreen
        && !bPaused
        && bHasCapturedGesture
        && bApplicationActive;
}

bool FRicocheyMobileControls::UsesExclusiveSlateCapture(
    const ERicocheySlateTouchRole Role)
{
    static_cast<void>(Role);
    // Le widget recouvre tout l'écran : hit-test et MOVE restent sur lui sans
    // capture. Ne jamais introduire une capture par doigt sur iOS.
    return false;
}

int32 FRicocheyMobileControls::ResolveThrottleLevel(
    const int32 StyleIndex,
    const FVector2D& Start,
    const FVector2D& Current,
    const int32 PreviousLevel,
    const bool bNewPress)
{
    const int32 Style = ClampThrottleStyle(StyleIndex);
    const int32 Previous = FMath::Clamp(
        PreviousLevel,
        static_cast<int32>(ERicocheyThrottleLevel::Idle),
        static_cast<int32>(ERicocheyThrottleLevel::Boost));
    const FVector2D SafeStart(
        FMath::Clamp(Start.X, 0.0, 1.0),
        FMath::Clamp(Start.Y, 0.0, 1.0));
    const FVector2D SafeCurrent(
        FMath::Clamp(Current.X, -0.25, 1.25),
        FMath::Clamp(Current.Y, -0.25, 1.25));

    if (IsRelativeThrottleStyle(Style))
    {
        // Un appui sur un levier commence toujours en AVANCE : le BOOST est un
        // geste volontaire vers le haut. L'hysteresis permet de redescendre
        // sans papillonnement autour du seuil.
        if (bNewPress || Previous == static_cast<int32>(ERicocheyThrottleLevel::Idle))
        {
            return static_cast<int32>(ERicocheyThrottleLevel::Advance);
        }
        static constexpr float Thresholds[5] = {0.20f, 0.16f, 0.24f, 0.18f, 0.22f};
        const float Threshold = Thresholds[Style / 2];
        const float UpwardTravel = static_cast<float>(SafeStart.Y - SafeCurrent.Y);
        const float ReleaseThreshold = FMath::Max(0.04f, Threshold - 0.07f);
        if (Previous >= static_cast<int32>(ERicocheyThrottleLevel::Boost))
        {
            return UpwardTravel >= ReleaseThreshold
                ? static_cast<int32>(ERicocheyThrottleLevel::Boost)
                : static_cast<int32>(ERicocheyThrottleLevel::Advance);
        }
        return UpwardTravel >= Threshold
            ? static_cast<int32>(ERicocheyThrottleLevel::Boost)
            : static_cast<int32>(ERicocheyThrottleLevel::Advance);
    }

    // Pads a deux zones : la moitie haute est BOOST, la basse AVANCE. Une
    // petite bande d'hysteresis stabilise le doigt qui repose sur la frontiere.
    static constexpr float SplitThresholds[5] = {0.42f, 0.50f, 0.36f, 0.46f, 0.40f};
    const float Split = SplitThresholds[Style / 2];
    if (bNewPress)
    {
        return SafeCurrent.Y <= Split
            ? static_cast<int32>(ERicocheyThrottleLevel::Boost)
            : static_cast<int32>(ERicocheyThrottleLevel::Advance);
    }
    if (Previous >= static_cast<int32>(ERicocheyThrottleLevel::Boost))
    {
        return SafeCurrent.Y <= Split + 0.06f
            ? static_cast<int32>(ERicocheyThrottleLevel::Boost)
            : static_cast<int32>(ERicocheyThrottleLevel::Advance);
    }
    return SafeCurrent.Y <= Split - 0.03f
        ? static_cast<int32>(ERicocheyThrottleLevel::Boost)
        : static_cast<int32>(ERicocheyThrottleLevel::Advance);
}

FRicocheyMobileDrive FRicocheyMobileControls::MergeHybridDrive(
    const FRicocheyMobileDrive& TouchDrive,
    const bool bKeyboardAdvance,
    const bool bKeyboardBoost,
    const bool bExplicitActionAdvance,
    const bool bExplicitActionBoost)
{
    FRicocheyMobileDrive Result;
    Result.bBoost = TouchDrive.bBoost
        || bKeyboardBoost
        || bExplicitActionBoost;
    Result.bAdvance = TouchDrive.bAdvance
        || bKeyboardAdvance
        || bExplicitActionAdvance
        || Result.bBoost;
    return Result;
}

FVector2D FRicocheyMobileControls::DragTarget(
    const FVector2D& AnchorPaddle,
    const FVector2D& AnchorScreen,
    const FVector2D& CurrentScreen,
    const FVector2D& ViewportSize)
{
    const float Width = FMath::Max(1.0f, static_cast<float>(ViewportSize.X));
    const float Height = FMath::Max(1.0f, static_cast<float>(ViewportSize.Y));
    return FVector2D(
        FMath::Clamp(
            static_cast<float>(AnchorPaddle.X + (CurrentScreen.X - AnchorScreen.X) / Width * DragGain),
            -1.0f,
            1.0f),
        // Unreal normalise Y vers le haut, tandis que l'ecran descend vers le bas.
        FMath::Clamp(
            static_cast<float>(AnchorPaddle.Y - (CurrentScreen.Y - AnchorScreen.Y) / Height * DragGain),
            -1.0f,
            1.0f));
}

FRicocheyHapticProfile FRicocheyMobileControls::TuneHaptic(
    const float Amplitude,
    const float RequestedDurationSeconds,
    const bool bNativeTouch)
{
    FRicocheyHapticProfile Result;
    const float ClampedAmplitude = FMath::Clamp(Amplitude, 0.0f, 1.0f);
    if (!bNativeTouch)
    {
        Result.Amplitude = ClampedAmplitude;
        Result.DurationSeconds = FMath::Clamp(RequestedDurationSeconds, 0.0f, 0.5f);
        Result.MinimumGapSeconds = 0.02f;
        return Result;
    }

    if (ClampedAmplitude >= 0.75f)
    {
        Result.Amplitude = 0.72f;
        Result.DurationSeconds = 0.075f;
        Result.MinimumGapSeconds = 0.110f;
    }
    else if (ClampedAmplitude >= 0.35f)
    {
        Result.Amplitude = 0.44f;
        Result.DurationSeconds = 0.045f;
        Result.MinimumGapSeconds = 0.075f;
    }
    else
    {
        Result.Amplitude = 0.20f;
        Result.DurationSeconds = 0.022f;
        Result.MinimumGapSeconds = 0.040f;
    }
    return Result;
}

bool FRicocheyMobileControls::ShouldPlayHaptic(
    const double NowSeconds,
    const double PreviousSeconds,
    const float Amplitude,
    const float PreviousAmplitude,
    const float MinimumGapSeconds)
{
    if (Amplitude <= 0.0f || NowSeconds < 0.0)
    {
        return false;
    }
    if (PreviousSeconds < 0.0 || NowSeconds < PreviousSeconds)
    {
        return true;
    }
    return NowSeconds - PreviousSeconds >= FMath::Max(0.0f, MinimumGapSeconds)
        // Un choc fort ne doit pas disparaître derrière le petit clic qui le
        // précède dans la même séquence.
        || Amplitude >= PreviousAmplitude + 0.20f;
}

bool FRicocheyMobileControls::ShouldConsumeTouchEnd(const bool bStartedOnUi)
{
    return bStartedOnUi;
}

const TArray<FRicocheyMobileTouchTrackerEvent>& FRicocheyMobileTouchTracker::GetEventLog() const
{
    return EventLog;
}

void FRicocheyMobileTouchTracker::ClearEventLog()
{
    EventLog.Reset();
    LastMoveLogSeconds = -1.0;
    bLastLoggedAdvance = false;
    bLastLoggedBoost = false;
    LastLoggedGameplayTouchCount = INDEX_NONE;
    LastLoggedPrimaryFingerIndex = INDEX_NONE;
}

void FRicocheyMobileTouchTracker::Reset(const FVector2D& CurrentPaddle)
{
    ActiveTouches.Reset();
    PrimaryFingerIndex = INDEX_NONE;
    DragAnchorScreen = FVector2D::ZeroVector;
    DragAnchorPaddle = CurrentPaddle;
    PaddleTarget = CurrentPaddle;
    bPendingLaunchPulse = false;
    PendingTerminalEvents.Reset();
    ClearEventLog();
}

bool FRicocheyMobileTouchTracker::ReleaseTrackedTouch(
    const int32 FingerIndex,
    const double NowSeconds)
{
    const FTrackedTouch* Released = ActiveTouches.Find(FingerIndex);
    if (Released == nullptr)
    {
        return false;
    }

    bool bLaunchPulse = false;
    if (FingerIndex == PrimaryFingerIndex)
    {
        const double HeldSeconds = FMath::Max(0.0, NowSeconds - Released->StartSeconds);
        bLaunchPulse = !Released->bUiTouch
            && HeldSeconds < FRicocheyMobileControls::TapMaxSeconds
            && Released->TravelPixels < FRicocheyMobileControls::TapMaxTravelPixels;
        PrimaryFingerIndex = INDEX_NONE;
    }
    ActiveTouches.Remove(FingerIndex);
    return bLaunchPulse;
}

void FRicocheyMobileTouchTracker::NotifyReleased(
    const int32 FingerIndex,
    const double NowSeconds)
{
    if (FingerIndex == INDEX_NONE)
    {
        return;
    }
    const FTrackedTouch* Released = ActiveTouches.Find(FingerIndex);
    if (Released == nullptr)
    {
        return;
    }

    const bool bUiTouch = Released->bUiTouch;
    const bool bCanAim = Released->bCanAim;
    bPendingLaunchPulse |= ReleaseTrackedTouch(FingerIndex, NowSeconds);
    PendingTerminalEvents.Add({
        ERicocheyMobileTouchTrackerEventType::Ended,
        NowSeconds,
        FingerIndex,
        bUiTouch,
        bCanAim});
}

void FRicocheyMobileTouchTracker::NotifyCaptureLost(
    const int32 FingerIndex,
    const double NowSeconds)
{
    if (FingerIndex == INDEX_NONE)
    {
        return;
    }
    if (ActiveTouches.Find(FingerIndex) == nullptr)
    {
        return;
    }

    const FTrackedTouch* Released = ActiveTouches.Find(FingerIndex);
    const bool bUiTouch = Released->bUiTouch;
    const bool bCanAim = Released->bCanAim;
    // Une annulation/capture perdue n'est jamais un tap volontaire.
    ReleaseTrackedTouch(FingerIndex, NowSeconds);
    PendingTerminalEvents.Add({
        ERicocheyMobileTouchTrackerEventType::CaptureLost,
        NowSeconds,
        FingerIndex,
        bUiTouch,
        bCanAim});
}

void FRicocheyMobileTouchTracker::AppendEvent(
    const ERicocheyMobileTouchTrackerEventType Type,
    const double NowSeconds,
    const int32 FingerIndex,
    const bool bUiTouch,
    const bool bCanAim,
    const FRicocheyMobileFrame& Result)
{
    if (EventLog.Num() >= MaxEventLogEntries)
    {
        EventLog.RemoveAt(0);
    }
    FRicocheyMobileTouchTrackerEvent& Event = EventLog.Emplace_GetRef();
    Event.Type = Type;
    Event.TimestampSeconds = NowSeconds;
    Event.FingerIndex = FingerIndex;
    Event.bUiTouch = bUiTouch;
    Event.bCanAim = bCanAim;
    Event.GameplayTouchCount = Result.GameplayTouchCount;
    Event.PrimaryFingerIndex = Result.PrimaryFingerIndex;
    Event.bAdvance = Result.bAdvance;
    Event.bBoost = Result.bBoost;

    bLastLoggedAdvance = Result.bAdvance;
    bLastLoggedBoost = Result.bBoost;
    LastLoggedGameplayTouchCount = Result.GameplayTouchCount;
    LastLoggedPrimaryFingerIndex = Result.PrimaryFingerIndex;

#if !UE_BUILD_SHIPPING
    UE_LOG(LogRicocheyTouch, Display,
        TEXT("[TouchInput] %s idx=%d ui=%d aim=%d count=%d primary=%d adv=%d boost=%d target=(%.3f,%.3f)"),
        LexTouchEventType(Type),
        FingerIndex,
        bUiTouch ? 1 : 0,
        bCanAim ? 1 : 0,
        Result.GameplayTouchCount,
        Result.PrimaryFingerIndex,
        Result.bAdvance ? 1 : 0,
        Result.bBoost ? 1 : 0,
        Result.PaddleTarget.X,
        Result.PaddleTarget.Y);
#if PLATFORM_IOS
    FPlatformMisc::LowLevelOutputDebugStringf(
        TEXT("[TouchInput] %s idx=%d ui=%d aim=%d count=%d primary=%d adv=%d boost=%d target=(%.3f,%.3f)\n"),
        LexTouchEventType(Type),
        FingerIndex,
        bUiTouch ? 1 : 0,
        bCanAim ? 1 : 0,
        Result.GameplayTouchCount,
        Result.PrimaryFingerIndex,
        Result.bAdvance ? 1 : 0,
        Result.bBoost ? 1 : 0,
        Result.PaddleTarget.X,
        Result.PaddleTarget.Y);
#endif
#endif
}

void FRicocheyMobileTouchTracker::AppendCaptureLost(
    const double NowSeconds,
    const int32 FingerIndex,
    const bool bUiTouch,
    const bool bCanAim,
    const FRicocheyMobileFrame& Result)
{
    AppendEvent(ERicocheyMobileTouchTrackerEventType::CaptureLost, NowSeconds, FingerIndex, bUiTouch, bCanAim, Result);
}

void FRicocheyMobileTouchTracker::AppendMoveEventWithThrottle(
    const double NowSeconds,
    const int32 FingerIndex,
    const bool bUiTouch,
    const bool bCanAim,
    const FRicocheyMobileFrame& Result)
{
    const bool bStateChanged = bLastLoggedAdvance != Result.bAdvance
        || bLastLoggedBoost != Result.bBoost
        || LastLoggedGameplayTouchCount != Result.GameplayTouchCount
        || LastLoggedPrimaryFingerIndex != Result.PrimaryFingerIndex;
    const bool bLogByDelay = LastMoveLogSeconds < 0.0
        || (NowSeconds - LastMoveLogSeconds) >= MoveLogThrottleSeconds;
    if (!bStateChanged && !bLogByDelay)
    {
        return;
    }

    AppendEvent(ERicocheyMobileTouchTrackerEventType::Moved, NowSeconds, FingerIndex, bUiTouch, bCanAim, Result);
    LastMoveLogSeconds = NowSeconds;
}

FRicocheyMobileFrame FRicocheyMobileTouchTracker::Update(
    const double NowSeconds,
    const float DeltaSeconds,
    const FVector2D& CurrentPaddle,
    const FVector2D& ViewportSize,
    const ERicocheyMobileControlMode Mode,
    const bool bPlaying,
    const TArray<FRicocheyMobileTouchSample>& Samples)
{
    FRicocheyMobileFrame Result;
    Result.bLaunchPulse = bPendingLaunchPulse;
    bPendingLaunchPulse = false;
    // Le snapshot de simulation peut avoir un pas fixe de retard sur la
    // derniere cible envoyee (notamment a 120 Hz sur iPhone). La cible locale
    // du tracker est donc l'unique source de verite entre deux contacts.
    static_cast<void>(CurrentPaddle);
    static_cast<void>(DeltaSeconds);

    TArray<FPendingTouchEvent> Pending = MoveTemp(PendingTerminalEvents);
    PendingTerminalEvents.Reset();
    Pending.Sort([](const FPendingTouchEvent& A, const FPendingTouchEvent& B)
    {
        return A.FingerIndex < B.FingerIndex;
    });

    TSet<int32> CurrentFingerIndices;
    for (const FRicocheyMobileTouchSample& Sample : Samples)
    {
        if (Sample.FingerIndex != INDEX_NONE)
        {
            CurrentFingerIndices.Add(Sample.FingerIndex);
        }
    }

    // Les relaches sont traites AVANT les nouveaux appuis de cette image.
    // Un doigt secondaire encore pose ne peut donc pas devenir primaire par hasard.
    TArray<int32> ReleasedFingerIndices;
    ActiveTouches.GetKeys(ReleasedFingerIndices);
    ReleasedFingerIndices.RemoveAll([&CurrentFingerIndices](const int32 FingerIndex)
    {
        return CurrentFingerIndices.Contains(FingerIndex);
    });
    ReleasedFingerIndices.Sort();
    for (const int32 FingerIndex : ReleasedFingerIndices)
    {
        const FTrackedTouch* ReleasedTouch = ActiveTouches.Find(FingerIndex);
        if (ReleasedTouch == nullptr)
        {
            continue;
        }

        const bool bUiTouch = ReleasedTouch->bUiTouch;
        const bool bCanAim = ReleasedTouch->bCanAim;
        Result.bLaunchPulse |= ReleaseTrackedTouch(FingerIndex, NowSeconds);
        Pending.Add({
            ERicocheyMobileTouchTrackerEventType::Ended,
            NowSeconds,
            FingerIndex,
            bUiTouch,
            bCanAim});
    }

    // Nouveaux appuis, déplacements et premiers déplacements.
    TArray<FRicocheyMobileTouchSample> OrderedSamples = Samples;
    OrderedSamples.Sort([](const FRicocheyMobileTouchSample& A, const FRicocheyMobileTouchSample& B)
    {
        return A.FingerIndex < B.FingerIndex;
    });
    for (const FRicocheyMobileTouchSample& Sample : OrderedSamples)
    {
        if (Sample.FingerIndex == INDEX_NONE)
        {
            continue;
        }

        FTrackedTouch* Existing = ActiveTouches.Find(Sample.FingerIndex);
        if (Existing != nullptr)
        {
            Existing->TravelPixels += FVector2D::Distance(Existing->LastPosition, Sample.ScreenPosition);
            Existing->LastPosition = Sample.ScreenPosition;
            if (Sample.bFirstMoveThisFrame)
            {
                Pending.Add({
                    ERicocheyMobileTouchTrackerEventType::TouchFirstMove,
                    NowSeconds,
                    Sample.FingerIndex,
                    Existing->bUiTouch,
                    Existing->bCanAim});
            }
            if (Sample.bMovedThisFrame)
            {
                Pending.Add({
                    ERicocheyMobileTouchTrackerEventType::Moved,
                    NowSeconds,
                    Sample.FingerIndex,
                    Existing->bUiTouch,
                    Existing->bCanAim});
            }
            continue;
        }

        const FVector2D StartPosition = Sample.bHasStartScreenPosition
            ? Sample.StartScreenPosition
            : Sample.ScreenPosition;
        FTrackedTouch NewTouch;
        NewTouch.StartPosition = StartPosition;
        NewTouch.LastPosition = Sample.ScreenPosition;
        NewTouch.StartSeconds = NowSeconds;
        NewTouch.TravelPixels = FVector2D::Distance(StartPosition, Sample.ScreenPosition);
        NewTouch.bUiTouch = Sample.bUiTouch;
        NewTouch.bCanAim = Sample.bCanAim;
        ActiveTouches.Add(Sample.FingerIndex, NewTouch);

        if (Sample.bStartedThisFrame && !Sample.bUiTouch && Sample.bCanAim && PrimaryFingerIndex == INDEX_NONE)
        {
            PrimaryFingerIndex = Sample.FingerIndex;
            DragAnchorScreen = StartPosition;
            DragAnchorPaddle = PaddleTarget;
        }

        if (Sample.bStartedThisFrame)
        {
            Pending.Add({
                ERicocheyMobileTouchTrackerEventType::Started,
                NowSeconds,
                Sample.FingerIndex,
                Sample.bUiTouch,
                Sample.bCanAim});
        }

        if (Sample.bFirstMoveThisFrame)
        {
            Pending.Add({
                ERicocheyMobileTouchTrackerEventType::TouchFirstMove,
                NowSeconds,
                Sample.FingerIndex,
                Sample.bUiTouch,
                Sample.bCanAim});
        }
        if (Sample.bMovedThisFrame)
        {
            Pending.Add({
                ERicocheyMobileTouchTrackerEventType::Moved,
                NowSeconds,
                Sample.FingerIndex,
                Sample.bUiTouch,
                Sample.bCanAim});
        }
    }

    if (PrimaryFingerIndex != INDEX_NONE)
    {
        if (const FTrackedTouch* Primary = ActiveTouches.Find(PrimaryFingerIndex))
        {
            if (!Primary->bUiTouch)
            {
                PaddleTarget = FRicocheyMobileControls::DragTarget(
                    DragAnchorPaddle,
                    DragAnchorScreen,
                    Primary->LastPosition,
                    ViewportSize);
            }
        }
    }

    int32 GameplayTouchCount = 0;
    for (const TPair<int32, FTrackedTouch>& Pair : ActiveTouches)
    {
        if (!Pair.Value.bUiTouch)
        {
            ++GameplayTouchCount;
        }
    }
    const FRicocheyMobileDrive Drive = FRicocheyMobileControls::Drive(
        Mode,
        bPlaying,
        GameplayTouchCount);
    Result.PaddleTarget = PaddleTarget;
    Result.bAdvance = Drive.bAdvance;
    Result.bBoost = Drive.bBoost;
    Result.GameplayTouchCount = GameplayTouchCount;
    Result.PrimaryFingerIndex = PrimaryFingerIndex;

    // Evenements de la frame avec etat final.
    for (const FPendingTouchEvent& Event : Pending)
    {
        if (Event.Type == ERicocheyMobileTouchTrackerEventType::Moved)
        {
            AppendMoveEventWithThrottle(
                Event.TimestampSeconds,
                Event.FingerIndex,
                Event.bUiTouch,
                Event.bCanAim,
                Result);
            continue;
        }

        if (Event.Type == ERicocheyMobileTouchTrackerEventType::CaptureLost)
        {
            AppendCaptureLost(
                Event.TimestampSeconds,
                Event.FingerIndex,
                Event.bUiTouch,
                Event.bCanAim,
                Result);
            continue;
        }

        AppendEvent(
            Event.Type,
            Event.TimestampSeconds,
            Event.FingerIndex,
            Event.bUiTouch,
            Event.bCanAim,
            Result);
    }

    return Result;
}
