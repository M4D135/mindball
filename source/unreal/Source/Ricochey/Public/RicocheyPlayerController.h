#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "RicocheyGamepadControls.h"
#include "RicocheyMobileControls.h"
#include "RicocheyModeCatalog.h"
#include "RicocheyProgress.h"
#include "RicocheyTunnelPawn.h"
#include "RicocheyPlayerController.generated.h"

class SRicocheyMenuWidget;

enum class ERicocheyScreen : uint8
{
    Title,
    Gameplay,
    Map,
    Options,
    Editor,
    Admin,
};

enum class ERicocheyOptionSetting : uint8
{
    ResetDefaults,
    ToggleSound,
    ToggleMusic,
    ToggleVibration,
    ColorStandard,
    ColorAssist,
    HudNormal,
    HudLarge,
    FxComfort,
    FxNeon,
    ControlsOneFinger,
    ControlsNormal,
    QualityFluid,
    QualityHigh,
    DifficultyCool,
    DifficultyNormal,
    DifficultyHard,
    LanguageFrench,
    LanguageEnglish,
    LanguageSpanish,
};

// Sliders continus du menu Options (valeurs dans FRicocheyUserSettings).
enum class ERicocheyOptionSlider : uint8
{
    MusicVolume,
    SfxVolume,
    Sensitivity,
};

UCLASS()
class RICOCHEY_API ARicocheyPlayerController : public APlayerController
{
    GENERATED_BODY()

public:
    ARicocheyPlayerController();

    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    virtual void PlayerTick(float DeltaSeconds) override;
    virtual void SetupInputComponent() override;
    virtual void FlushPressedKeys() override;
    virtual bool InputTouch(
        FTouchId TouchId,
        ETouchType::Type Type,
        const FVector2D& TouchLocation,
        float Force,
        uint64 Timestamp) override;

    ERicocheyRunMode GetSelectedMode() const { return SelectedMode; }
    ERicocheyScreen GetScreen() const { return Screen; }
    bool IsMainMenuVisible() const { return Screen == ERicocheyScreen::Title; }
    bool IsFullGameUnlocked() const { return bFullGameUnlocked; }
    bool IsAdminAvailable() const;
#if !UE_BUILD_SHIPPING
    bool IsAdminActive() const { return bAdminActive; }
    bool IsGodMode() const { return bGodMode; }
    bool IsTestingEditor() const { return bTestingEditor; }
#else
    bool IsAdminActive() const { return false; }
    bool IsGodMode() const { return false; }
    bool IsTestingEditor() const { return false; }
#endif
    bool IsGameplayPaused() const { return bGameplayPaused; }
    bool IsSoundEnabled() const { return bSoundEnabled; }
    bool IsMusicEnabled() const { return bMusicEnabled; }
    static bool ShouldPlayAttractMusic(
        ERicocheyScreen Screen,
        bool bDemoActive,
        bool bUserMusicEnabled);
    bool IsVibrationEnabled() const { return bVibrationEnabled; }
    const FRicocheyProgress& GetProgress() const { return Progress; }
    bool IsGameOverActive() const { return bGameOverActive; }
    int32 GetGameOverScore() const { return GameOverScore; }
    int32 GetGameOverStage() const { return GameOverStage; }
    bool WasGameOverRecord() const { return bGameOverRecord; }
    bool IsVictoryActive() const { return bVictoryActive; }
    void DismissGameOver(bool bRetry);
    // Mode DEMO (attract) : apres 5 s d'inactivite au titre, le pilote
    // honnete joue tout seul ; la moindre entree rend la main.
    bool IsDemoActive() const { return bDemoActive; }
    void NoteUserInput();
    bool ConsumeInputDuringDemo();
    bool IsColorAssistEnabled() const { return bColorAssistEnabled; }
    bool IsLargeHudEnabled() const { return bLargeHudEnabled; }
    bool IsComfortFxEnabled() const { return bComfortFxEnabled; }
    bool IsOneFingerControlsEnabled() const { return bOneFingerControlsEnabled; }
    bool IsHighQualityEnabled() const { return bHighQualityEnabled; }
    bool IsGamepadInputActive() const { return bGamepadInputActive; }
    int32 GetThrottleStyle() const { return ThrottleStyle; }
    int32 GetThrottlePosition() const { return ThrottlePosition; }
    int32 GetDifficulty() const { return Difficulty; }
    int32 GetCosmeticBallStyle() const { return CosmeticBallStyle; }
    int32 GetCosmeticPaddleStyle() const { return CosmeticPaddleStyle; }
#if !UE_BUILD_SHIPPING
    int32 GetAdminStage() const { return AdminStage; }
#else
    int32 GetAdminStage() const { return 1; }
#endif
    ARicocheyTunnelPawn* GetTunnelPawn() const;

