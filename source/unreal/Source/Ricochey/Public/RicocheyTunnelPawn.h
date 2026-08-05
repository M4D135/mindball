#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "RicocheyLevelData.h"
#include "RicocheyModeCatalog.h"
#include "RicocheySimulation.h"
#include "RicocheyTunnelPawn.generated.h"

class UAudioComponent;
class UCameraComponent;
class UExponentialHeightFogComponent;
class UInstancedStaticMeshComponent;
class UMaterialInterface;
class UMeshComponent;
class UPointLightComponent;
class USkyLightComponent;
class UPostProcessComponent;
class UProceduralMeshComponent;
class USceneCaptureComponentCube;
class USceneComponent;
class UStaticMesh;
class UStaticMeshComponent;
class USoundWaveProcedural;
class UTextureRenderTargetCube;
enum class ERicocheyImpactSound : uint8;
enum class ERicocheyStinger : uint8;

enum class ERicocheyEditorTool : uint8
{
    Select,
    Cube,
    Wall,
    Opening,
    Loot,
    Magnet,
    Finish,
    Eraser,
};

enum class ERicocheyEditorAdjustment : uint8
{
    MoveXNegative,
    MoveXPositive,
    MoveYNegative,
    MoveYPositive,
    MoveZNegative,
    MoveZPositive,
    WidthNegative,
    WidthPositive,
    HeightNegative,
    HeightPositive,
    DepthNegative,
    DepthPositive,
    RotationNegative,
    RotationPositive,
    CycleShape,
    ToggleLock,
    Duplicate,
    Delete,
};

// Impulsion de vibration demandee par le feel ; drainee par le controleur
// qui la traduit en force feedback si l'option VIBRE est active.
struct FRicocheyVibrationPulse
{
    float Amplitude = 0.0f;
    float Seconds = 0.0f;
};

// Fissure de la vitre Shufflepuck : une vie perdue = une fissure gravee sur
// l'ecran a la position (normalisee) de la balle au moment du drame.
struct FRicocheyGlassCrack
{
    FVector2D Ball = FVector2D::ZeroVector;
    int32 Seed = 0;
    float FlashT = 0.0f;
};

// Tranche de couloir : les visuels d'UN stage, places a partir de BaseDepth
// dans le repere Travel du stage courant. Le theme appartient a la POSITION
// (oracle Godot build 54) : la tranche lointaine porte deja la famille et la
// teinte de SON stage, le prochain couloir apparait donc au loin deja correct.
// Convention Infini (stride 7) : la tranche lointaine est le stage qui sera
// reellement joue ensuite ((courant + 7) % pack) ; sa position visuelle est
// base locale + span du stage courant, jamais un z cumule du pack. Dernier
// stage d'un episode : pas de tranche suivante, le couloir se termine dans le
// fog. Menu et atelier : une seule tranche.
struct FRicocheyCorridorSection
{
    int32 StageIndex = INDEX_NONE;  // stage du pack affiche par la tranche
    float BaseDepth = 0.0f;         // debut du stage (repere Travel courant)
    float Span = 14400.0f;          // longueur du stage
    int32 FirstGate = 0;            // fenetre dans les tableaux Gate* partages
    int32 GateCount = 0;
    int32 VisualSet = 0;            // paire sols + trio de coque utilises (0/1)
    FName SurfaceToken;             // famille PBR structurelle du stage
    FLinearColor SurfaceTint = FLinearColor::White;
    FLinearColor Neon = FLinearColor::White; // accent neon du theme
};

struct FRicocheyEditorSelectionSnapshot
{
    FString Title;
    FString Shape;
    float X = 0.0f;
    float Y = 0.0f;
    float Z = 0.0f;
    float Width = 0.0f;
    float Height = 0.0f;
    float Depth = 0.0f;
    float Rotation = 0.0f;
    bool bHasX = false;
    bool bHasY = false;
    bool bHasSize = false;
    bool bHasDepth = false;
    bool bHasRotation = false;
    bool bHasShape = false;
    bool bHasLock = false;
    bool bLocked = false;
};

UCLASS()
class RICOCHEY_API ARicocheyTunnelPawn : public APawn
{
    GENERATED_BODY()

public:
    ARicocheyTunnelPawn();

    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    virtual void Tick(float DeltaSeconds) override;

