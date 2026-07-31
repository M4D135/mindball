#pragma once

#include "CoreMinimal.h"
#include "Input/Reply.h"
#include "RicocheyMobileControls.h"
#include "Widgets/SCompoundWidget.h"

class ARicocheyPlayerController;
class FRicocheyTouchInputPreProcessor;
class IInputProcessor;
struct FSlateDynamicImageBrush;

enum class ERicocheyUiAction : uint8
{
    None,
    Mode,
    Daily,
    Tutorial,
    Play,
    Map,
    Editor,
    Options,
    OptionsControls,
    OptionsStyle,
    OptionsData,
    OptionsBack,
    OptionsDataToggle,
    OptionsDataCopy,
    OptionsDataClear,
    OptionsCosmetic,
    OptionsThrottleStyle,
    OptionsThrottlePosition,
    Option,
    // Sliders Options : Set = clic sur la barre (position -> valeur),
    // Step = boutons -/+ (Parameter = index slider * 2 + (0 moins / 1 plus)).
    OptionSliderSet,
    OptionSliderStep,
    Layout,
    Close,
    Admin,
    MapPlay,
    EditorTool,
    EditorCanvas,
    EditorUndo,
    EditorRedo,
    EditorSave,
    EditorTest,
    EditorStage,
    EditorDepth,
    EditorInspector,
    EditorAdjust,
    AdminCode,
    AdminUnlock,
    AdminStage,
    AdminTest,
    AdminGod,
    AdminEditor,
    AdminTitle,
    AdminDeactivate,
    GameplayEditor,
    GameplayAdvance,
    GameplayBoost,
    GameplayThrottle,
    GameplayPause,
    GameplayQuit,
    GameOverRetry,
    GameOverMenu,
    ModeStep,
};

struct FRicocheyHitRegion
{
    FSlateRect Rect;
    ERicocheyUiAction Action = ERicocheyUiAction::None;
    int32 Parameter = 0;
};

