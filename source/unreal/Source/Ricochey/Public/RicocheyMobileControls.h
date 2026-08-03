#pragma once

#include "CoreMinimal.h"

// Politique tactile portee de platform/mobile_controls.gd. Elle reste
// independante de Slate et du PlayerController afin que les vrais gestes
// iPhone puissent etre rejoues image par image dans les tests.
enum class ERicocheyMobileControlMode : uint8
{
    Normal,
    OneFinger,
};

// Commande de propulsion tactile explicite. Le doigt qui pilote cette
// commande appartient au HUD et n'entre jamais dans le tracker de raquette.
enum class ERicocheyThrottleLevel : uint8
{
    Idle = 0,
    Advance = 1,
    Boost = 2,
};

// Le HUD Slate couvre tout le viewport et reçoit donc chaque MOVE sans capture.
// Aucune commande tactile ne doit prendre la capture exclusive par utilisateur :
// sur iOS, l'arrivée d'un second doigt ferait sinon perdre le premier.
enum class ERicocheySlateTouchRole : uint8
{
    Paddle,
    CockpitDrive,
    OtherHud,
};

struct RICOCHEY_API FRicocheyMobileDrive
{
    bool bAdvance = false;
    bool bBoost = false;
};

enum class ERicocheyCockpitTouchButton : uint8
{
    AdvanceLeft,
    Boost,
    AdvanceRight,
};

// Latch multi-touch du cockpit, indépendant de Slate. Chaque PointerIndex garde
// son rôle jusqu'à son propre TouchEnded. Une transition interne de focus ou de
// capture ne change rien ; seule une vraie désactivation de l'application vide
// l'état. Cette classe pure permet de rejouer exactement les séquences iPhone.
class RICOCHEY_API FRicocheyCockpitTouchState
{
public:
    void Press(int32 PointerIndex, ERicocheyCockpitTouchButton Button);
    void Release(int32 PointerIndex);
    void Reset();
    void HandleSlateTransition(bool bApplicationActive);
    bool IsPressed(ERicocheyCockpitTouchButton Button) const;
    bool HasAnyPressed() const;
    int32 NumPressed() const;
    FRicocheyMobileDrive ResolveDrive(bool bPlaying) const;

private:
    TMap<int32, ERicocheyCockpitTouchButton> PointerRoles;
};

struct RICOCHEY_API FRicocheyMobileTouchSample
{
    int32 FingerIndex = INDEX_NONE;
    FVector2D ScreenPosition = FVector2D::ZeroVector;
    // Position physique du TouchStarted, conservée même si UIKit regroupe
    // START + plusieurs MOVE avant le premier Tick Unreal.
    FVector2D StartScreenPosition = FVector2D::ZeroVector;
    bool bHasStartScreenPosition = false;
    // Un contact commence sur un bouton HUD : il reste exclu du gameplay
    // pendant toute sa duree (pause/quit/boost ne deviennent jamais un 2e doigt).
    bool bUiTouch = false;
    // La conduite ne s'accroche que si le contact A COMMENCE sur la raquette.
    // Les autres doigts restent disponibles pour AVANCE/BOOST, sans jamais
    // teleporter ni reprendre la visee en traversant ensuite la raquette.
    bool bCanAim = true;
    bool bStartedThisFrame = false;
    bool bFirstMoveThisFrame = false;
    bool bMovedThisFrame = false;
};

enum class ERicocheyMobileTouchTrackerEventType : uint8
{
    Started,
    TouchFirstMove,
    Moved,
    Ended,
    CaptureLost,
};

struct RICOCHEY_API FRicocheyMobileTouchTrackerEvent
{
    ERicocheyMobileTouchTrackerEventType Type = ERicocheyMobileTouchTrackerEventType::Started;
    double TimestampSeconds = 0.0;
    int32 FingerIndex = INDEX_NONE;
    bool bUiTouch = false;
    bool bCanAim = false;
    int32 GameplayTouchCount = 0;
    int32 PrimaryFingerIndex = INDEX_NONE;
    bool bAdvance = false;
    bool bBoost = false;
};