    void SetRunActive(bool bActive, ERicocheyRunMode Mode, int32 StartStage = 0);
    void SetPreviewMode(ERicocheyRunMode Mode);
    // Charge le pack fixe correspondant au mode (Episode 1/2/3), avec repli
    // explicite sur l'Episode 1 si le pack demande n'existe pas.
    void EnsurePackForMode(ERicocheyRunMode Mode);
    void SetPaddleInput(float X, float Y, bool bAbsolute = false);
    void SetAdvancePressed(bool bPressed);
    void SetBoostPressed(bool bPressed);
    // Latch jusqu'au prochain vrai pas fixe (un rendu 120/144 Hz ne perd pas
    // le tap iPhone entre deux ticks de simulation).
    void QueueLaunchTap();
#if !UE_BUILD_SHIPPING
    void SetGodMode(bool bEnabled) { bGodMode = bEnabled; }
#else
    void SetGodMode(bool /*bEnabled*/) {}
#endif
    void SetHighQuality(bool bEnabled);
    void SetColorAssist(bool bEnabled);
    void SetComfortFx(bool bEnabled);
    void SetCosmeticStyles(int32 BallStyle, int32 PaddleStyle);
    void SetAudioEnabled(bool bEnabled);
    void SetMusicEnabled(bool bEnabled);
    void PlayUiStinger(ERicocheyStinger Kind);
    // Fin de run detectee par la simulation : le controleur consomme le score
    // final avant la remise a zero silencieuse du stage.
    bool ConsumeGameOverEvent(int32& OutScore, int32& OutStage);
    // Remise a neuf APRES un game over, declenchee par le retry du joueur.
    // La mort elle-meme ne reinitialise plus rien (la scene reste figee sur
    // le drame) : sans cet appel, relancer repartirait sur l'etat mort.
    void RestartAfterGameOver();

private:
    // Vrai des que le game over a ete publie ; empeche la republication a
    // chaque tick (la condition « 0 vie » reste vraie tant qu'on n'a pas
    // relance). Remis a faux par RestartAfterGameOver().
    bool bGameOverLatched = false;

public:
    // Victoire ULTIMATE LIGHT : le dernier stage de l'episode est franchi.
    bool ConsumeVictoryEvent(int32& OutScore, int32& OutStage);
    void ConsumeVibrationPulses(TArray<FRicocheyVibrationPulse>& OutPulses);
    // Intensites 0..1 lues par le HUD Slate (flash d'impact, flash danger,
    // white-out de stage, pulse d'attrape). Rendu pur, sans etat partage.
    float GetImpactFlashAlpha() const;
    float GetDangerFlashAlpha() const;
    float GetStageClearFlashAlpha() const;
    float GetCatchPulseAlpha() const;
    bool WasLastCatchClutch() const { return bLastCatchClutch; }
    // Vitre Shufflepuck : une fissure persistante par vie perdue (position
    // normalisee de la balle au moment du drame), reparee si la vie revient.
    const TArray<FRicocheyGlassCrack>& GetGlassCracks() const { return GlassCracks; }
    void SetDifficulty(int32 Difficulty);
    void SetStageForAdmin(int32 StageIndex);
    // Pilote automatique honnete (cerveau FRicocheyAutoPilotBrain, vitesse
    // humaine plafonnee, jamais de teleportation) : sert au mode DEMO de
    // l'ecran titre en Shipping et au harnais QA en Development.
    void SetAutoPilot(bool bEnabled);
    bool IsAutoPilot() const { return bAutoPilot; }
#if !UE_BUILD_SHIPPING
    // QA vitre : la raquette FUIT la balle (morts garanties aux positions
    // variees) pour photographier fissures et explosion. Jamais en Shipping.
    void SetAutoPilotSabotage(const bool bEnabled) { bAutoPilotSabotage = bEnabled; }
    // QA statistiques : GRAINE de campagne. Sans elle le pilote est strictement
    // deterministe — repeter un parcours redonnait le meme parcours au tick
    // pres, donc « tester mille fois » ne mesurait qu'UNE partie. La graine
    // applique un leger tremblement de visee (imprecision humaine) qui rend les
    // parcours independants et les taux de mort exploitables. Jamais en Shipping.
    void SetAutoPilotSeed(const int32 Seed)
    {
        AutoPilotJitter.Initialize(Seed);
        bAutoPilotJitter = Seed != 0;
    }
    // AMPLITUDE du tremblement, en fraction de demi-couloir. C'est le reglage
    // d'ADRESSE du pilote : a 0,06 il traverse les 50 stages sans mourir une
    // seule fois (mesure sur 8 graines), donc il ne mesure plus rien. Ce
    // parametre permet de le calibrer sur une adresse humaine avant d'en tirer
    // la moindre conclusion sur la courbe de difficulte.
    void SetAutoPilotJitterAmplitude(const float Amplitude)
    {
        AutoPilotJitterAmplitude = FMath::Max(0.0f, Amplitude);
    }
    // Bench statique : le pilote joue mais n'AVANCE jamais, donc la balle
    // rallie dans un seul stage. Supprime les hitches de transition de stage
    // qui polluent la queue de latence (p99 / 1% low) a haute resolution.
    void SetAutoPilotHold(const bool bEnabled) { bAutoPilotHold = bEnabled; }
#endif
#if !UE_BUILD_SHIPPING
    void SetQaCaptureState(double Travel, float BallDepth, int32 Score, float StageTime, bool bFreeze);
    void ConfigureQaEditorCaptureStage();
    void RestoreQaEditorCaptureStage();
    void LogAutoPilotSummary() const;
#endif