    void SelectMode(ERicocheyRunMode Mode);
    void StepMode(int32 Delta);
    void SelectDaily();
    void StartTutorial();
    void StartSelectedMode();
    void ReturnToMainMenu();
    void ShowMap();
    void ShowOptions();
    void ShowEditor();
    void ShowAdmin();
    void CloseOverlay();

    bool SubmitAdminCode(const FString& Code);
    void ToggleGodMode();
    void StepAdminStage(int32 Delta);
    void TestAdminStage();
    void DeactivateAdmin();

    void ChooseEditorTool(ERicocheyEditorTool Tool);
    void EditorCanvasClick(const FVector2D& NormalizedPosition);
    void EditorUndo();
    void EditorRedo();
    void EditorSave();
    void EditorStepStage(int32 Delta);
    void EditorStepDepth(float Delta);
    void EditorAdjustSelection(ERicocheyEditorAdjustment Adjustment);
    void TestEditorStage();
    void ToggleGameplayPause();
    void ApplyOption(ERicocheyOptionSetting Setting);
    // Sliders Options : clic sur la barre (position normalisee 0..1) ou pas
    // discret -/+ ; ecrit FRicocheyUserSettings puis persiste via Progress.
    void SetOptionSliderNormalized(ERicocheyOptionSlider Slider, float NormalizedValue);
    void StepOptionSlider(ERicocheyOptionSlider Slider, int32 Direction);
    void SelectCosmeticStyle(bool bBall, int32 StyleIndex);
    void SetThrottleStyle(int32 StyleIndex);
    void SetThrottlePosition(int32 PositionIndex);

    void ToggleDesktopLayout();
    void SetTouchAdvancePressed(bool bPressed);
    void SetTouchBoostPressed(bool bPressed);
    void SetTouchThrottleLevel(int32 Level);
    void SetTouchCockpitButtons(bool bAdvanceLeft, bool bBoost, bool bAdvanceRight);
    void NotifyTouchStarted(int32 PointerIndex, const FVector2D& WidgetNormalizedPosition, bool bStartedOnUi);
    void NotifyTouchFirstMove(int32 PointerIndex, const FVector2D& WidgetNormalizedPosition);
    void NotifyTouchMoved(int32 PointerIndex, const FVector2D& WidgetNormalizedPosition);
    void NotifyTouchEnded(int32 PointerIndex);
    void NotifyTouchCaptureLost(int32 PointerIndex);
    void ClearUiTouchPointers();

private:
    void RefreshMenu();
    void ApplyScreenInputMode();
    bool IsLiveGameplayInput() const;
    void ApplyTouchDriveImmediately();
    void FlushTouchInputImmediately();
    void HandleMenuLeft();
    void HandleMenuRight();
    void HandleMenuConfirm();
    void HandlePaddleX(float Value);
    void HandlePaddleY(float Value);
    void HandleGamepadPaddleX(float Value);
    void HandleGamepadPaddleY(float Value);
    void HandleAdvancePressed();
    void HandleAdvanceReleased();
    void HandleBoostPressed();
    void HandleBoostReleased();
    void HandleGamepadAdvancePressed();
    void HandleGamepadAdvanceReleased();
    void HandleGamepadBoostPressed();
    void HandleGamepadBoostReleased();
    void HandleGamepadPause();
    void ActivateGamepadInput(bool bClaimPaddle);
    void ResetGamepadGameplayState(bool bKeepInputSource);
    FVector2D NormalizeViewportTouch(const FVector2D& Location) const;
    void ToggleAdminPanel();
    bool CanUseEditorTools() const;
    void ApplyGameplayInput();
    void ResetTouchGameplayState(bool bStopTunnel = true);
    void PlayHapticPulse(float Amplitude, float Seconds);
    void LoadOptions();
    void SaveOptions() const;
    void ApplyOptionsToRuntime();
    void ApplyQualityOption();
#if !UE_BUILD_SHIPPING
    void QueueCaptureStep(float DelaySeconds);
    void RunCaptureStep();
    void CaptureFrame(const TCHAR* Name) const;
    // -RicocheyBench : harnais de performance reproductible (frametime
    // CPU/GPU, VRAM, 1% low, derive de stabilite). Development-only.
    void ArmBench();
    void TickBench(float DeltaSeconds);
    void FinalizeBench();
#endif
    void ApplyDesktopResolution(const FIntPoint& TargetSize);