struct RICOCHEY_API FRicocheyMobileFrame
{
    FVector2D PaddleTarget = FVector2D::ZeroVector;
    bool bAdvance = false;
    bool bBoost = false;
    bool bLaunchPulse = false;
    int32 GameplayTouchCount = 0;
    int32 PrimaryFingerIndex = INDEX_NONE;
};

// Enveloppe courte et cadencée pour éviter le « bzzzz » continu sur iPhone.
// La force feedback desktop conserve les durées demandées ; le tactile natif
// reçoit trois crans nets, avec préemption d'un petit impact par un gros.
struct RICOCHEY_API FRicocheyHapticProfile
{
    float Amplitude = 0.0f;
    float DurationSeconds = 0.0f;
    float MinimumGapSeconds = 0.0f;
};

class RICOCHEY_API FRicocheyMobileControls
{
public:
    static constexpr float DragGain = 3.0f;
    static constexpr float TapMaxSeconds = 0.25f;
    static constexpr float TapMaxTravelPixels = 20.0f;
    static constexpr int32 ThrottleStyleCount = 10;
    static constexpr int32 ThrottlePositionCount = 3;
    // v5 remplace le levier tactile par trois boutons physiques de cockpit :
    // AVANCE gauche, BOOST central, AVANCE droite.
    static constexpr int32 SettingsVersion = 5;

    // Compatibilite du tracker historique : la visee tactile ne commande plus
    // jamais la propulsion, quel que soit le nombre de doigts.
    static FRicocheyMobileDrive Drive(
        ERicocheyMobileControlMode Mode,
        bool bPlaying,
        int32 GameplayTouchCount);
    static FRicocheyMobileDrive DriveFromThrottleLevel(
        bool bPlaying,
        int32 ThrottleLevel);
    // Commande tactile v5. Les deux boutons lateraux sont equivalants et
    // BOOST implique toujours AVANCE, comme un vrai afterburner.
    static FRicocheyMobileDrive DriveFromCockpitButtons(
        bool bPlaying,
        bool bAdvanceLeft,
        bool bBoost,
        bool bAdvanceRight);
    static int32 ClampThrottleStyle(int32 StyleIndex);
    static int32 ClampThrottlePosition(int32 PositionIndex);
    static bool IsRelativeThrottleStyle(int32 StyleIndex);
    // Une transition Slate peut appeler FlushPressedKeys même si l'application
    // reste active. Le geste courant (raquette OU bouton) doit alors survivre.
    static bool ShouldPreserveCapturedGesture(
        bool bGameplayScreen,
        bool bPaused,
        bool bHasCapturedGesture,
        bool bApplicationActive);
    static bool UsesExclusiveSlateCapture(ERicocheySlateTouchRole Role);
    // Start/Current sont normalises dans la hitbox du levier (0..1).
    // Le retour est toujours Advance ou Boost tant que le doigt est maintenu.
    static int32 ResolveThrottleLevel(
        int32 StyleIndex,
        const FVector2D& Start,
        const FVector2D& Current,
        int32 PreviousLevel,
        bool bNewPress);
    // Les actions explicites viennent des boutons HUD maintenus sur mobile ou
    // des clics historiques sur desktop. Le widget iOS absorbe séparément les
    // clics souris synthétiques de UIKit : ils n'entrent jamais ici.
    static FRicocheyMobileDrive MergeHybridDrive(
        const FRicocheyMobileDrive& TouchDrive,
        bool bKeyboardAdvance,
        bool bKeyboardBoost,
        bool bExplicitActionAdvance,
        bool bExplicitActionBoost);
    static FVector2D DragTarget(
        const FVector2D& AnchorPaddle,
        const FVector2D& AnchorScreen,
        const FVector2D& CurrentScreen,
        const FVector2D& ViewportSize);
    static FRicocheyHapticProfile TuneHaptic(
        float Amplitude,
        float RequestedDurationSeconds,
        bool bNativeTouch);
    static bool ShouldPlayHaptic(
        double NowSeconds,
        double PreviousSeconds,
        float Amplitude,
        float PreviousAmplitude,
        float MinimumGapSeconds);
    // Slate doit avaler la fin d'un bouton HUD, mais laisser la fin d'un geste
    // de gameplay atteindre FSceneViewport. Sinon iOS garde un doigt presse.
    static bool ShouldConsumeTouchEnd(bool bStartedOnUi);
};