    void SetEditorActive(bool bActive);
    void SetEditorTool(ERicocheyEditorTool Tool);
    void EditorInteract(const FVector2D& NormalizedPosition);
    void EditorUndo();
    void EditorRedo();
    bool EditorSave();
    void StepEditorStage(int32 Delta);
    void StepEditorDepth(float Delta);
    void EditorAdjustSelection(ERicocheyEditorAdjustment Adjustment);

    const FRicocheySimulationState& GetSimulationState() const { return Simulation.GetState(); }
    // Zone-cible ECRAN de la raquette (px) : centre + rayon projetés depuis sa
    // position monde. Sert à n'engager la visée tactile QUE si le doigt part
    // SUR la raquette. Une reconstruction normalisee couvre la premiere frame
    // Metal si la projection n'est pas encore disponible.
    bool GetPaddleGrabZone(class APlayerController* PC, FVector2D& OutCenterPx, float& OutRadiusPx) const;
    const FRicocheyLevelPack& GetLevelPack() const { return LevelPack; }
    int32 GetCurrentStageIndex() const { return CurrentStageIndex; }
    int32 GetEditorStageIndex() const { return EditorStageIndex; }
    float GetEditorDepth() const { return EditorDepth; }
    ERicocheyEditorTool GetEditorTool() const { return EditorTool; }
    bool IsEditorDirty() const { return bEditorDirty; }
    bool IsEditorActive() const { return bEditorActive; }
    const FString& GetEditorPassabilitySummary() const { return EditorPassabilitySummary; }
#if !UE_BUILD_SHIPPING
    bool IsGodMode() const { return bGodMode; }
#else
    bool IsGodMode() const { return false; }
#endif
    bool HasEditorSelection() const;
    bool GetEditorSelectionSnapshot(FRicocheyEditorSelectionSnapshot& OutSnapshot) const;
    FString GetEditorSelectionDescription() const;

private:
    void ApplyVisualState(float DeltaSeconds);
    void ConfigureMesh(UMeshComponent* Component, const FLinearColor& Color, bool bEmissive);
    void ApplySurfaceMaterial(
        UMeshComponent* Component,
        FName SurfaceToken,
        const FLinearColor& Tint,
        const FVector2D& UVScale = FVector2D(1.0f, 1.0f));
    FName ApplyGateSurfaceMaterial(
        UMeshComponent* Component,
        const FRicocheyCorridorSection& Section,
        FLinearColor& OutTint);
    void PlaySurfaceImpact(
        ERicocheyImpactSound Sound,
        FName SurfaceToken,
        float Strength,
        const FRicocheyGateData* Gate = nullptr);
    float AcousticChamberDepth() const;
    float GateOpenAreaRatio(const FRicocheyGateData& Gate) const;
    void SetLevelPieceDepthColor(UStaticMeshComponent* Component, const FLinearColor& BaseColor, float FarScale, float NearScale);
    void RebuildStageVisuals();
    // Construit les visuels d'une tranche (gates, obstacles, bonus, sols,
    // coque) avec la famille PBR et le neon de SON stage.
    void BuildCorridorSection(int32 SectionSlot);
    // Stage reellement joue apres le courant (INDEX_NONE : fin d'episode,
    // menu ou atelier — une seule tranche dans ces cas).
    int32 NextStageIndexForWindow() const;
    // Neon du theme a une profondeur du couloir (repere Travel courant).
    FLinearColor SectionNeonAtDepth(float CorridorDepth) const;
    void RebuildSynthwaveDecor();
    void ClearStageVisuals();
    UStaticMeshComponent* AddLevelBox(
        const FString& Name,
        float DataDepth,
        const FVector& TransverseOffset,
        const FVector& Size,
        const FLinearColor& Color,
        bool bEmissive = false,
        float ForwardRotation = 0.0f);
    UStaticMeshComponent* AddLevelSphere(
        const FString& Name,
        float DataDepth,
        const FVector& TransverseOffset,
        const FVector& Size,
        const FLinearColor& Color,
        bool bEmissive = false);
    UStaticMeshComponent* AddLevelPickup(
        const FString& Name,
        float DataDepth,
        const FVector& TransverseOffset,
        const FVector& Size,
        const FLinearColor& Color);
    // GateIndex est ici l'index GLOBAL dans les tableaux Gate* partages ; les
    // gates du stage courant restent en tete (index sim == index visuel).
    void AddGateVisual(
        const FRicocheyGateData& Gate,
        const FRicocheyStageTheme& Theme,
        int32 GateIndex,
        const FRicocheyCorridorSection& Section);
    void AddGateVisualLegacy(const FRicocheyGateData& Gate, const FRicocheyStageTheme& Theme, int32 GateIndex);
    void BuildGateInstances(const FRicocheyGateData& Gate, int32 GateIndex, float TimeSeconds);
    void UpdateDynamicGateVisuals(float TimeSeconds);
    void AddOpeningOutline(
        const FRicocheyGateData& Gate,
        const FRicocheyHoleData& Hole,
        const FLinearColor& Color,
        int32 OpeningIndex);
    void AddFloorInstances(
        const FRicocheyStageData& Stage,
        UInstancedStaticMeshComponent* DarkTiles,
        UInstancedStaticMeshComponent* LightTiles,
        bool bTrimAtSpan);
    void ProcessStageProgress(const FRicocheySimulationState& Previous, const FRicocheySimulationState& Current);
    // FX render-only : aucun de ces chemins ne touche la simulation.
    void ReactToSimEvent(const FRicocheySimEventRecord& Event);
    void Punch(float Seconds);
    void RequestShake(float Amplitude);
    void RequestVibration(float Amplitude, float Seconds);
    void TriggerImpactFx(
        double AbsoluteDepth,
        const FVector2D& Transverse,
        const FLinearColor& Color,
        float Strength,
        float ShakeAmplitude,
        int32 SparkCount);
    void SpawnSparks(
        const FVector& DepthSpaceAnchor,
        const FLinearColor& Color,
        int32 Count,
        float Strength,
        uint32 Seed);
    void UpdateJuiceFx(float DeltaSeconds, float ViewOrigin, const FLinearColor& StageNeon);
    void InitializeImpactAudioPool();
    void StopImpactAudioPool();
    void InitializeBallReflection();
    void UpdateBallReflection(float DeltaSeconds, const FVector& BallLocation, bool bVisible);
    void UpdateMusic();
    // Reapplique le profil de performance ADAPTATIF au redimensionnement :
    // sans cela, un passage en plein ecran natif gardait le TSR 200 % d'une
    // petite fenetre et l'allocation transitoire Vulkan depassait 4 Gio
    // (crash SIGSEGV reproduit et symbolise le 16/07).
    void HandleViewportResized(FViewport* Viewport, uint32 Unused);
    void PlayStingerInternal(ERicocheyStinger Kind);
    FVector2D BallTransverseWorld(const FVector2D& NormalizedBall) const;
    bool BallFitsOpening(
        const FRicocheyGateData& Gate,
        const FVector2D& ImpactPoint,
        float TimeSeconds,
        const FVector2D& WorldHalf) const;
    bool BallHitsObstacle(
        const FRicocheyObstacleData& Obstacle,
        const FVector2D& ImpactPoint,
        float TimeSeconds,
        const FVector2D& WorldHalf) const;
    void ResetGateTraversalState();
    void AdvanceStage();
    void PushEditorUndo();
    void SwitchEditorHistory(int32 TargetStageIndex);
    void SortEditorGates(FRicocheyStageData& Stage);
    void DeleteNearestEditorItem(float X, float Y);
    void SelectNearestEditorItem(float X, float Y);
    FLinearColor CurrentThemeColor(float Value = 1.0f) const;
    bool IsPortraitViewport() const;