    TSharedPtr<SRicocheyMenuWidget> MenuWidget;
    FRicocheyProgress Progress;
    TArray<FRicocheyVibrationPulse> VibrationScratch;
    ERicocheyRunMode SelectedMode = ERicocheyRunMode::Episode1;
    ERicocheyScreen Screen = ERicocheyScreen::Title;
    int32 LastSeenStage = -1;
    int32 GameOverScore = 0;
    int32 GameOverStage = 0;
    bool bGameOverActive = false;
    bool bGameOverRecord = false;
    bool bVictoryActive = false;
    bool bMusicEnabled = true;
    bool bForceFirstStageOnce = false;
    bool bDemoActive = false;
    double LastUserInputSeconds = 0.0;
    float DemoElapsedSeconds = 0.0f;
    int32 DemoStageCursor = 0;
    FVector2D LastMouseSample = FVector2D(-1.0, -1.0);
    bool bLastLiveInputState = false;
    FIntPoint LastViewportSize = FIntPoint::ZeroValue;
    FTimerHandle GameOverIntroTimer;
    void StartDemo();
    void EndDemo();
    void HandleApplicationDeactivated();
    FDelegateHandle ApplicationWillDeactivateHandle;
    FDelegateHandle ApplicationWillEnterBackgroundHandle;
    ERicocheyScreen ScreenBeforeAdmin = ERicocheyScreen::Options;
    float KeyboardPaddleX = 0.0f;
    float KeyboardPaddleY = 0.0f;
    FVector2D RawGamepadPaddle = FVector2D::ZeroVector;
    FVector2D SmoothedGamepadPaddle = FVector2D::ZeroVector;
    bool bAdvanceHeld = false;
    bool bBoostHeld = false;
    FRicocheyGamepadDriveState GamepadDrive;
    bool bGamepadInputActive = false;
    bool bTouchAdvanceHeld = false;
    bool bTouchBoostHeld = false;
    bool bLastAppliedTouchBoost = false;
    void AddOrUpdateTouchSample(
        const int32 PointerIndex,
        const FVector2D& WidgetNormalizedPosition,
        const bool bStartedThisFrame,
        const bool bFirstMoveThisFrame,
        const bool bMovedThisFrame);
    FVector2D ConvertWidgetNormalizedToViewport(const FVector2D& WidgetNormalized) const;
    // Automate tactile pur/teste : identite primaire stable, drag relatif,
    // tap court et politique NORMAL / 1 DOIGT.
    FRicocheyMobileTouchTracker MobileTouchTracker;
    TMap<int32, FRicocheyMobileTouchSample> ActiveTouchSamples;
    bool bTouchModeSeen = false; // un vrai tactile a ete vu -> souris synthetique ignoree
    bool bApplyingImmediateTouchInput = false;
    bool bDeferredTouchLaunchPulse = false;
    double LastHapticSeconds = -1.0;
    float LastHapticAmplitude = 0.0f;
    bool bFullGameUnlocked = true;
    bool bAdminActive = false;
    bool bGodMode = false;
    bool bTestingEditor = false;
    bool bGameplayPaused = false;
    bool bSoundEnabled = true;
    bool bVibrationEnabled = true;
    bool bColorAssistEnabled = false;
    bool bLargeHudEnabled = false;
    bool bComfortFxEnabled = false;
    bool bOneFingerControlsEnabled = false;
    bool bHighQualityEnabled = true;
    int32 ThrottleStyle = 0;
    int32 ThrottlePosition = 2;
    int32 AdminStage = 1;
    int32 Difficulty = 1;
    int32 CosmeticBallStyle = 0;
    int32 CosmeticPaddleStyle = 0;
#if !UE_BUILD_SHIPPING
    bool bAutoPilotActive = false;
    bool bAutoPilotPending = false;
    int32 AutoPilotPendingStage = 0;
    float AutoPilotPendingSeconds = 90.0f;
    FTimerHandle AutoPilotShotTimer;
    int32 AutoPilotShotIndex = 0;
    bool bCaptureSetEnabled = false;
    bool bCaptureEditorOnly = false;
    bool bExitAfterCaptureSet = false;
    int32 CaptureStage = 1;
    int32 CaptureStep = 0;
    FTimerHandle CaptureTimer;
    // Harnais de performance reproductible (-RicocheyBench).
    bool bBenchPending = false;
    bool bBenchActive = false;
    bool bBenchMeasuring = false;
    int32 BenchPendingStage = 0;
    float BenchWarmupSeconds = 5.0f;
    float BenchWindowSeconds = 60.0f;
    double BenchArmTime = 0.0;
    double BenchMeasureStartTime = 0.0;
    double BenchLastSampleTime = 0.0;
    int32 BenchStageMin = 0;
    int32 BenchStageMax = 0;
    double BenchTexVramSumMiB = 0.0;
    double BenchTexVramMinMiB = 0.0;
    double BenchTexVramMaxMiB = 0.0;
    // Frames >10 s (stalls catastrophiques) exclus des stats : on retranche
    // leur duree de la fenetre mesuree pour que avgFps reste coherent.
    double BenchRejectedSeconds = 0.0;
    int32 BenchRejectedFrames = 0;
    TArray<float> BenchFrameMs;
    TArray<float> BenchGameMs;
    TArray<float> BenchRenderMs;
    TArray<float> BenchGpuMs;
#endif
};