// Automate de contacts. Seuls les NOUVEAUX contacts peuvent devenir doigt
// primaire : lever le doigt de visee ne promeut donc jamais un doigt deja
// pose, ce qui supprime le saut brutal observe dans le port Unreal precedent.
class RICOCHEY_API FRicocheyMobileTouchTracker
{
public:
    void Reset(const FVector2D& CurrentPaddle = FVector2D::ZeroVector);
    // Recale la cible sur la raquette REELLE au moment ou le tactile reprend
    // la main apres la manette/le clavier (sinon le premier contact ramene la
    // raquette a une cible perimee = recentrage interdit). Sans effet pendant
    // un glisse en cours : la visee active n'est jamais perturbee.
    void SyncPaddleTarget(const FVector2D& CurrentPaddle)
    {
        if (PrimaryFingerIndex == INDEX_NONE)
        {
            PaddleTarget = CurrentPaddle;
            DragAnchorPaddle = CurrentPaddle;
        }
    }
    // Route evenementielle utilisee avant le prochain poll iOS. Elle neutralise
    // immediatement la propulsion et empeche la reutilisation d'un index de
    // doigt de reprendre une ancienne ancre.
    void NotifyReleased(int32 FingerIndex, double NowSeconds);
    void NotifyCaptureLost(int32 FingerIndex, double NowSeconds);

    FRicocheyMobileFrame Update(
        double NowSeconds,
        float DeltaSeconds,
        const FVector2D& CurrentPaddle,
        const FVector2D& ViewportSize,
        ERicocheyMobileControlMode Mode,
        bool bPlaying,
        const TArray<FRicocheyMobileTouchSample>& Samples);
    const TArray<FRicocheyMobileTouchTrackerEvent>& GetEventLog() const;
    void ClearEventLog();

private:
    struct FTrackedTouch
    {
        FVector2D StartPosition = FVector2D::ZeroVector;
        FVector2D LastPosition = FVector2D::ZeroVector;
        double StartSeconds = 0.0;
        float TravelPixels = 0.0f;
        bool bUiTouch = false;
        bool bCanAim = true;
    };

    struct FPendingTouchEvent
    {
        ERicocheyMobileTouchTrackerEventType Type = ERicocheyMobileTouchTrackerEventType::Ended;
        double TimestampSeconds = 0.0;
        int32 FingerIndex = INDEX_NONE;
        bool bUiTouch = false;
        bool bCanAim = true;
    };

    bool ReleaseTrackedTouch(int32 FingerIndex, double NowSeconds);
    void AppendEvent(
        ERicocheyMobileTouchTrackerEventType Type,
        double NowSeconds,
        int32 FingerIndex,
        const bool bUiTouch,
        const bool bCanAim,
        const FRicocheyMobileFrame& Result);
    void AppendCaptureLost(
        double NowSeconds,
        int32 FingerIndex,
        const bool bUiTouch,
        const bool bCanAim,
        const FRicocheyMobileFrame& Result);
    void AppendMoveEventWithThrottle(
        double NowSeconds,
        int32 FingerIndex,
        const bool bUiTouch,
        const bool bCanAim,
        const FRicocheyMobileFrame& Result);

    TMap<int32, FTrackedTouch> ActiveTouches;
    int32 PrimaryFingerIndex = INDEX_NONE;
    FVector2D DragAnchorScreen = FVector2D::ZeroVector;
    FVector2D DragAnchorPaddle = FVector2D::ZeroVector;
    FVector2D PaddleTarget = FVector2D::ZeroVector;
    bool bPendingLaunchPulse = false;
    TArray<FRicocheyMobileTouchTrackerEvent> EventLog;
    TArray<FPendingTouchEvent> PendingTerminalEvents;
    double LastMoveLogSeconds = -1.0;
    bool bLastLoggedAdvance = false;
    bool bLastLoggedBoost = false;
    int32 LastLoggedGameplayTouchCount = INDEX_NONE;
    int32 LastLoggedPrimaryFingerIndex = INDEX_NONE;
    static constexpr float MoveLogThrottleSeconds = 0.050f;
    static constexpr int32 MaxEventLogEntries = 256;
};