    UPROPERTY()
    TObjectPtr<USceneComponent> SceneRoot;

    UPROPERTY()
    TObjectPtr<UCameraComponent> Camera;

    UPROPERTY()
    TObjectPtr<UPostProcessComponent> PostProcess;

    UPROPERTY()
    TObjectPtr<UExponentialHeightFogComponent> Fog;

    UPROPERTY()
    // Ambiante de scene : sans elle le metal n'a rien a reflechir (cause n°1
    // du « metal terne » — il n'existait AUCUNE lumiere ambiante avant le 03/08).
    // Declaree comme les autres lumieres, sans UPROPERTY (cette section n'est
    // pas reflechie par UHT).
    TObjectPtr<USkyLightComponent> StageSkyLight;

    TObjectPtr<UPointLightComponent> CyanLight;

    UPROPERTY()
    TObjectPtr<UPointLightComponent> MagentaLight;

    UPROPERTY()
    TObjectPtr<UPointLightComponent> AccentLight;

    UPROPERTY()
    TObjectPtr<UPointLightComponent> BallKeyLight;

    UPROPERTY()
    TObjectPtr<UPointLightComponent> BallRimLight;

    UPROPERTY()
    TObjectPtr<UPointLightComponent> BallFillLight;

    UPROPERTY()
    TObjectPtr<UPointLightComponent> ImpactLight;