class SRicocheyMenuWidget : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SRicocheyMenuWidget) {}
        SLATE_ARGUMENT(TWeakObjectPtr<ARicocheyPlayerController>, PlayerController)
    SLATE_END_ARGS()

    virtual ~SRicocheyMenuWidget() override;
    void Construct(const FArguments& InArgs);
    void Refresh();
    void CancelTouchActions();
    bool HasCapturedTouchGesture() const
    {
        return !CapturedGameplayTouchPointers.IsEmpty()
            || CockpitTouchState.HasAnyPressed();
    }

    virtual bool SupportsKeyboardFocus() const override { return true; }
    virtual FVector2D ComputeDesiredSize(float LayoutScaleMultiplier) const override;
    virtual void Tick(const FGeometry& AllottedGeometry, double InCurrentTime, float InDeltaTime) override;
    virtual int32 OnPaint(
        const FPaintArgs& Args,
        const FGeometry& AllottedGeometry,
        const FSlateRect& MyCullingRect,
        FSlateWindowElementList& OutDrawElements,
        int32 LayerId,
        const FWidgetStyle& InWidgetStyle,
        bool bParentEnabled) const override;
    virtual FReply OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
    virtual FReply OnMouseButtonDoubleClick(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
    virtual FReply OnMouseButtonUp(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
    virtual FReply OnTouchStarted(const FGeometry& MyGeometry, const FPointerEvent& InTouchEvent) override;
    virtual FReply OnTouchFirstMove(const FGeometry& MyGeometry, const FPointerEvent& InTouchEvent) override;
    virtual FReply OnTouchMoved(const FGeometry& MyGeometry, const FPointerEvent& InTouchEvent) override;
    virtual FReply OnTouchEnded(const FGeometry& MyGeometry, const FPointerEvent& InTouchEvent) override;
    virtual void OnFocusLost(const FFocusEvent& InFocusEvent) override;
    virtual void OnMouseCaptureLost(const FCaptureLostEvent& CaptureLostEvent) override;
    virtual FReply OnKeyChar(const FGeometry& MyGeometry, const FCharacterEvent& InCharacterEvent) override;
    virtual FReply OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override;

private:
    friend class FRicocheyTouchInputPreProcessor;

    void PreProcessTouchStarted(const FPointerEvent& TouchEvent);
    bool PreProcessTouchMoved(const FPointerEvent& TouchEvent);
    bool PreProcessTouchEnded(const FPointerEvent& TouchEvent);
    void ResetPointerForTouchStart(int32 PointerIndex);
    FReply HandlePointer(
        const FGeometry& Geometry,
        const FVector2D& ScreenPosition,
        int32 PointerIndex = INDEX_NONE,
        bool bTouchPointer = false);
    FReply HandleTouchMove(
        const FGeometry& Geometry,
        const FPointerEvent& TouchEvent,
        bool bFirstMove);
    FReply ExecuteAction(
        const FRicocheyHitRegion& Region,
        const FVector2D& LocalPosition,
        const FVector2D& WidgetSize,
        int32 PointerIndex,
        bool bTouchPointer);
    void ReleaseTouchPointer(int32 PointerIndex);
    void ReleaseGameplayTouchPointer(int32 PointerIndex, bool bCaptureLost);
    void PublishTouchActions() const;

    int32 DrawTitleParity(
        const FGeometry& Geometry,
        FSlateWindowElementList& Elements,
        int32 Layer) const;
    int32 DrawGameplay(
        const FGeometry& Geometry,
        FSlateWindowElementList& Elements,
        int32 Layer) const;
    int32 DrawMap(
        const FGeometry& Geometry,
        FSlateWindowElementList& Elements,
        int32 Layer) const;
    int32 DrawOptions(
        const FGeometry& Geometry,
        FSlateWindowElementList& Elements,
        int32 Layer) const;
    int32 DrawMobileOptions(
        const FGeometry& Geometry,
        FSlateWindowElementList& Elements,
        int32 Layer) const;
#if !UE_BUILD_SHIPPING
    int32 DrawEditor(
        const FGeometry& Geometry,
        FSlateWindowElementList& Elements,
        int32 Layer) const;
    int32 DrawAdmin(
        const FGeometry& Geometry,
        FSlateWindowElementList& Elements,
        int32 Layer) const;
#endif
    int32 DrawTitleBackground(
        const FGeometry& Geometry,
        FSlateWindowElementList& Elements,
        int32 Layer,
        float Shade) const;

    void AddHit(const FSlateRect& Rect, ERicocheyUiAction Action, int32 Parameter = 0) const;

    TWeakObjectPtr<ARicocheyPlayerController> PlayerController;
    TSharedPtr<FSlateDynamicImageBrush> WideTitleBrush;
    TSharedPtr<FSlateDynamicImageBrush> PortraitTitleBrush;
    mutable TArray<FRicocheyHitRegion> HitRegions;
    // Le HUD plein écran est le premier hit-test Slate. Un événement
    // "Unhandled" ne traverse pas les widgets frères placés dessous : seul le
    // START était reproposé au SViewport sur iOS, puis MOVE/END disparaissaient.
    // Les gestes gameplay restent donc dans une route Slate unique et sont
    // transmis explicitement au contrôleur. Slate associe sa capture au couple
    // utilisateur/index de pointeur, ce qui conserve le vrai multi-touch.
    TSet<int32> CapturedUiTouchPointers;
    // Sous-ensemble des pointeurs UI qui maintiennent AVANCER ou BOOST. Le
    // préprocesseur global ne consomme que ceux-ci et les doigts de raquette :
    // les boutons de menu restent intégralement routés par Slate.
    TSet<int32> CapturedDriveTouchPointers;
    TSet<int32> CapturedGameplayTouchPointers;
    TSet<int32> GameplayTouchesAwaitingFirstMove;
    FRicocheyCockpitTouchState CockpitTouchState;
    TSharedPtr<IInputProcessor> TouchInputPreProcessor;
    bool bMouseAdvanceHeld = false;
    bool bMouseBoostHeld = false;
    mutable bool bHasPublishedTouchActions = false;
    mutable bool bLastPublishedAdvanceLeft = false;
    mutable bool bLastPublishedBoost = false;
    mutable bool bLastPublishedAdvanceRight = false;
#if !UE_BUILD_SHIPPING
    FString AdminCodeInput;
    bool bAdminCodeFocused = false;
    bool bAdminCodeRejected = false;
    bool bEditorInspectorOpen = false;
#endif
    bool bOptionsControlsOpen = false;
    bool bOptionsStyleOpen = false;
    bool bOptionsDataOpen = false;
    bool bLocalTelemetryEnabled = false;
    bool bLocalTelemetryClearArmed = false;
    bool bLocalTelemetryCopied = false;
    bool bPortrait = false;
    float SmoothedFps = 60.0f;
    // Animations HUD : etat purement visuel mis a jour dans Tick.
    float SmoothedScore = 0.0f;
    float ScorePulseT = 0.0f;
    float ComboPulseT = 0.0f;
    float StageBannerT = 0.0f;
    float PerfectT = 0.0f;
    float ScreenFadeT = 0.0f;
    float DemoPulseTime = 0.0f;
    int32 HudLastScore = 0;
    int32 HudLastCombo = 0;
    int32 HudLastStage = -1;
    int32 BannerStage = 0;
    uint8 LastScreen = 255;
};