    UPROPERTY()
    TObjectPtr<UPointLightComponent> PaddleGlowLight;

    UPROPERTY()
    TObjectPtr<UInstancedStaticMeshComponent> SparkInstances;

    UPROPERTY()
    TObjectPtr<UInstancedStaticMeshComponent> SpeedStreakInstances;

    // Vitre Shufflepuck 3D : panneau de verre devant la raquette, fissures en
    // geometrie instanciee, eclats d'explosion 3D au game over.
    // Vague 3 phase B : balles supplementaires du bonus Multi (max 5 extras)
    // et cadre de la raquette jumelle — VISIBLE, contrairement a l'oracle 3D
    // qui attrapait des balles avec une raquette jamais dessinee.
    UPROPERTY()
    TArray<TObjectPtr<UStaticMeshComponent>> ExtraBallMeshes;

    UPROPERTY()
    TArray<TObjectPtr<UStaticMeshComponent>> TwinPieces;

    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> GlassPane;

    // Reticule d'arrivee : 4 barres neon formant un carre de visee sur le
    // plan de la prochaine porte, au point d'impact PREDIT de la balle
    // (render-only, meme physique laterale que la simulation).
    UPROPERTY()
    TArray<TObjectPtr<UStaticMeshComponent>> AimReticleBars;

    UPROPERTY()
    TObjectPtr<UInstancedStaticMeshComponent> GlassCrackInstances;

    UPROPERTY()
    TObjectPtr<UInstancedStaticMeshComponent> GlassShardInstances;

    UPROPERTY()
    TObjectPtr<UAudioComponent> MusicComponent;

    UPROPERTY()
    TObjectPtr<USoundWaveProcedural> MusicWave;

    // Pool fixe de voix procedurales 2D. Sur iOS, creer/detruire une voix
    // spatialisee a chaque rebond finissait par affamer le mixer et retardait
    // les sons jusqu'a la perte de vie.
    UPROPERTY()
    TArray<TObjectPtr<UAudioComponent>> ImpactAudioComponents;

    UPROPERTY()
    TArray<TObjectPtr<USoundWaveProcedural>> ImpactAudioWaves;

    // Cubemap locale mise a jour autour de la bille. Le materiau l'echantillonne
    // avec ReflectionVectorWS : vrai environnement reflechi aussi sur iOS, ou
    // Lumen/HWRT n'est pas disponible.
    UPROPERTY()
    TObjectPtr<USceneCaptureComponentCube> BallReflectionCapture;

    UPROPERTY()
    TObjectPtr<UTextureRenderTargetCube> BallReflectionTarget;

    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> BallMesh;

    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> PaddleMesh;

    UPROPERTY()
    TArray<TObjectPtr<UStaticMeshComponent>> PaddlePieces;

    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> PaddleGlass;

    UPROPERTY()
    TArray<TObjectPtr<UStaticMeshComponent>> TunnelPieces;

    UPROPERTY()
    TArray<TObjectPtr<UStaticMeshComponent>> TunnelEdges;

    UPROPERTY()
    TArray<TObjectPtr<UStaticMeshComponent>> TunnelShell;

    UPROPERTY()
    TObjectPtr<UInstancedStaticMeshComponent> FloorDarkTiles;

    UPROPERTY()
    TObjectPtr<UInstancedStaticMeshComponent> FloorLightTiles;

    // Seconde paire de sols : la tranche lointaine garde son propre damier et
    // sa propre teinte (paires attribuees par VisualSet).
    UPROPERTY()
    TObjectPtr<UInstancedStaticMeshComponent> FloorDarkTilesB;

    UPROPERTY()
    TObjectPtr<UInstancedStaticMeshComponent> FloorLightTilesB;

    UPROPERTY()
    TArray<TObjectPtr<UProceduralMeshComponent>> GateWallMeshes;

    UPROPERTY()
    TArray<TObjectPtr<UInstancedStaticMeshComponent>> GateOutlineInstances;

    UPROPERTY()
    TObjectPtr<UInstancedStaticMeshComponent> SynthwavePrimaryBars;

    UPROPERTY()
    TObjectPtr<UInstancedStaticMeshComponent> SynthwaveSecondaryBars;

    UPROPERTY()
    TObjectPtr<UInstancedStaticMeshComponent> SynthwaveAccentBars;

    UPROPERTY()
    TObjectPtr<UInstancedStaticMeshComponent> SynthwaveGridLines;

    UPROPERTY()
    TObjectPtr<UInstancedStaticMeshComponent> SynthwaveStars;

    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> SynthwaveSun;

    UPROPERTY()
    TArray<TObjectPtr<UStaticMeshComponent>> SynthwaveSunBands;

    UPROPERTY()
    TArray<TObjectPtr<UStaticMeshComponent>> LevelPieces;

    UPROPERTY()
    TObjectPtr<UStaticMesh> CubeMesh;

    UPROPERTY()
    TObjectPtr<UStaticMesh> SphereMesh;

    UPROPERTY()
    TObjectPtr<UStaticMesh> BallArtMesh;

    UPROPERTY()
    TObjectPtr<UStaticMesh> PaddleBeamArtMesh;

    UPROPERTY()
    TObjectPtr<UStaticMesh> PickupArtMesh;

    UPROPERTY()
    TObjectPtr<UStaticMesh> CylinderArtMesh;

    UPROPERTY()
    TObjectPtr<UStaticMesh> ConeArtMesh;

    UPROPERTY()
    TObjectPtr<UStaticMesh> PyramidArtMesh;

    UPROPERTY()
    TObjectPtr<UStaticMesh> MagnetBodyArtMesh;

    UPROPERTY()
    TObjectPtr<UStaticMesh> MagnetTipsArtMesh;

    UPROPERTY()
    TObjectPtr<UStaticMesh> PickupLifeArtMesh;

    UPROPERTY()
    TObjectPtr<UStaticMesh> PickupShieldArtMesh;

    UPROPERTY()
    TObjectPtr<UStaticMesh> PickupX2ArtMesh;

    UPROPERTY()
    TObjectPtr<UStaticMesh> PickupGenericArtMesh;

    UPROPERTY()
    TObjectPtr<UStaticMesh> BumperArtMesh;

    UPROPERTY()
    TObjectPtr<UStaticMesh> BrickArtMesh;

    UPROPERTY()
    TObjectPtr<UStaticMesh> FinishArtMesh;

    UPROPERTY()
    TObjectPtr<UMaterialInterface> EmissiveMaterial;

    UPROPERTY()
    TObjectPtr<UMaterialInterface> BallMaterial;

    UPROPERTY()
    TObjectPtr<UMaterialInterface> ShellMaterial;

    UPROPERTY()
    TObjectPtr<UMaterialInterface> SurfaceMaterial;

    UPROPERTY()
    TObjectPtr<UMaterialInterface> PaddleMaterial;

    UPROPERTY()
    TObjectPtr<UMaterialInterface> GlassMaterial;

    TArray<float> LevelPieceDepths;
    TArray<FVector> LevelPieceOffsets;
    TArray<int32> LevelPieceObstacleIndices;
    TArray<int32> LevelPiecePowerUpIndices;
    TArray<FLinearColor> LevelPieceBaseColors;
    TArray<FVector2D> LevelPieceDepthColorScales;
    // Tranche d'appartenance de chaque piece : la profondeur stockee reste
    // LOCALE au stage, la base vient de CorridorSections[slot] chaque frame.
    TArray<int32> LevelPieceSlots;
    // Fenetre visuelle : tranche 0 = stage courant (base 0), tranche 1 = le
    // stage reellement joue ensuite. Une seule tranche en menu/atelier.
    TArray<FRicocheyCorridorSection> CorridorSections;
    int32 ActiveBuildSlot = 0;
    TArray<FLinearColor> GateFillBaseColors;
    TArray<FLinearColor> GateOutlineBaseColors;
    TArray<FVector2D> GateFillDepthColorScales;
    TArray<FName> GateSurfaceTokens;
    TArray<bool> GateDynamicFlags;
    TArray<uint8> GateTraversalStates;
    TArray<uint8> ObstacleTraversalStates;
    TArray<int32> ObstacleHitPoints;
    TArray<bool> ObstacleBrokenStates;
    FName ActiveStageSurfaceToken = NAME_None;
    FLinearColor ActiveStageSurfaceTint = FLinearColor::White;
    FString EditorPassabilitySummary = TEXT("PASSAGE NON AUDITE");
    FRicocheyLevelPack LevelPack;
    // Episode dont le pack est actuellement charge (evite de relire le JSON a
    // chaque changement de mode). Repli sur 1 si un pack 2/3 manque.
    int32 LoadedEpisode = 1;
    FRicocheySimulation Simulation;
    FRicocheyInputFrame CurrentInput;
    bool bLaunchQueued = false;
    TArray<FRicocheyStageData> EditorUndoStack;
    TArray<FRicocheyStageData> EditorRedoStack;
    TMap<int32, TArray<FRicocheyStageData>> EditorUndoHistory;
    TMap<int32, TArray<FRicocheyStageData>> EditorRedoHistory;
    double FixedAccumulator = 0.0;
    float MenuTravel = 0.0f;
    float EditorDepth = 900.0f;
    float LastWorldHalfWidth = 0.0f;
    float LastWorldHalfHeight = 0.0f;
    // Position monde + demi-taille de la raquette au dernier rendu (pour la
    // zone-cible tactile). Mises à jour dans ApplyVisualState.
    FVector CachedPaddleWorldCenter = FVector::ZeroVector;
    float CachedPaddleWorldHalf = 0.0f;
    float LastGateVisualUpdateTime = -1000.0f;
    int32 CurrentStageIndex = 0;
    int32 EditorStageIndex = 0;
    int32 SelectedEditorType = -1;
    int32 SelectedEditorIndex = -1;
    int32 SelectedEditorSubIndex = -1;
    int32 VisualGeneration = 0;
    ERicocheyRunMode CurrentMode = ERicocheyRunMode::Episode1;
    ERicocheyEditorTool EditorTool = ERicocheyEditorTool::Select;
    bool bRunActive = false;
    bool bEditorActive = false;
    bool bEditorDirty = false;
    bool bAutoPilot = false;
#if !UE_BUILD_SHIPPING
    bool bAutoPilotSabotage = false;
    bool bAutoPilotHold = false;
    bool bAutoPilotJitter = false;
    FRandomStream AutoPilotJitter;
    FVector2D AutoPilotJitterOffset = FVector2D::ZeroVector;
    float AutoPilotJitterAge = 0.0f;
    float AutoPilotJitterAmplitude = 0.06f;
#endif
    FVector2D AutoPilotPaddle = FVector2D::ZeroVector;
    TArray<FRicocheyGlassCrack> GlassCracks;
    int32 GlassLivesCache = -1;
    FVector2D LastDeathBallPos = FVector2D::ZeroVector;
    // Segments (AY, AZ, BY, BZ) au plan raquette, regeneres quand les
    // fissures changent ; eclats animes pendant GlassShatterT secondes.
    TArray<FVector4> GlassCrackSegments;
    TArray<float> GlassCrackWidths;
    TArray<float> GlassCrackDepths; // jitter de profondeur par segment (parallaxe 3D)
    bool bGlassCracksDirty = false;
    bool bGlassShatterPending = false;
    float GlassShatterT = 0.0f;
    float GlassFxTime = 0.0f;
    float GlassBreakFlashT = 0.0f;
    // Boule du game over : elle TRAVERSE la vitre vers la camera, le fracas
    // part au contact exact du panneau (Shufflepuck).
    bool bBallCrashPending = false;
    bool bBallCrashCrossed = false;
    float BallCrashT = 0.0f;
    FVector BallCrashPos = FVector::ZeroVector;
    FVector BallCrashVel = FVector::ZeroVector;
    TArray<FVector> GlassShardPositions;
    TArray<FVector> GlassShardVelocities;
    TArray<FVector> GlassShardAxes;
    TArray<float> GlassShardAngles;
    TArray<float> GlassShardRates;
    TArray<FVector2D> GlassShardSizes;
    void UpdateGlassFx(float DeltaSeconds, float ViewOrigin, float HalfWidth, float HalfHeight);
    // Verdict lisse du reticule (passe/bonk) pour eviter le papillotement de
    // couleur quand la prediction oscille au bord d'une ouverture.
    float AimReticlePassAlpha = 1.0f;
    void UpdateAimReticle(
        float DeltaSeconds,
        float ViewOrigin,
        float TravelValue,
        float OpeningTime,
        float HalfWidth,
        float HalfHeight,
        float BallVisualRadius);
#if !UE_BUILD_SHIPPING
    bool bGodMode = false;
    TOptional<FRicocheyStageData> QaEditorOriginalStage;
    int32 AutoPilotDeathsMiss = 0;
    int32 AutoPilotDeathsGate = 0;
    int32 AutoPilotDeathsTimeout = 0;
    int32 AutoPilotGameOvers = 0;
    int32 AutoPilotStagesCleared = 0;
    int32 AutoPilotCatches = 0;
#endif
    bool bQaFreeze = false;
    bool bUltraVisuals = false;
    bool bHighQualityRequested = true;
    FIntPoint LastViewportPixels = FIntPoint::ZeroValue;
    bool bColorAssist = false;
    bool bComfortFx = false;
    bool bAudioEnabled = true;
    int32 CosmeticBallStyle = 0;
    int32 CosmeticPaddleStyle = 0;

    // --- Etat feel/juice : presentation pure, jamais lu par la simulation ---
    TArray<FRicocheySimEventRecord> DrainedEvents;
    TArray<FRicocheyVibrationPulse> PendingVibrations;
    int32 HitStopTicks = 0;
    float HitStopT = 0.0f;
    float SmoothedBoostAlpha = 0.0f;
    float ShakeT = 0.0f;
    float ShakeAmplitude = 0.0f;
    float ShakeClock = 0.0f;
    float ImpactFlashT = 0.0f;
    float DangerFlashT = 0.0f;
    float StageClearT = 0.0f;
    float CatchPulseT = 0.0f;
    bool bLastCatchClutch = false;
    bool bLastCatchClean = false;
    float ImpactLightT = 0.0f;
    float ImpactLightStrength = 0.0f;
    FVector ImpactLightAnchor = FVector::ZeroVector;
    TArray<float> GateImpactFlash;
    // Etincelles : pool fixe, X = profondeur absolue convertie chaque frame.
    TArray<FVector> SparkPositions;
    TArray<FVector> SparkVelocities;
    TArray<float> SparkLives;
    TArray<float> SparkMaxLives;
    TArray<float> SparkSizes;
    TArray<FLinearColor> SparkColors;
    int32 NextSparkIndex = 0;
    TArray<FVector4> StreakLayout;
    float LastImpactAudioClock = -10.0f;
    int32 ImpactAudioThisFrame = 0;
    int32 NextImpactAudioVoice = 0;
    float BallReflectionCaptureAccumulator = 0.0f;
    bool bBallReflectionCaptured = false;
    // Musique generative : file de mesures PCM alimentee au fil de l'eau.
    int32 MusicBarIndex = 0;
    int32 MusicIntensity = -1;
    float MusicDuck = 0.0f;
    bool bMusicEnabled = true;
    int32 PendingGameOverScore = -1;
    int32 PendingGameOverStage = 0;
    int32 PendingVictoryScore = -1;
    int32 PendingVictoryStage = 0;
    bool bVictoryReached = false;
};
