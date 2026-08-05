#include "RicocheyTunnelPawn.h"

#include "Camera/CameraComponent.h"
#include "Components/AudioComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/MeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Engine/TextureCube.h"
#include "Components/PostProcessComponent.h"
#include "Components/SceneCaptureComponentCube.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTargetCube.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "RicocheyAutoPilotBrain.h"
#include "RicocheyGateGeometry.h"
#include "RicocheyImpactAudio.h"
#include "RicocheyOriginalArtSpec.h"
#include "RicocheyPerformanceProfile.h"
#include "RicocheySurfaceCatalog.h"
#include "RicocheySynthMusic.h"
#include "Sound/SoundWaveProcedural.h"
#include "UnrealClient.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
constexpr int32 RingCount = 38;
constexpr int32 PiecesPerRing = 4;
constexpr float RingSpacing = 220.0f;
constexpr float PortraitHalfWidth = 360.0f;
constexpr float PortraitHalfHeight = 480.0f;
constexpr float WideHalfHeight = 260.0f;
constexpr float ProjectionFocal = 600.0f;
constexpr float FovWiden = 1.15f;
constexpr float EditorBuildAhead = 820.0f;
constexpr float BallRadius = FRicocheyOriginalArtSpec::BallGameplayRadius;
constexpr uint8 GateLocationMask = 0x03;
constexpr uint8 GateScoredMask = 0x80;
constexpr uint8 GateBefore = 0;
constexpr uint8 GateInsideForward = 1;
constexpr uint8 GateAfter = 2;
constexpr uint8 GateInsideReverse = 3;
constexpr int32 ImpactAudioVoiceCount = 12;
#if PLATFORM_IOS
constexpr uint32 BallReflectionResolution = 128;
constexpr float BallReflectionCaptureInterval = 3.0f;
#elif PLATFORM_MAC
constexpr uint32 BallReflectionResolution = 128;
constexpr float BallReflectionCaptureInterval = 2.0f;
#else
constexpr uint32 BallReflectionResolution = 256;
constexpr float BallReflectionCaptureInterval = 1.25f;
#endif

struct FSynthwavePalette
{
    FLinearColor Primary;
    FLinearColor Secondary;
    FLinearColor Accent;
    FLinearColor Sun;
};

FSynthwavePalette SynthwavePaletteForMode(const ERicocheyRunMode Mode, const int32 StageIndex)
{
    switch (Mode)
    {
    case ERicocheyRunMode::Episode2:
        // Laser arcade : vert acide, ultraviolet et bleu electrique.
        return {
            FLinearColor(0.16f, 1.00f, 0.42f),
            FLinearColor(0.82f, 0.08f, 1.00f),
            FLinearColor(0.05f, 0.62f, 1.00f),
            FLinearColor(1.00f, 0.08f, 0.58f),
        };
    case ERicocheyRunMode::Episode3:
        // Metal sunset : orange chaud oppose au cyan, avec des ponctuations roses.
        return {
            FLinearColor(1.00f, 0.28f, 0.035f),
            FLinearColor(0.05f, 0.72f, 1.00f),
            FLinearColor(1.00f, 0.06f, 0.52f),
            FLinearColor(1.00f, 0.50f, 0.04f),
        };
    case ERicocheyRunMode::Infinite:
    {
        // Infini change de combinaison sans bruit aleatoire image par image.
        const uint8 Hue = static_cast<uint8>((StageIndex * 37 + 218) % 255);
        return {
            FLinearColor::MakeFromHSV8(Hue, 244, 255),
            FLinearColor::MakeFromHSV8(static_cast<uint8>(Hue + 94), 250, 255),
            FLinearColor::MakeFromHSV8(static_cast<uint8>(Hue + 166), 238, 255),
            FLinearColor::MakeFromHSV8(static_cast<uint8>(Hue + 28), 245, 255),
        };
    }
    case ERicocheyRunMode::Daily:
        return {
            FLinearColor(1.00f, 0.58f, 0.04f),
            FLinearColor(0.02f, 0.82f, 1.00f),
            FLinearColor(1.00f, 0.05f, 0.54f),
            FLinearColor(1.00f, 0.18f, 0.025f),
        };
    case ERicocheyRunMode::Episode1:
    default:
        // Signature Ricochey : cyan CRT, rose arcade, ultraviolet et soleil orange.
        return {
            FLinearColor(0.02f, 0.86f, 1.00f),
            FLinearColor(1.00f, 0.035f, 0.62f),
            FLinearColor(0.48f, 0.08f, 1.00f),
            FLinearColor(1.00f, 0.22f, 0.035f),
        };
    }
}

FSynthwavePalette ApplyColorAssist(const FSynthwavePalette& Palette, const bool bEnabled)
{
    if (!bEnabled)
    {
        return Palette;
    }
    // Bleu/orange haute-luminance : les familles restent distinctes sans
    // reposer sur l'opposition rouge/vert.
    return {
        FLinearColor(0.02f, 0.78f, 1.00f),
        FLinearColor(1.00f, 0.56f, 0.03f),
        FLinearColor(0.72f, 0.88f, 1.00f),
        FLinearColor(1.00f, 0.24f, 0.02f),
    };
}

FVector2D CurrentWorldHalfExtents()
{
    FIntPoint ViewSize(1280, 720);
    if (GEngine != nullptr && GEngine->GameViewport != nullptr && GEngine->GameViewport->Viewport != nullptr)
    {
        ViewSize = GEngine->GameViewport->Viewport->GetSizeXY();
    }
    if (ViewSize.Y > ViewSize.X)
    {
        return FVector2D(PortraitHalfWidth, PortraitHalfHeight);
    }
    const float Ratio = static_cast<float>(FMath::Max(1, ViewSize.X)) / static_cast<float>(FMath::Max(1, ViewSize.Y));
    return FVector2D(FMath::RoundToFloat(WideHalfHeight * FMath::Clamp(Ratio, 1.5f, 2.4f)), WideHalfHeight);
}

float CurrentViewportAspect()
{
    if (GEngine != nullptr && GEngine->GameViewport != nullptr && GEngine->GameViewport->Viewport != nullptr)
    {
        const FIntPoint ViewSize = GEngine->GameViewport->Viewport->GetSizeXY();
        return static_cast<float>(FMath::Max(1, ViewSize.X)) / static_cast<float>(FMath::Max(1, ViewSize.Y));
    }
    return 16.0f / 9.0f;
}

FLinearColor WithValue(const FLinearColor& Color, const float Scale)
{
    return FLinearColor(
        FMath::Clamp(Color.R * Scale, 0.0f, 1.0f),
        FMath::Clamp(Color.G * Scale, 0.0f, 1.0f),
        FMath::Clamp(Color.B * Scale, 0.0f, 1.0f),
        Color.A);
}

FLinearColor SaturatedThemeColor(
    const FRicocheyStageTheme& Theme,
    const float Value,
    const float MinimumSaturation = 0.90f)
{
    return FLinearColor::MakeFromHSV8(
        static_cast<uint8>(FMath::RoundToInt(FMath::Frac(Theme.Hue) * 255.0f)),
        static_cast<uint8>(FMath::Clamp(FMath::RoundToInt(FMath::Max(Theme.Saturation, MinimumSaturation) * 255.0f), 0, 255)),
        static_cast<uint8>(FMath::Clamp(FMath::RoundToInt(Value * 255.0f), 0, 255)));
}

FLinearColor CoolCorridorColor(const FRicocheyStageTheme& Theme, const float Value)
{
    FLinearColor Color = SaturatedThemeColor(Theme, Value, 0.90f);
    Color.G *= 0.72f;
    Color.R = FMath::Max(Color.R, Color.B * 0.14f);
    return Color;
}

float InitialEditorDepth(const FRicocheyStageData& Stage)
{
    float Depth = Stage.Span > 500.0f ? Stage.Span - 300.0f : 900.0f;
    for (const FRicocheyGateData& Item : Stage.Gates)
    {
        Depth = FMath::Min(Depth, Item.Z);
    }
    for (const FRicocheyObstacleData& Item : Stage.Obstacles)
    {
        Depth = FMath::Min(Depth, Item.Z);
    }
    for (const FRicocheyPowerUpData& Item : Stage.PowerUps)
    {
        Depth = FMath::Min(Depth, Item.Z);
    }
    for (const FRicocheyMagnetData& Item : Stage.Magnets)
    {
        Depth = FMath::Min(Depth, Item.Z);
    }
    return FMath::Clamp(Depth, 300.0f, FMath::Max(300.0f, Stage.Span - 200.0f));
}

bool IsDynamicOpening(const FRicocheyHoleData& Hole)
{
    return !Hole.Mode.IsEmpty() && !Hole.Mode.Equals(TEXT("fixed"), ESearchCase::IgnoreCase)
        && !Hole.Mode.Equals(TEXT("hole"), ESearchCase::IgnoreCase);
}

}

ARicocheyTunnelPawn::ARicocheyTunnelPawn()
{
    PrimaryActorTick.bCanEverTick = true;
    SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    SetRootComponent(SceneRoot);

    Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
    Camera->SetupAttachment(SceneRoot);
    Camera->SetFieldOfView(72.0f);
    Camera->bConstrainAspectRatio = false;
    Camera->bOverrideAspectRatioAxisConstraint = true;
    Camera->SetAspectRatioAxisConstraint(EAspectRatioAxisConstraint::AspectRatio_MaintainXFOV);

    BallReflectionCapture = CreateDefaultSubobject<USceneCaptureComponentCube>(
        TEXT("BallReflectionCapture"));
    BallReflectionCapture->SetupAttachment(SceneRoot);
    BallReflectionCapture->bCaptureEveryFrame = false;
    BallReflectionCapture->bCaptureOnMovement = false;
    BallReflectionCapture->bAlwaysPersistRenderingState = false;
    BallReflectionCapture->bCaptureRotation = false;
    BallReflectionCapture->CaptureSource = ESceneCaptureSource::SCS_SceneColorHDR;
    BallReflectionCapture->MaxViewDistanceOverride = 5200.0f;
    BallReflectionCapture->LODDistanceFactor = 1.5f;
    BallReflectionCapture->bUseRayTracingIfEnabled = false;
    // Une sonde miroir ne doit pas rendre six fois Lumen, les ombres, le
    // brouillard et tout le post-process. Les couleurs/emissifs/lumieres
    // directes suffisent pour une cubemap nette et evitent les gros hitches.
    BallReflectionCapture->ShowFlags.DisableAdvancedFeatures();
    BallReflectionCapture->ShowFlags.SetDynamicShadows(false);
    BallReflectionCapture->ShowFlags.SetFog(false);
    BallReflectionCapture->ShowFlags.SetPostProcessing(false);

    PostProcess = CreateDefaultSubobject<UPostProcessComponent>(TEXT("PostProcess"));
    PostProcess->SetupAttachment(SceneRoot);
    PostProcess->bUnbound = true;
    PostProcess->Settings.bOverride_BloomIntensity = true;
    PostProcess->Settings.BloomIntensity = 0.66f;
    PostProcess->Settings.bOverride_BloomThreshold = true;
    PostProcess->Settings.BloomThreshold = 0.86f;
    PostProcess->Settings.bOverride_AutoExposureMethod = true;
    PostProcess->Settings.AutoExposureMethod = EAutoExposureMethod::AEM_Manual;
    PostProcess->Settings.bOverride_AutoExposureBias = true;
    // Base claire mais non delavee. Le theme du stage ajuste ensuite
    // l'exposition chaque image (ouverture lumineuse, stages dark plus denses).
    // Redescendue le 03/08 : depuis l'ajout de la SkyLight, des lumieres x3
    // et du sol eclairci, l'ancien reglage delavait tout en blanc.
    PostProcess->Settings.AutoExposureBias = 0.10f;
    PostProcess->Settings.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
    PostProcess->Settings.AutoExposureApplyPhysicalCameraExposure = false;
    PostProcess->Settings.bOverride_VignetteIntensity = true;
    PostProcess->Settings.VignetteIntensity = 0.06f;
    PostProcess->Settings.bOverride_SceneFringeIntensity = true;
    PostProcess->Settings.SceneFringeIntensity = 0.0f;
    PostProcess->Settings.bOverride_LensFlareIntensity = true;
    // Le profil Ultra active deja la qualite lens flare. Une intensite basse
    // rend les sources neon et le soleil lisibles en 4K sans voiler le HUD.
    PostProcess->Settings.LensFlareIntensity = 0.0f;
    PostProcess->Settings.bOverride_ColorSaturation = true;
    PostProcess->Settings.ColorSaturation = FVector4(1.16f, 1.16f, 1.16f, 1.0f);
    PostProcess->Settings.bOverride_ColorContrast = true;
    // Contraste releve : c'est lui qui fait ressortir le metal et les neons.
    PostProcess->Settings.ColorContrast = FVector4(1.20f, 1.20f, 1.20f, 1.0f);
    // Motion blur calibre : quasi nul en croisiere, il ne s'exprime qu'avec
    // la vitesse (piloté par tick dans ApplyVisualState) et reste borne court
    // pour ne jamais salir la lecture de la balle.
    PostProcess->Settings.bOverride_MotionBlurAmount = true;
    PostProcess->Settings.MotionBlurAmount = 0.12f;
    PostProcess->Settings.bOverride_MotionBlurMax = true;
    PostProcess->Settings.MotionBlurMax = 18.0f;
    PostProcess->BlendWeight = 1.0f;
    Camera->PostProcessSettings = PostProcess->Settings;
    Camera->PostProcessBlendWeight = 1.0f;

    Fog = CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("TunnelFog"));
    Fog->SetupAttachment(SceneRoot);
    Fog->FogDensity = 0.00022f;
    Fog->FogHeightFalloff = 0.0016f;
    Fog->FogInscatteringLuminance = FLinearColor(0.030f, 0.026f, 0.055f);
    Fog->FogMaxOpacity = 0.46f;
    Fog->bEnableVolumetricFog = false;
    Fog->VolumetricFogScatteringDistribution = 0.72f;
    Fog->VolumetricFogAlbedo = FColor(86, 160, 208);
    Fog->VolumetricFogExtinctionScale = 0.30f;

    // AMBIANTE (correctif 03/08 — David : « je voulais plus du metallique avec
    // joli reflets »). Il n'existait AUCUNE lumiere ambiante dans tout le jeu :
    // 7 point lights et rien d'autre. Or sur une surface metallic=1 la diffuse
    // vaut 0 : TOUT passe par la speculaire ambiante, qui vient de la SkyLight.
    // Sans elle, le metal ne pouvait reflechir que le tunnel — lui-meme sombre :
    // une boucle noir-reflete-noir. C'est la cause mecanique du « metal terne ».
    // Capture temps reel : le couloir neon devient lui-meme la source des
    // reflets, ce qui est exactement l'effet recherche.
    StageSkyLight = CreateDefaultSubobject<USkyLightComponent>(TEXT("StageSkyLight"));
    StageSkyLight->SetupAttachment(SceneRoot);
    // La capture temps reel EXIGE un ciel (SkyAtmosphere / VolumetricCloud /
    // mesh IsSky) : dans un tunnel ferme elle capture du NOIR et l'ecran
    // affiche un avertissement rouge. On garde donc la SkyLight comme
    // ambiante CONSTANTE, colorable par stage — c'est ce qui redonne au metal
    // quelque chose a reflechir.
    StageSkyLight->SourceType = ESkyLightSourceType::SLS_SpecifiedCubemap;
    StageSkyLight->bRealTimeCapture = false;
    // Cubemap neon generee (SourceAssets/Env/ricochey_env_neon.hdr, lat-long
    // importee en TextureCube). C'est ELLE que le metal reflechit : sans
    // environnement a reflechir, une surface metallic=1 reste noire.
    if (UTextureCube* EnvCube = LoadObject<UTextureCube>(
            nullptr, TEXT("/Game/Textures/TC_RicocheyEnvNeon.TC_RicocheyEnvNeon")))
    {
        StageSkyLight->Cubemap = EnvCube;
    }
    else
    {
        UE_LOG(LogTemp, Warning,
            TEXT("Ricochey: cubemap d'environnement absente — le metal n'aura rien a reflechir."));
    }
    StageSkyLight->bLowerHemisphereIsBlack = false;
    StageSkyLight->LowerHemisphereColor = FLinearColor(0.030f, 0.038f, 0.060f);
    StageSkyLight->SetIntensity(2.4f);
    StageSkyLight->SetVolumetricScatteringIntensity(0.30f);
    StageSkyLight->SetMobility(EComponentMobility::Movable);

    CyanLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("CyanLight"));
    CyanLight->SetupAttachment(SceneRoot);
    CyanLight->SetRelativeLocation(FVector(900.0f, -260.0f, 260.0f));
    CyanLight->SetLightColor(FLinearColor(0.12f, 0.78f, 1.0f));
    CyanLight->SetIntensity(0.0f);
    CyanLight->SetAttenuationRadius(3600.0f);
    CyanLight->SetSourceRadius(34.0f);
    CyanLight->SetCastShadows(true);

    MagentaLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("MagentaLight"));
    MagentaLight->SetupAttachment(SceneRoot);
    MagentaLight->SetRelativeLocation(FVector(2300.0f, 240.0f, -180.0f));
    MagentaLight->SetLightColor(FLinearColor(1.0f, 0.12f, 0.68f));
    MagentaLight->SetIntensity(0.0f);
    MagentaLight->SetAttenuationRadius(4200.0f);
    MagentaLight->SetSourceRadius(48.0f);
    MagentaLight->SetCastShadows(true);

    AccentLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("AccentLight"));
    AccentLight->SetupAttachment(SceneRoot);
    AccentLight->SetRelativeLocation(FVector(980.0f, -245.0f, -195.0f));
    AccentLight->SetLightColor(FLinearColor(0.42f, 0.76f, 1.0f));
    AccentLight->SetIntensity(0.0f);
    AccentLight->SetAttenuationRadius(1900.0f);
    AccentLight->SetSourceRadius(110.0f);
    AccentLight->SetCastShadows(true);

    // Deux sources courtes accompagnent uniquement la bille. Elles donnent
    // au chrome un reflet de studio lisible tout en laissant Lumen/HWRT
    // refléter réellement le couloir autour de ce point blanc principal.
    BallKeyLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("BallKeyLight"));
    BallKeyLight->SetupAttachment(SceneRoot);
    BallKeyLight->SetLightColor(FLinearColor(0.86f, 0.94f, 1.0f));
    BallKeyLight->SetIntensity(0.0f);
    BallKeyLight->SetAttenuationRadius(860.0f);
    BallKeyLight->SetSourceRadius(72.0f);
    BallKeyLight->SetSoftSourceRadius(118.0f);
    BallKeyLight->SetCastShadows(false);

    BallRimLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("BallRimLight"));
    BallRimLight->SetupAttachment(SceneRoot);
    BallRimLight->SetLightColor(FLinearColor(0.12f, 0.78f, 1.0f));
    BallRimLight->SetIntensity(0.0f);
    BallRimLight->SetAttenuationRadius(720.0f);
    BallRimLight->SetSourceRadius(48.0f);
    BallRimLight->SetSoftSourceRadius(92.0f);
    BallRimLight->SetCastShadows(false);

    // Troisième reflet de studio, plus large et légèrement chaud. Il évite
    // qu'une bille métallique devienne noire sur mobile quand les sondes de
    // réflexion sont moins riches que Lumen/HWRT.
    BallFillLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("BallFillLight"));
    BallFillLight->SetupAttachment(SceneRoot);
    BallFillLight->SetLightColor(FLinearColor(1.0f, 0.42f, 0.72f));
    BallFillLight->SetIntensity(0.0f);
    BallFillLight->SetAttenuationRadius(680.0f);
    BallFillLight->SetSourceRadius(104.0f);
    BallFillLight->SetSoftSourceRadius(168.0f);
    BallFillLight->SetCastShadows(false);

    // Eclair bref au point de contact : vend l'impact sur le decor PBR sans
    // ajouter de lumiere permanente autour de la boule.
    ImpactLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("ImpactLight"));
    ImpactLight->SetupAttachment(SceneRoot);
    ImpactLight->SetLightColor(FLinearColor(0.85f, 0.92f, 1.0f));
    ImpactLight->SetIntensity(0.0f);
    ImpactLight->SetAttenuationRadius(1500.0f);
    ImpactLight->SetSourceRadius(64.0f);
    ImpactLight->SetSoftSourceRadius(120.0f);
    ImpactLight->SetCastShadows(false);

    // Vague 3 : cinq boules chrome supplementaires (bonus Multi) et le cadre
    // de la raquette jumelle (bonus Twin), caches par defaut.
    ExtraBallMeshes.Reserve(5);
    for (int32 Extra = 0; Extra < 5; ++Extra)
    {
        UStaticMeshComponent* Mesh = CreateDefaultSubobject<UStaticMeshComponent>(
            *FString::Printf(TEXT("ExtraBall_%d"), Extra));
        Mesh->SetupAttachment(SceneRoot);
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Mesh->SetCastShadow(false);
        Mesh->SetVisibility(false);
        ExtraBallMeshes.Add(Mesh);
    }
    TwinPieces.Reserve(4);
    for (int32 Piece = 0; Piece < 4; ++Piece)
    {
        UStaticMeshComponent* Mesh = CreateDefaultSubobject<UStaticMeshComponent>(
            *FString::Printf(TEXT("TwinPiece_%d"), Piece));
        Mesh->SetupAttachment(SceneRoot);
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Mesh->SetCastShadow(false);
        Mesh->SetVisibility(false);
        TwinPieces.Add(Mesh);
    }

    // Lueur du cadre raquette : le neon eclaire REELLEMENT les parois
    // proches, et pulse doucement a chaque renvoi (jamais de shake).
    PaddleGlowLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("PaddleGlowLight"));
    PaddleGlowLight->SetupAttachment(SceneRoot);
    PaddleGlowLight->SetIntensity(0.0f);
    PaddleGlowLight->SetAttenuationRadius(640.0f);
    PaddleGlowLight->SetSourceRadius(150.0f);
    PaddleGlowLight->SetSoftSourceRadius(240.0f);
    PaddleGlowLight->SetCastShadows(false);

    static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereFinder(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> BallArtFinder(
        TEXT("/Game/Ricochey/Art/Production/SM_RicocheyBall.SM_RicocheyBall"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> PaddleBeamArtFinder(
        TEXT("/Game/Ricochey/Art/Production/SM_RicocheyPaddleBeam.SM_RicocheyPaddleBeam"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> PickupArtFinder(
        TEXT("/Game/Ricochey/Art/Production/SM_RicocheyPickup.SM_RicocheyPickup"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderArtFinder(
        TEXT("/Game/Ricochey/Art/Production/SM_RicocheyCylinder.SM_RicocheyCylinder"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> ConeArtFinder(
        TEXT("/Game/Ricochey/Art/Production/SM_RicocheyCone.SM_RicocheyCone"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> PyramidArtFinder(
        TEXT("/Game/Ricochey/Art/Production/SM_RicocheyPyramid.SM_RicocheyPyramid"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> MagnetBodyArtFinder(
        TEXT("/Game/Ricochey/Art/Production/SM_RicocheyMagnetBody.SM_RicocheyMagnetBody"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> MagnetTipsArtFinder(
        TEXT("/Game/Ricochey/Art/Production/SM_RicocheyMagnetTips.SM_RicocheyMagnetTips"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> PickupLifeArtFinder(
        TEXT("/Game/Ricochey/Art/Production/SM_RicocheyPickupLife.SM_RicocheyPickupLife"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> PickupShieldArtFinder(
        TEXT("/Game/Ricochey/Art/Production/SM_RicocheyPickupShield.SM_RicocheyPickupShield"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> PickupX2ArtFinder(
        TEXT("/Game/Ricochey/Art/Production/SM_RicocheyPickupX2.SM_RicocheyPickupX2"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> PickupGenericArtFinder(
        TEXT("/Game/Ricochey/Art/Production/SM_RicocheyPickupGeneric.SM_RicocheyPickupGeneric"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> BumperArtFinder(
        TEXT("/Game/Ricochey/Art/Production/SM_RicocheyBumper.SM_RicocheyBumper"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> BrickArtFinder(
        TEXT("/Game/Ricochey/Art/Production/SM_RicocheyBrick.SM_RicocheyBrick"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> FinishArtFinder(
        TEXT("/Game/Ricochey/Art/Production/SM_RicocheyFinish.SM_RicocheyFinish"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> ProjectNeonFinder(
        TEXT("/Game/Materials/M_RicocheyNeon.M_RicocheyNeon"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> ProjectBallFinder(
        TEXT("/Game/Materials/M_RicocheyBall.M_RicocheyBall"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> FallbackNeonFinder(
        TEXT("/Engine/EngineMaterials/EmissiveMeshMaterial.EmissiveMeshMaterial"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> ProjectShellFinder(
        TEXT("/Game/Materials/M_RicocheyShell.M_RicocheyShell"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> ProjectSurfaceFinder(
        TEXT("/Game/Materials/M_RicocheySurface.M_RicocheySurface"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> ProjectPaddleFinder(
        TEXT("/Game/Materials/M_RicocheyPaddle.M_RicocheyPaddle"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> ProjectGlassFinder(
        TEXT("/Game/Materials/M_RicocheyGlass.M_RicocheyGlass"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> FallbackShellFinder(
        TEXT("/Engine/EngineMaterials/DefaultMaterial.DefaultMaterial"));
    CubeMesh = CubeFinder.Object;
    SphereMesh = SphereFinder.Object;
    BallArtMesh = BallArtFinder.Succeeded() ? BallArtFinder.Object : SphereMesh;
    PaddleBeamArtMesh = PaddleBeamArtFinder.Succeeded() ? PaddleBeamArtFinder.Object : CubeMesh;
    PickupArtMesh = PickupArtFinder.Succeeded() ? PickupArtFinder.Object : SphereMesh;
    CylinderArtMesh = CylinderArtFinder.Succeeded() ? CylinderArtFinder.Object : CubeMesh;
    ConeArtMesh = ConeArtFinder.Succeeded() ? ConeArtFinder.Object : CubeMesh;
    PyramidArtMesh = PyramidArtFinder.Succeeded() ? PyramidArtFinder.Object : CubeMesh;
    MagnetBodyArtMesh = MagnetBodyArtFinder.Succeeded() ? MagnetBodyArtFinder.Object : CubeMesh;
    MagnetTipsArtMesh = MagnetTipsArtFinder.Succeeded() ? MagnetTipsArtFinder.Object : CubeMesh;
    PickupLifeArtMesh = PickupLifeArtFinder.Succeeded() ? PickupLifeArtFinder.Object : PickupArtMesh;
    PickupShieldArtMesh = PickupShieldArtFinder.Succeeded() ? PickupShieldArtFinder.Object : PickupArtMesh;
    PickupX2ArtMesh = PickupX2ArtFinder.Succeeded() ? PickupX2ArtFinder.Object : PickupArtMesh;
    PickupGenericArtMesh = PickupGenericArtFinder.Succeeded() ? PickupGenericArtFinder.Object : PickupArtMesh;
    BumperArtMesh = BumperArtFinder.Succeeded() ? BumperArtFinder.Object : CylinderArtMesh;
    BrickArtMesh = BrickArtFinder.Succeeded() ? BrickArtFinder.Object : CubeMesh;
    FinishArtMesh = FinishArtFinder.Succeeded() ? FinishArtFinder.Object : nullptr;
    for (UStaticMeshComponent* Mesh : ExtraBallMeshes)
    {
        Mesh->SetStaticMesh(BallArtMesh);
    }
    for (UStaticMeshComponent* Mesh : TwinPieces)
    {
        Mesh->SetStaticMesh(PaddleBeamArtMesh);
    }
    EmissiveMaterial = ProjectNeonFinder.Succeeded() ? ProjectNeonFinder.Object : FallbackNeonFinder.Object;
    ShellMaterial = ProjectShellFinder.Succeeded() ? ProjectShellFinder.Object : FallbackShellFinder.Object;
    BallMaterial = ProjectBallFinder.Succeeded() ? ProjectBallFinder.Object : ShellMaterial;
    SurfaceMaterial = ProjectSurfaceFinder.Succeeded() ? ProjectSurfaceFinder.Object : ShellMaterial;
    PaddleMaterial = ProjectPaddleFinder.Succeeded() ? ProjectPaddleFinder.Object : EmissiveMaterial;
    GlassMaterial = ProjectGlassFinder.Succeeded() ? ProjectGlassFinder.Object : nullptr;

    BallMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Ball"));
    BallMesh->SetupAttachment(SceneRoot);
    BallMesh->SetStaticMesh(BallArtMesh);
    BallMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    BallMesh->SetCastShadow(true);

    // Oracle Godot : une raquette carree fermee, quatre barres continues et
    // une vitre interieure. Les coins ouverts bicolores etaient une regression.
    PaddlePieces.Reserve(FRicocheyOriginalArtSpec::PaddleBorderPieceCount);
    PaddleMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PaddleTop"));
    PaddleMesh->SetupAttachment(SceneRoot);
    PaddleMesh->SetStaticMesh(PaddleBeamArtMesh);
    PaddleMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    PaddleMesh->SetCastShadow(false);
    PaddlePieces.Add(PaddleMesh);
    for (int32 Piece = 1; Piece < FRicocheyOriginalArtSpec::PaddleBorderPieceCount; ++Piece)
    {
        UStaticMeshComponent* Mesh = CreateDefaultSubobject<UStaticMeshComponent>(
            *FString::Printf(TEXT("Paddle_%d"), Piece));
        Mesh->SetupAttachment(SceneRoot);
        Mesh->SetStaticMesh(PaddleBeamArtMesh);
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Mesh->SetCastShadow(false);
        PaddlePieces.Add(Mesh);
    }

    PaddleGlass = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PaddleGlass"));
    PaddleGlass->SetupAttachment(SceneRoot);
    PaddleGlass->SetStaticMesh(CubeMesh);
    PaddleGlass->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    PaddleGlass->SetCastShadow(false);
    if (GlassMaterial != nullptr)
    {
        PaddleGlass->SetMaterial(0, GlassMaterial);
    }

    TunnelPieces.Reserve(RingCount * PiecesPerRing);
    for (int32 Ring = 0; Ring < RingCount; ++Ring)
    {
        for (int32 Piece = 0; Piece < PiecesPerRing; ++Piece)
        {
            UStaticMeshComponent* Mesh = CreateDefaultSubobject<UStaticMeshComponent>(
                *FString::Printf(TEXT("Tunnel_%02d_%d"), Ring, Piece));
            Mesh->SetupAttachment(SceneRoot);
            Mesh->SetStaticMesh(CubeMesh);
            Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Mesh->SetCastShadow(false);
            TunnelPieces.Add(Mesh);
        }
    }

    // Quatre aretes proches + quatre aretes lointaines : chaque troncon porte
    // le neon de la tranche ou il se trouve (theme par position).
    TunnelEdges.Reserve(8);
    for (int32 Edge = 0; Edge < 8; ++Edge)
    {
        UStaticMeshComponent* Mesh = CreateDefaultSubobject<UStaticMeshComponent>(
            *FString::Printf(TEXT("TunnelEdge_%d"), Edge));
        Mesh->SetupAttachment(SceneRoot);
        Mesh->SetStaticMesh(CubeMesh);
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Mesh->SetCastShadow(false);
        TunnelEdges.Add(Mesh);
    }

    // Deux jeux de coque (3 panneaux chacun) : la tranche lointaine affiche la
    // famille PBR de SON stage, frontiere exacte au span, zero re-skin.
    TunnelShell.Reserve(6);
    for (int32 Panel = 0; Panel < 6; ++Panel)
    {
        UStaticMeshComponent* Mesh = CreateDefaultSubobject<UStaticMeshComponent>(
            *FString::Printf(TEXT("TunnelShell_%d"), Panel));
        Mesh->SetupAttachment(SceneRoot);
        Mesh->SetStaticMesh(CubeMesh);
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Mesh->SetCastShadow(true);
        TunnelShell.Add(Mesh);
    }

    FloorDarkTiles = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("FloorDarkTiles"));
    FloorDarkTiles->SetupAttachment(SceneRoot);
    FloorDarkTiles->SetStaticMesh(CubeMesh);
    FloorDarkTiles->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    FloorDarkTiles->SetCastShadow(false);

    FloorLightTiles = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("FloorLightTiles"));
    FloorLightTiles->SetupAttachment(SceneRoot);
    FloorLightTiles->SetStaticMesh(CubeMesh);
    FloorLightTiles->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    FloorLightTiles->SetCastShadow(false);

    FloorDarkTilesB = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("FloorDarkTilesB"));
    FloorDarkTilesB->SetupAttachment(SceneRoot);
    FloorDarkTilesB->SetStaticMesh(CubeMesh);
    FloorDarkTilesB->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    FloorDarkTilesB->SetCastShadow(false);

    FloorLightTilesB = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("FloorLightTilesB"));
    FloorLightTilesB->SetupAttachment(SceneRoot);
    FloorLightTilesB->SetStaticMesh(CubeMesh);
    FloorLightTilesB->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    FloorLightTilesB->SetCastShadow(false);

    auto CreateSynthwaveInstances = [this](const FName Name)
    {
        UInstancedStaticMeshComponent* Mesh = CreateDefaultSubobject<UInstancedStaticMeshComponent>(Name);
        Mesh->SetupAttachment(SceneRoot);
        Mesh->SetStaticMesh(CubeMesh);
        Mesh->SetMobility(EComponentMobility::Movable);
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Mesh->SetCastShadow(false);
        Mesh->SetCullDistances(6200, 9400);
        return Mesh;
    };
    SynthwavePrimaryBars = CreateSynthwaveInstances(TEXT("SynthwavePrimaryBars"));
    SynthwaveSecondaryBars = CreateSynthwaveInstances(TEXT("SynthwaveSecondaryBars"));
    SynthwaveAccentBars = CreateSynthwaveInstances(TEXT("SynthwaveAccentBars"));
    SynthwaveGridLines = CreateSynthwaveInstances(TEXT("SynthwaveGridLines"));
    SynthwaveStars = CreateSynthwaveInstances(TEXT("SynthwaveStars"));
    SynthwaveGridLines->SetCullDistances(8600, 10800);
    SynthwaveStars->SetCullDistances(7200, 9000);
    SparkInstances = CreateSynthwaveInstances(TEXT("ImpactSparks"));
    SparkInstances->SetCullDistances(0, 0);
    SpeedStreakInstances = CreateSynthwaveInstances(TEXT("SpeedStreaks"));
    SpeedStreakInstances->SetCullDistances(0, 0);

    // Vitre Shufflepuck 3D : le panneau de verre du joueur, les fissures en
    // segments instancies et les eclats de l'explosion finale.
    GlassPane = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("GlassPane3D"));
    GlassPane->SetupAttachment(SceneRoot);
    GlassPane->SetStaticMesh(CubeMesh);
    GlassPane->SetMobility(EComponentMobility::Movable);
    GlassPane->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    GlassPane->SetCastShadow(false);
    GlassCrackInstances = CreateSynthwaveInstances(TEXT("GlassCracks3D"));
    GlassCrackInstances->SetCullDistances(0, 0);
    GlassShardInstances = CreateSynthwaveInstances(TEXT("GlassShards3D"));
    GlassShardInstances->SetCullDistances(0, 0);

    // Reticule d'arrivee : 4 barres formant un carre de visee sur le plan de
    // la prochaine porte (position pilotee par tick, cache hors vol avant).
    AimReticleBars.Reserve(4);
    for (int32 BarIndex = 0; BarIndex < 4; ++BarIndex)
    {
        UStaticMeshComponent* Bar = CreateDefaultSubobject<UStaticMeshComponent>(
            *FString::Printf(TEXT("AimReticleBar_%d"), BarIndex));
        Bar->SetupAttachment(SceneRoot);
        Bar->SetStaticMesh(CubeMesh);
        Bar->SetMobility(EComponentMobility::Movable);
        Bar->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Bar->SetCastShadow(false);
        Bar->SetVisibility(false);
        AimReticleBars.Add(Bar);
    }

    SynthwaveSun = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SynthwaveSun"));
    SynthwaveSun->SetupAttachment(SceneRoot);
    SynthwaveSun->SetStaticMesh(SphereMesh);
    SynthwaveSun->SetMobility(EComponentMobility::Movable);
    SynthwaveSun->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    SynthwaveSun->SetCastShadow(false);

    SynthwaveSunBands.Reserve(5);
    for (int32 BandIndex = 0; BandIndex < 5; ++BandIndex)
    {
        UStaticMeshComponent* Band = CreateDefaultSubobject<UStaticMeshComponent>(
            *FString::Printf(TEXT("SynthwaveSunBand_%d"), BandIndex));
        Band->SetupAttachment(SceneRoot);
        Band->SetStaticMesh(CubeMesh);
        Band->SetMobility(EComponentMobility::Movable);
        Band->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Band->SetCastShadow(false);
        SynthwaveSunBands.Add(Band);
    }
}

void ARicocheyTunnelPawn::BeginPlay()
{
    Super::BeginPlay();
    if (!LevelPack.LoadDraftOrBundled())
    {
        UE_LOG(LogTemp, Error, TEXT("Ricochey: unable to load Episode 1"));
    }
    Simulation.Reset(TEXT("RICOCHEY-EPISODE-1"), ERicocheyRunMode::Episode1);
    Simulation.ResetStage(0, false);

    const bool bUltraEffects = FRicocheyPerformanceProfile::IsUltraHardware();
    bUltraVisuals = bUltraEffects;
    BallMesh->SetCastShadow(bUltraEffects);
    for (UStaticMeshComponent* Panel : TunnelShell)
    {
        Panel->SetCastShadow(bUltraEffects);
    }
    // Le rendu Godot final repose sur des lignes nettes et un bloom contenu.
    // Ultra conserve Lumen/ray tracing/PBR, mais ne doit pas transformer chaque
    // tube en aplat blanc ni ajouter une aberration chromatique absente de l'oracle.
    PostProcess->Settings.BloomIntensity = bUltraEffects ? 0.66f : 0.54f;
    PostProcess->Settings.BloomThreshold = bUltraEffects ? 0.86f : 0.96f;
    PostProcess->Settings.LensFlareIntensity = bUltraEffects ? 0.10f : 0.0f;
    PostProcess->Settings.SceneFringeIntensity = 0.0f;
    Camera->PostProcessSettings = PostProcess->Settings;
    Fog->SetVolumetricFog(bUltraEffects);
    Fog->SetVolumetricFogScatteringDistribution(0.72f);
    Fog->SetVolumetricFogExtinctionScale(bUltraEffects ? 0.10f : 0.04f);
    Fog->SetVolumetricFogDistance(7600.0f);
    Fog->SetVolumetricFogStartDistance(80.0f);
    Fog->SetVolumetricFogNearFadeInDistance(260.0f);
    // REVERT 03/08 : j'avais releve ces intensites a 5200/2400/2600 pour
    // combattre le rendu « sombre ». Deux erreurs :
    //  1. DEUX AUTRES chemins (RebuildStageVisuals, ApplyVisualState) les
    //     remettaient a 1800/620/720 -> l'eclairage devenait INCOHERENT selon
    //     le code emprunte, ce qui est pire que trop sombre ;
    //  2. le pipeline documente (import_surface_textures.py) conclut que le
    //     rendu pale vient d'une SUREXPOSITION accumulee, pas d'un manque de
    //     lumiere : en rajouter aggravait le delavage.
    // On revient donc aux valeurs d'origine, identiques partout.
    CyanLight->SetIntensity(bUltraEffects ? 1800.0f : 520.0f);
    CyanLight->SetVolumetricScatteringIntensity(bUltraEffects ? 0.12f : 0.0f);
    CyanLight->SetCastShadows(bUltraEffects);
    MagentaLight->SetIntensity(bUltraEffects ? 620.0f : 210.0f);
    MagentaLight->SetVolumetricScatteringIntensity(bUltraEffects ? 0.05f : 0.0f);
    MagentaLight->SetCastShadows(bUltraEffects);
    AccentLight->SetIntensity(bUltraEffects ? 720.0f : 240.0f);
    AccentLight->SetVolumetricScatteringIntensity(bUltraEffects ? 0.05f : 0.0f);
    AccentLight->SetCastShadows(bUltraEffects);
    BallKeyLight->SetIntensity(bUltraEffects ? 2700.0f : 1050.0f);
    BallRimLight->SetIntensity(bUltraEffects ? 1550.0f : 600.0f);
    BallFillLight->SetIntensity(bUltraEffects ? 950.0f : 380.0f);

    InitializeImpactAudioPool();
    InitializeBallReflection();

    // Godot oracle: a smooth opaque chrome sphere; no geometric rings, lamp,
    // halo or ghost trail. La cubemap locale donne maintenant un environnement
    // reel a refleter sur iOS au lieu de dependre de Lumen/HWRT.
    const FLinearColor BallColor(0.96f, 0.97f, 1.0f);
    if (BallMaterial != nullptr)
    {
        UMaterialInstanceDynamic* Dynamic = UMaterialInstanceDynamic::Create(BallMaterial, this);
        BallMesh->SetMaterial(0, Dynamic);
        Dynamic->SetVectorParameterValue(TEXT("Color"), BallColor);
        Dynamic->SetScalarParameterValue(TEXT("Metallic"), 1.0f);
        Dynamic->SetScalarParameterValue(TEXT("Roughness"), 0.006f);
        Dynamic->SetScalarParameterValue(TEXT("Specular"), 1.0f);
        Dynamic->SetScalarParameterValue(TEXT("AmbientEmission"), 0.0f);
        Dynamic->SetScalarParameterValue(TEXT("EdgeLift"), 0.004f);
        Dynamic->SetScalarParameterValue(TEXT("MirrorStrength"), 0.76f);
        if (BallReflectionTarget != nullptr)
        {
            Dynamic->SetTextureParameterValue(TEXT("MirrorCube"), BallReflectionTarget);
        }
    }

    const FSynthwavePalette PlayerPalette = ApplyColorAssist(
        SynthwavePaletteForMode(CurrentMode, CurrentStageIndex), bColorAssist);
    for (UStaticMeshComponent* Piece : PaddlePieces)
    {
        if (PaddleMaterial != nullptr)
        {
            UMaterialInstanceDynamic* Dynamic = UMaterialInstanceDynamic::Create(PaddleMaterial, this);
            Piece->SetMaterial(0, Dynamic);
            Dynamic->SetVectorParameterValue(TEXT("Color"), PlayerPalette.Primary);
            Dynamic->SetScalarParameterValue(TEXT("EmissiveStrength"), 2.2f);
            Dynamic->SetScalarParameterValue(TEXT("Roughness"), 0.055f);
            Dynamic->SetScalarParameterValue(TEXT("Metallic"), 0.72f);
            Dynamic->SetScalarParameterValue(TEXT("Specular"), 1.0f);
        }
    }
    if (PaddleGlass != nullptr && GlassMaterial != nullptr)
    {
        UMaterialInstanceDynamic* Glass = UMaterialInstanceDynamic::Create(GlassMaterial, this);
        PaddleGlass->SetMaterial(0, Glass);
        Glass->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.55f, 0.72f, 0.95f));
        Glass->SetScalarParameterValue(TEXT("Opacity"), FRicocheyOriginalArtSpec::PaddleGlassOpacity);
    }
    // Balles Multi : le meme chrome que la primaire. Twin : cadre ORANGE de
    // l'oracle (accessibility.gd:53) pour la distinguer au premier regard.
    for (UStaticMeshComponent* ExtraMesh : ExtraBallMeshes)
    {
        if (BallMaterial != nullptr)
        {
            UMaterialInstanceDynamic* Dynamic = UMaterialInstanceDynamic::Create(BallMaterial, this);
            ExtraMesh->SetMaterial(0, Dynamic);
            Dynamic->SetVectorParameterValue(TEXT("Color"), BallColor);
            Dynamic->SetScalarParameterValue(TEXT("Metallic"), 1.0f);
            Dynamic->SetScalarParameterValue(TEXT("Roughness"), 0.006f);
            Dynamic->SetScalarParameterValue(TEXT("Specular"), 1.0f);
            Dynamic->SetScalarParameterValue(TEXT("AmbientEmission"), 0.0f);
            Dynamic->SetScalarParameterValue(TEXT("EdgeLift"), 0.004f);
            Dynamic->SetScalarParameterValue(TEXT("MirrorStrength"), 0.76f);
            if (BallReflectionTarget != nullptr)
            {
                Dynamic->SetTextureParameterValue(TEXT("MirrorCube"), BallReflectionTarget);
            }
        }
    }
    for (UStaticMeshComponent* TwinPiece : TwinPieces)
    {
        if (PaddleMaterial != nullptr)
        {
            UMaterialInstanceDynamic* Dynamic = UMaterialInstanceDynamic::Create(PaddleMaterial, this);
            TwinPiece->SetMaterial(0, Dynamic);
            Dynamic->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.0f, 0.72f, 0.35f));
            Dynamic->SetScalarParameterValue(TEXT("EmissiveStrength"), 2.2f);
            Dynamic->SetScalarParameterValue(TEXT("Roughness"), 0.055f);
            Dynamic->SetScalarParameterValue(TEXT("Metallic"), 0.72f);
            Dynamic->SetScalarParameterValue(TEXT("Specular"), 1.0f);
        }
    }

    // Pool d'etincelles : instances pre-creees, cachees par echelle nulle.
    constexpr int32 MaxSparks = 96;
    SparkPositions.Init(FVector::ZeroVector, MaxSparks);
    SparkVelocities.Init(FVector::ZeroVector, MaxSparks);
    SparkLives.Init(0.0f, MaxSparks);
    SparkMaxLives.Init(1.0f, MaxSparks);
    SparkSizes.Init(6.0f, MaxSparks);
    SparkColors.Init(FLinearColor::White, MaxSparks);
    ConfigureMesh(SparkInstances, FLinearColor::White, true);
    for (int32 Index = 0; Index < MaxSparks; ++Index)
    {
        SparkInstances->AddInstance(FTransform(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector));
    }

    // Vitre 3D : pools pre-crees caches par echelle nulle. Le verre partage
    // le materiau translucide de la vitre de raquette (opacites distinctes).
    // Revue artistique Codex 16/07 : 320 segments (verre trempe dense) et
    // 96 eclats (12 gros lisibles + pluie d'echardes).
    constexpr int32 MaxCrackSegments = 320;
    constexpr int32 MaxGlassShards = 96;
    // MATIERE VERRE (03/08) : c'etait un blanc emissif a 1.6, d'ou des
    // « griffures blanches » posees sur l'image plutot que du verre fendu.
    // Un eclat reel diffracte : teinte cyan tres froide, intensite CONTENUE,
    // pour qu'il accroche la lumiere sans bruler le pixel.
    ConfigureMesh(GlassCrackInstances, FLinearColor(0.46f, 0.72f, 0.92f) * 0.55f, true);
    for (int32 Index = 0; Index < MaxCrackSegments; ++Index)
    {
        GlassCrackInstances->AddInstance(FTransform(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector));
    }
    GlassShardPositions.Init(FVector::ZeroVector, MaxGlassShards);
    GlassShardVelocities.Init(FVector::ZeroVector, MaxGlassShards);
    GlassShardAxes.Init(FVector::YAxisVector, MaxGlassShards);
    GlassShardAngles.Init(0.0f, MaxGlassShards);
    GlassShardRates.Init(0.0f, MaxGlassShards);
    GlassShardSizes.Init(FVector2D::ZeroVector, MaxGlassShards);
    // Eclats EMISSIFS (verifie en captures : le materiau verre translucide
    // rendait les eclats sombres/invisibles sur les themes fonces).
    ConfigureMesh(GlassShardInstances, FLinearColor(0.62f, 0.78f, 0.98f), true);
    // Reticule d'arrivee : emissif discret, couleur pilotee par tick (theme
    // au passage predit, ambre quand le renvoi actuel bonkera).
    for (UStaticMeshComponent* Bar : AimReticleBars)
    {
        ConfigureMesh(Bar, FLinearColor(0.20f, 0.90f, 0.75f), true);
    }
    if (GlassMaterial != nullptr)
    {
        UMaterialInstanceDynamic* PaneGlass = UMaterialInstanceDynamic::Create(GlassMaterial, this);
        GlassPane->SetMaterial(0, PaneGlass);
        PaneGlass->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.55f, 0.72f, 0.95f));
        PaneGlass->SetScalarParameterValue(TEXT("Opacity"), 0.032f);
    }
    for (int32 Index = 0; Index < MaxGlassShards; ++Index)
    {
        GlassShardInstances->AddInstance(FTransform(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector));
    }

    // Stries de vitesse du boost, le long des quatre parois seulement : la
    // boule reste nue (aucun ghost trail), c'est le couloir qui file.
    constexpr int32 StreakCount = 26;
    StreakLayout.Reset(StreakCount);
    uint32 StreakSeed = 0x51D3C4B7u;
    for (int32 Index = 0; Index < StreakCount; ++Index)
    {
        StreakSeed ^= StreakSeed << 13;
        StreakSeed ^= StreakSeed >> 17;
        StreakSeed ^= StreakSeed << 5;
        const float Side = static_cast<float>(Index % 4);
        const float Along = static_cast<float>((StreakSeed >> 8) & 0xffffu) / 65535.0f;
        StreakSeed ^= StreakSeed << 13;
        StreakSeed ^= StreakSeed >> 17;
        StreakSeed ^= StreakSeed << 5;
        const float Offset = static_cast<float>((StreakSeed >> 8) & 0xffffu) / 65535.0f * 2.0f - 1.0f;
        StreakLayout.Add(FVector4(Side, Along, Offset, 0.65f + 0.7f * FMath::Frac(Along * 7.31f)));
        SpeedStreakInstances->AddInstance(FTransform(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector));
    }
    ConfigureMesh(SpeedStreakInstances, FLinearColor::White, true);

    // Musique synthwave generative : une file de mesures PCM alimentee dans
    // Tick, jamais couplee a la simulation.
    MusicWave = NewObject<USoundWaveProcedural>(this);
    MusicWave->SetSampleRate(48000);
    MusicWave->NumChannels = 2;
    MusicWave->bLooping = false;
    MusicWave->Duration = INDEFINITELY_LOOPING_DURATION;
    MusicComponent = NewObject<UAudioComponent>(this);
    MusicComponent->bAutoActivate = false;
    MusicComponent->bAutoDestroy = false;
    MusicComponent->bAllowSpatialization = false;
    MusicComponent->bIsUISound = true;
    MusicComponent->SetupAttachment(SceneRoot);
    AddInstanceComponent(MusicComponent);
    MusicComponent->RegisterComponent();
    MusicComponent->SetSound(MusicWave);
    MusicComponent->SetVolumeMultiplier(0.58f);

    // Profil adaptatif re-applique a CHAQUE redimensionnement du viewport :
    // le passage en plein ecran natif change la resolution de sortie, et le
    // TSR/brouillard doivent etre recalcules AVANT le rendu suivant, sinon
    // l'allocation transitoire Vulkan explose (> 4 Gio, crash reproduit).
    FViewport::ViewportResizedEvent.AddUObject(this, &ARicocheyTunnelPawn::HandleViewportResized);

    RebuildStageVisuals();
    ApplyVisualState(0.0f);
}

void ARicocheyTunnelPawn::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    FViewport::ViewportResizedEvent.RemoveAll(this);
    StopImpactAudioPool();
    if (MusicComponent != nullptr)
    {
        MusicComponent->Stop();
    }
    if (MusicWave != nullptr)
    {
        MusicWave->ResetAudio();
    }
    Super::EndPlay(EndPlayReason);
}

void ARicocheyTunnelPawn::HandleViewportResized(FViewport* Viewport, uint32 /*Unused*/)
{
    if (Viewport == nullptr || GEngine == nullptr || GEngine->GameViewport == nullptr
        || Viewport != GEngine->GameViewport->Viewport)
    {
        return;
    }
    const FIntPoint Pixels = Viewport->GetSizeXY();
    if (Pixels.X <= 0 || Pixels.Y <= 0 || Pixels == LastViewportPixels)
    {
        return;
    }
    LastViewportPixels = Pixels;
    if (bHighQualityRequested)
    {
        FRicocheyPerformanceProfile::ApplyHighProfile();
    }
    else
    {
        FRicocheyPerformanceProfile::ApplyFluidProfile();
    }
    UE_LOG(LogTemp, Display, TEXT("Ricochey: profil re-applique pour %dx%d"), Pixels.X, Pixels.Y);
}

void ARicocheyTunnelPawn::ConfigureMesh(
    UMeshComponent* Component,
    const FLinearColor& Color,
    const bool bEmissive)
{
    if (Component == nullptr)
    {
        return;
    }
    UMaterialInterface* BaseMaterial = bEmissive && EmissiveMaterial != nullptr
        ? EmissiveMaterial.Get()
        : ShellMaterial != nullptr ? ShellMaterial.Get() : Component->GetMaterial(0);
    if (BaseMaterial == nullptr)
    {
        return;
    }
    UMaterialInstanceDynamic* Dynamic = Cast<UMaterialInstanceDynamic>(Component->GetMaterial(0));
    if (Dynamic == nullptr)
    {
        Dynamic = UMaterialInstanceDynamic::Create(BaseMaterial, this);
        Component->SetMaterial(0, Dynamic);
    }
    const bool bProjectNeon = bEmissive && EmissiveMaterial != nullptr
        && EmissiveMaterial->GetPathName().Contains(TEXT("M_RicocheyNeon"));
    Dynamic->SetVectorParameterValue(TEXT("Color"), bEmissive && !bProjectNeon ? Color * 12.0f : Color);
    Dynamic->SetScalarParameterValue(TEXT("EmissiveStrength"), bEmissive ? 0.92f : 0.0f);
    Dynamic->SetScalarParameterValue(TEXT("AmbientEmission"), bEmissive ? 0.10f : 1.0f);
    Dynamic->SetScalarParameterValue(TEXT("Roughness"), bEmissive ? 0.24f : 0.52f);
    Dynamic->SetScalarParameterValue(TEXT("Metallic"), bEmissive ? 0.18f : 0.22f);
}

void ARicocheyTunnelPawn::ApplySurfaceMaterial(
    UMeshComponent* Component,
    const FName SurfaceToken,
    const FLinearColor& Tint,
    const FVector2D& UVScale)
{
    if (Component == nullptr)
    {
        return;
    }
    const FRicocheySurfacePreset& Preset = FRicocheySurfaceCatalog::Resolve(SurfaceToken.ToString());

    UMaterialInterface* BaseMaterial = SurfaceMaterial != nullptr ? SurfaceMaterial.Get() : ShellMaterial.Get();
    UMaterialInstanceDynamic* Dynamic = BaseMaterial != nullptr
        ? UMaterialInstanceDynamic::Create(BaseMaterial, this)
        : nullptr;
    if (Dynamic == nullptr)
    {
        ConfigureMesh(Component, Preset.BaseTint * 0.08f, false);
        return;
    }
    Component->SetMaterial(0, Dynamic);

    if (SurfaceMaterial != nullptr && BaseMaterial == SurfaceMaterial
        && SurfaceMaterial->GetPathName().Contains(TEXT("M_RicocheySurface")))
    {
        if (UTexture2D* BaseColor = LoadObject<UTexture2D>(
            nullptr,
            *FRicocheySurfaceCatalog::TextureObjectPath(Preset.Token, TEXT("BC"))))
        {
            Dynamic->SetTextureParameterValue(TEXT("BaseColorMap"), BaseColor);
        }
        if (UTexture2D* Normal = LoadObject<UTexture2D>(
            nullptr,
            *FRicocheySurfaceCatalog::TextureObjectPath(Preset.Token, TEXT("N"))))
        {
            Dynamic->SetTextureParameterValue(TEXT("NormalMap"), Normal);
        }
        if (UTexture2D* Orm = LoadObject<UTexture2D>(
            nullptr,
            *FRicocheySurfaceCatalog::TextureObjectPath(Preset.Token, TEXT("ORME"))))
        {
            Dynamic->SetTextureParameterValue(TEXT("OrmeMap"), Orm);
        }
        Dynamic->SetVectorParameterValue(TEXT("Tint"), Tint);
        Dynamic->SetVectorParameterValue(
            TEXT("UVScale"),
            FLinearColor(
                FMath::Max(0.01f, UVScale.X),
                FMath::Max(0.01f, UVScale.Y),
                0.0f,
                0.0f));
        Dynamic->SetScalarParameterValue(TEXT("PatternScale"), Preset.PatternScale);
        // Les metaux doivent RESTER sous le seuil de tracage de Lumen pour
        // recevoir de vrais rayons de reflexion : on resserre leur rugosite
        // (les familles non metalliques gardent la leur, un mur de bois ne
        // doit pas devenir un miroir).
        const float RoughMetalWeight = FMath::SmoothStep(0.80f, 1.00f, Preset.MetallicScale);
        Dynamic->SetScalarParameterValue(
            TEXT("RoughnessScale"),
            FMath::Lerp(Preset.RoughnessScale, Preset.RoughnessScale * 0.42f, RoughMetalWeight));
        Dynamic->SetScalarParameterValue(TEXT("MetallicScale"), Preset.MetallicScale);
        Dynamic->SetScalarParameterValue(
            TEXT("EmissiveStrength"),
            bUltraVisuals ? Preset.EmissiveStrength : FMath::Min(0.85f, Preset.EmissiveStrength));
        // Metallic faces can otherwise become almost black when every neon
        // light is behind the slab. This restrained base emission preserves
        // the PBR pattern while direct and ray-traced highlights stay dominant.
        // Le renderer Godot de reference est essentiellement unshaded. Une
        // contribution ambiante franche remet donc les murs dans la bonne
        // valeur bleue, tout en conservant normales, rugosite et reflets PBR.
        const bool bReferenceWorld = bRunActive || bEditorActive;
        // CORRECTIF 03/08 : cette emission ambiante etait le pansement pose sur
        // l'ABSENCE de SkyLight. Elle re-emet ~100 % de la BaseColor en lumiere
        // PLATE (sans normale ni speculaire) : c'est exactement ce qui donnait
        // l'aspect « dalle laiteuse » et noyait le reflet. Maintenant qu'une
        // vraie ambiante existe, on la coupe fortement sur les metaux.
        const float EmissiveMetalWeight = FMath::SmoothStep(0.80f, 1.00f, Preset.MetallicScale);
        Dynamic->SetScalarParameterValue(
            TEXT("AmbientEmission"),
            bReferenceWorld
                ? FMath::Lerp(
                      bUltraVisuals ? 1.04f : 0.92f,
                      bUltraVisuals ? 0.34f : 0.28f,
                      EmissiveMetalWeight)
                : (bUltraVisuals ? 0.18f : 0.09f));
    }
    else
    {
        Dynamic->SetVectorParameterValue(TEXT("Color"), Preset.BaseTint * Tint * 0.08f);
        Dynamic->SetScalarParameterValue(TEXT("Roughness"), FMath::Clamp(Preset.RoughnessScale * 0.32f, 0.04f, 1.0f));
        Dynamic->SetScalarParameterValue(TEXT("Metallic"), FMath::Clamp(Preset.MetallicScale, 0.0f, 1.0f));
        const bool bReferenceWorld = bRunActive || bEditorActive;
        Dynamic->SetScalarParameterValue(
            TEXT("AmbientEmission"),
            bReferenceWorld ? (bUltraVisuals ? 1.04f : 0.92f) : (bUltraVisuals ? 0.18f : 0.09f));
    }
}

FName ARicocheyTunnelPawn::ApplyGateSurfaceMaterial(
    UMeshComponent* Component,
    const FRicocheyCorridorSection& Section,
    FLinearColor& OutTint)
{
    // Une seule famille STRUCTURELLE par stage : la dalle prend le materiau de
    // la tranche a laquelle sa position z appartient, jamais un habillage
    // individuel de porte.
    OutTint = Section.SurfaceTint;
    ApplySurfaceMaterial(Component, Section.SurfaceToken, OutTint);
    return Section.SurfaceToken;
}

float ARicocheyTunnelPawn::GateOpenAreaRatio(const FRicocheyGateData& Gate) const
{
    const FVector2D WorldHalf = CurrentWorldHalfExtents();
    const float WallArea = FMath::Max(1.0f, WorldHalf.X * 2.0f * WorldHalf.Y * 2.0f);
    float OpenArea = 0.0f;
    for (const FRicocheyHoleData& Hole : Gate.Holes)
    {
        const float RectangleArea = FMath::Max(0.0f, Hole.Width * Hole.Height);
        if (Hole.Shape.Equals(TEXT("round"), ESearchCase::IgnoreCase)
            || Hole.Shape.Equals(TEXT("circle"), ESearchCase::IgnoreCase)
            || Hole.Shape.Equals(TEXT("ellipse"), ESearchCase::IgnoreCase))
        {
            OpenArea += RectangleArea * PI * 0.25f;
        }
        else if (Hole.Shape.Equals(TEXT("triangle"), ESearchCase::IgnoreCase)
            || Hole.Shape.Equals(TEXT("losange"), ESearchCase::IgnoreCase)
            || Hole.Shape.Equals(TEXT("diamond"), ESearchCase::IgnoreCase))
        {
            OpenArea += RectangleArea * 0.50f;
        }
        else
        {
            OpenArea += RectangleArea;
        }
    }
    return FMath::Clamp(OpenArea / WallArea, 0.0f, 0.92f);
}

float ARicocheyTunnelPawn::AcousticChamberDepth() const
{
    if (!LevelPack.IsValidIndex(CurrentStageIndex))
    {
        return 3400.0f;
    }
    const FRicocheyStageData& Stage = LevelPack.Stage(CurrentStageIndex);
    const double AbsoluteDepth = Simulation.GetState().Travel + Simulation.GetState().BallDepth;
    float Behind = static_cast<float>(FMath::Max(0.0, AbsoluteDepth));
    float Ahead = static_cast<float>(FMath::Max(0.0, static_cast<double>(Stage.Span) - AbsoluteDepth));
    for (const FRicocheyGateData& Gate : Stage.Gates)
    {
        if (Gate.Z <= AbsoluteDepth)
        {
            Behind = FMath::Min(Behind, static_cast<float>(AbsoluteDepth - Gate.Z));
        }
        else
        {
            Ahead = FMath::Min(Ahead, static_cast<float>(Gate.Z - AbsoluteDepth));
        }
    }
    return FMath::Clamp(Behind + Ahead, 600.0f, 12000.0f);
}

void ARicocheyTunnelPawn::InitializeImpactAudioPool()
{
    if (!ImpactAudioComponents.IsEmpty())
    {
        return;
    }
    ImpactAudioComponents.Reserve(ImpactAudioVoiceCount);
    ImpactAudioWaves.Reserve(ImpactAudioVoiceCount);
    for (int32 VoiceIndex = 0; VoiceIndex < ImpactAudioVoiceCount; ++VoiceIndex)
    {
        USoundWaveProcedural* Wave = NewObject<USoundWaveProcedural>(this);
        Wave->SetSampleRate(22050);
        Wave->NumChannels = 1;
        Wave->Duration = 1.5f;
        Wave->bLooping = false;

        UAudioComponent* Audio = NewObject<UAudioComponent>(this);
        Audio->bAutoActivate = false;
        Audio->bAutoDestroy = false;
        Audio->bStopWhenOwnerDestroyed = true;
        // L'echo et la matiere sont deja rendus dans le PCM. Une seconde
        // attenuation 3D rendait les petits rebonds quasi muets quand la bille
        // s'eloignait de la camera, surtout sur le mixer iOS.
        Audio->bAllowSpatialization = false;
        Audio->bIsUISound = true;
        Audio->SetupAttachment(SceneRoot);
        AddInstanceComponent(Audio);
        Audio->RegisterComponent();
        Audio->SetSound(Wave);
        // MARGE DE MIX (correctif 18/07) : 12 voix a 1.0 se sommaient sans
        // aucune reserve. Des que les impacts se densifient (vitesse, stages
        // avances), deux ou trois cretes simultanees saturaient le submix —
        // exactement le « ca sature au bout d'un moment ». 0,62 laisse de quoi
        // empiler ~1,6 impact plein sans ecreter ; le limiteur doux de
        // RicocheyImpactAudio garde la frappe percutante malgre la reserve.
        Audio->SetVolumeMultiplier(0.62f);

        ImpactAudioWaves.Add(Wave);
        ImpactAudioComponents.Add(Audio);
    }
}

void ARicocheyTunnelPawn::StopImpactAudioPool()
{
    for (int32 VoiceIndex = 0; VoiceIndex < ImpactAudioComponents.Num(); ++VoiceIndex)
    {
        if (UAudioComponent* Audio = ImpactAudioComponents[VoiceIndex])
        {
            Audio->Stop();
        }
        if (ImpactAudioWaves.IsValidIndex(VoiceIndex) && ImpactAudioWaves[VoiceIndex] != nullptr)
        {
            ImpactAudioWaves[VoiceIndex]->ResetAudio();
        }
    }
    NextImpactAudioVoice = 0;
}

void ARicocheyTunnelPawn::PlaySurfaceImpact(
    const ERicocheyImpactSound Sound,
    const FName SurfaceToken,
    const float Strength,
    const FRicocheyGateData* Gate)
{
    if (!bAudioEnabled || GetWorld() == nullptr)
    {
        return;
    }
    const FRicocheySurfacePreset& Surface = FRicocheySurfaceCatalog::Resolve(SurfaceToken.ToString());
    const float OpenRatio = Gate != nullptr ? GateOpenAreaRatio(*Gate) : 0.18f;
    const FRicocheyAcousticSpace Space = FRicocheyImpactAudio::ComputeAcousticSpace(
        Surface,
        CurrentWorldHalfExtents(),
        AcousticChamberDepth(),
        OpenRatio,
        bUltraVisuals);
    const uint32 Seed = HashCombineFast(
        GetTypeHash(Surface.Token),
        static_cast<uint32>(Simulation.GetState().Tick));
    const FRicocheyImpactWave Impact = FRicocheyImpactAudio::BuildImpactWave(
        Surface,
        Space,
        Sound,
        Seed,
        Strength,
        bUltraVisuals);
    if (Impact.Pcm.IsEmpty())
    {
        return;
    }

    if (ImpactAudioComponents.IsEmpty())
    {
        InitializeImpactAudioPool();
    }
    if (ImpactAudioComponents.IsEmpty() || ImpactAudioWaves.IsEmpty())
    {
        return;
    }
    // Choix de voix : on prend d'abord une voix LIBRE. Le tourniquet aveugle
    // coupait une queue encore sonore (Stop() en plein milieu = discontinuite
    // = clic), et ces clics repetes participaient au « crepitement ». On ne
    // vole une voix occupee qu'en dernier recours, la plus ancienne.
    int32 VoiceIndex = INDEX_NONE;
    const int32 VoiceCount = ImpactAudioComponents.Num();
    for (int32 Offset = 0; Offset < VoiceCount; ++Offset)
    {
        const int32 Candidate = (NextImpactAudioVoice + Offset) % VoiceCount;
        const UAudioComponent* Component = ImpactAudioComponents[Candidate];
        if (Component != nullptr && !Component->IsPlaying())
        {
            VoiceIndex = Candidate;
            break;
        }
    }
    if (VoiceIndex == INDEX_NONE)
    {
        VoiceIndex = NextImpactAudioVoice % VoiceCount;
    }
    NextImpactAudioVoice = (VoiceIndex + 1) % VoiceCount;
    UAudioComponent* Audio = ImpactAudioComponents[VoiceIndex];
    USoundWaveProcedural* Wave = ImpactAudioWaves.IsValidIndex(VoiceIndex)
        ? ImpactAudioWaves[VoiceIndex]
        : nullptr;
    if (Audio == nullptr || Wave == nullptr)
    {
        return;
    }

    // Chaque voix repart d'un buffer vide. Il n'existe donc plus de sons
    // anciens qui restent en file puis se liberent tous au GAME OVER.
    Audio->Stop();
    Wave->ResetAudio();
    Wave->SetSampleRate(Impact.SampleRate);
    Wave->NumChannels = 1;
    Wave->Duration = Impact.DurationSeconds();
    Wave->QueueAudio(
        reinterpret_cast<const uint8*>(Impact.Pcm.GetData()),
        Impact.Pcm.Num() * sizeof(int16));
    Audio->SetSound(Wave);
    Audio->Play();
}

void ARicocheyTunnelPawn::ReactToSimEvent(const FRicocheySimEventRecord& Event)
{
    // Traduction evenement -> feel. Les impacts localises (portes, obstacles)
    // recoivent leurs FX positionnes au site de resolution ; ici on ne gere
    // que caméra, vibration, gel, flashes plein ecran et audio de rebond.
    auto PlayCappedImpact = [this](
        const ERicocheyImpactSound Sound,
        const FName Token,
        const float Strength)
    {
        if (ImpactAudioThisFrame >= 3 || GetWorld() == nullptr)
        {
            return;
        }
        const float Clock = static_cast<float>(GetWorld()->GetTimeSeconds());
        if (Clock - LastImpactAudioClock < 0.02f)
        {
            return;
        }
        LastImpactAudioClock = Clock;
        ++ImpactAudioThisFrame;
        PlaySurfaceImpact(Sound, Token, Strength);
    };
    const float BounceStrength = CurrentInput.bBoost ? 0.82f : 0.62f;
    const FLinearColor Neon = CurrentThemeColor(1.0f);
    switch (Event.Type)
    {
    case ERicocheySimEvent::WallBounce:
    {
        if (LevelPack.IsValidIndex(CurrentStageIndex))
        {
            const FRicocheyStageData& Stage = LevelPack.Stage(CurrentStageIndex);
            PlayCappedImpact(
                FMath::Abs(Event.Ball.X) >= FMath::Abs(Event.Ball.Y)
                    ? ERicocheyImpactSound::WallX
                    : ERicocheyImpactSound::WallY,
                FName(FRicocheySurfaceCatalog::EffectiveToken(
                    TEXT("plein"), Stage.Theme.Wall, CurrentStageIndex, 0)),
                BounceStrength);
        }
        const FVector2D Ball = BallTransverseWorld(Event.Ball);
        SpawnSparks(
            FVector(Simulation.GetState().Travel + Event.Depth, Ball.X, Ball.Y),
            Neon,
            5,
            0.45f,
            static_cast<uint32>(Simulation.GetState().Tick));
        if (CurrentInput.bBoost)
        {
            RequestVibration(0.08f, 0.04f);
        }
        break;
    }
    case ERicocheySimEvent::FarBounce:
    {
        PlayCappedImpact(
            ERicocheyImpactSound::FarWall,
            FName(TEXT("chrome_panels")),
            BounceStrength);
        const FVector2D Ball = BallTransverseWorld(Event.Ball);
        SpawnSparks(
            FVector(Simulation.GetState().Travel + Event.Depth, Ball.X, Ball.Y),
            Neon,
            8,
            0.55f,
            static_cast<uint32>(Simulation.GetState().Tick) * 3u);
        RequestVibration(0.12f, 0.05f);
        break;
    }
    case ERicocheySimEvent::PaddleCatch:
    {
        PlayCappedImpact(
            ERicocheyImpactSound::Paddle,
            FName(TEXT("carbon_fiber")),
            BounceStrength);
        CatchPulseT = 1.0f;
        const ERicocheyPaddleCatchQuality CatchQuality =
            static_cast<ERicocheyPaddleCatchQuality>(Event.Aux);
        bLastCatchClutch = Event.bClutch
            || CatchQuality == ERicocheyPaddleCatchQuality::ClutchEdge;
        bLastCatchClean = !bLastCatchClutch
            && CatchQuality == ERicocheyPaddleCatchQuality::CleanCenter;
        const FVector2D Ball = BallTransverseWorld(Event.Ball);
        const FVector Anchor(Simulation.GetState().Travel + Event.Depth, Ball.X, Ball.Y);
        if (bLastCatchClutch)
        {
            // Attrape PERFECT au bord du cadre : le moment signature du jeu.
            PlaySurfaceImpact(
                ERicocheyImpactSound::Perfect,
                ActiveStageSurfaceToken,
                1.0f);
            RequestVibration(0.50f, 0.14f);
            SpawnSparks(Anchor, FLinearColor(0.95f, 0.98f, 1.0f), 16, 1.0f,
                static_cast<uint32>(Simulation.GetState().Tick) * 5u);
        }
        else if (bLastCatchClean)
        {
            // Contact central propre : réponse fraîche et précise, moins
            // spectaculaire que le PERFECT afin de conserver sa rareté.
            RequestVibration(0.38f, 0.07f);
            SpawnSparks(Anchor, FLinearColor(0.35f, 1.0f, 0.74f), 11, 0.76f,
                static_cast<uint32>(Simulation.GetState().Tick) * 5u);
        }
        else
        {
            RequestVibration(0.18f, 0.05f);
            SpawnSparks(Anchor, Neon, 7, 0.58f,
                static_cast<uint32>(Simulation.GetState().Tick) * 5u);
        }
        if (Event.Combo > 0 && Event.Combo % 5 == 0)
        {
            PlayStingerInternal(ERicocheyStinger::ComboMilestone);
        }
        break;
    }
    case ERicocheySimEvent::PaddleMiss:
        // Position de la balle au moment du drame : la fissure de la vitre
        // Shufflepuck s'ouvrira exactement la.
        LastDeathBallPos = Event.Ball;
        DangerFlashT = 1.0f;
        Punch(0.06f);
        RequestShake(0.55f);
        RequestVibration(0.85f, 0.28f);
        MusicDuck = 1.0f;
        PlayStingerInternal(ERicocheyStinger::LifeLost);
        break;
    case ERicocheySimEvent::GateHit:
        DangerFlashT = FMath::Max(DangerFlashT, 0.85f);
        Punch(0.06f);
        RequestShake(0.45f);
        RequestVibration(0.70f, 0.22f);
        MusicDuck = 1.0f;
        break;
    case ERicocheySimEvent::GatePass:
        ImpactFlashT = FMath::Max(ImpactFlashT, 0.55f);
        PlayCappedImpact(
            ERicocheyImpactSound::Cleared,
            ActiveStageSurfaceToken,
            0.72f);
        RequestVibration(0.15f, 0.06f);
        if (Event.Combo > 0 && Event.Combo % 5 == 0)
        {
            PlayStingerInternal(ERicocheyStinger::ComboMilestone);
        }
        break;
    case ERicocheySimEvent::ObstacleHit:
        Punch(0.025f);
        RequestShake(0.30f);
        RequestVibration(0.35f, 0.10f);
        break;
    case ERicocheySimEvent::BumperHit:
        Punch(0.03f);
        RequestShake(0.35f);
        RequestVibration(0.40f, 0.10f);
        break;
    case ERicocheySimEvent::Timeout:
        // Temps ecoule : alerte rouge, la sanction eventuelle suit son cours.
        // Une mort au timer fissure la vitre pres du centre.
        LastDeathBallPos = FVector2D(0.0, 0.12);
        DangerFlashT = FMath::Max(DangerFlashT, 0.85f);
        RequestVibration(0.6f, 0.25f);
        MusicDuck = 1.0f;
        PlayStingerInternal(ERicocheyStinger::LifeLost);
        break;
    case ERicocheySimEvent::PowerUp:
    {
        // Ramassage : flash positif + etincelles a la raquette.
        ImpactFlashT = FMath::Max(ImpactFlashT, 0.5f);
        CatchPulseT = FMath::Max(CatchPulseT, 0.8f);
        RequestVibration(0.3f, 0.10f);
        PlayStingerInternal(ERicocheyStinger::UiConfirm);
        const FVector2D Ball = BallTransverseWorld(Event.Ball);
        SpawnSparks(
            FVector(Simulation.GetState().Travel, Ball.X, Ball.Y),
            FLinearColor(0.35f, 1.0f, 0.52f),
            12,
            0.8f,
            static_cast<uint32>(Simulation.GetState().Tick) * 11u);
        break;
    }
    case ERicocheySimEvent::ShieldSave:
        // Le bouclier vient d'absorber une mort : eclat cyan protecteur.
        ImpactFlashT = 1.0f;
        RequestShake(0.25f);
        RequestVibration(0.5f, 0.2f);
        PlayStingerInternal(ERicocheyStinger::ComboMilestone);
        break;
    case ERicocheySimEvent::Win:
        StageClearT = 1.0f;
        ImpactFlashT = 1.0f;
        break;
    default:
        break;
    }
}

void ARicocheyTunnelPawn::Punch(const float Seconds)
{
    // David : « ça fait un drole d'effet au rebond » (16/07) — le gel de
    // ticks figeait la balle a chaque prise. Comme le shake et le punch de
    // FOV avant lui : no-op. Le feedback passe par sons/etincelles/vibration.
    static_cast<void>(Seconds);
    HitStopTicks = 0;
}

void ARicocheyTunnelPawn::RequestShake(const float Amplitude)
{
    // David prefere des impacts lisibles sans secousse de camera. Les flashes,
    // etincelles, hit-stop et vibrations manette restent actifs.
    static_cast<void>(Amplitude);
    ShakeAmplitude = 0.0f;
    ShakeT = 0.0f;
}

void ARicocheyTunnelPawn::RequestVibration(const float Amplitude, const float Seconds)
{
    if (PendingVibrations.Num() >= 16)
    {
        return;
    }
    FRicocheyVibrationPulse Pulse;
    Pulse.Amplitude = FMath::Clamp(Amplitude, 0.0f, 1.0f);
    Pulse.Seconds = FMath::Clamp(Seconds, 0.0f, 0.5f);
    PendingVibrations.Add(Pulse);
}

void ARicocheyTunnelPawn::ConsumeVibrationPulses(TArray<FRicocheyVibrationPulse>& OutPulses)
{
    OutPulses.Append(PendingVibrations);
    PendingVibrations.Reset();
}

void ARicocheyTunnelPawn::RestartAfterGameOver()
{
    // Appelee quand le joueur RELANCE apres un GAME OVER. La mort laisse
    // desormais la scene intacte (vaisseau abime, couloir fige) ; c'est ce
    // point d'entree, et lui seul, qui repart d'un stage neuf.
    Simulation.ResetStage(CurrentStageIndex, false);
    ResetGateTraversalState();
    bGameOverLatched = false;
}

bool ARicocheyTunnelPawn::ConsumeGameOverEvent(int32& OutScore, int32& OutStage)
{
    if (PendingGameOverScore < 0)
    {
        return false;
    }
    OutScore = PendingGameOverScore;
    OutStage = PendingGameOverStage;
    PendingGameOverScore = -1;
    return true;
}

bool ARicocheyTunnelPawn::ConsumeVictoryEvent(int32& OutScore, int32& OutStage)
{
    if (PendingVictoryScore < 0)
    {
        return false;
    }
    OutScore = PendingVictoryScore;
    OutStage = PendingVictoryStage;
    PendingVictoryScore = -1;
    // bVictoryReached reste vrai pour bloquer AdvanceStage jusqu'au prochain
    // SetRunActive (rejouer ou retour menu).
    return true;
}

float ARicocheyTunnelPawn::GetImpactFlashAlpha() const
{
    return (bComfortFx ? 0.10f : 0.26f) * FMath::Clamp(ImpactFlashT, 0.0f, 1.0f);
}

float ARicocheyTunnelPawn::GetDangerFlashAlpha() const
{
    return (bComfortFx ? 0.16f : 0.42f) * FMath::Clamp(DangerFlashT, 0.0f, 1.0f);
}

float ARicocheyTunnelPawn::GetStageClearFlashAlpha() const
{
    const float T = FMath::Clamp(StageClearT, 0.0f, 1.0f);
    return (bComfortFx ? 0.22f : 0.48f) * T * T;
}

float ARicocheyTunnelPawn::GetCatchPulseAlpha() const
{
    return FMath::Clamp(CatchPulseT, 0.0f, 1.0f);
}

FVector2D ARicocheyTunnelPawn::BallTransverseWorld(const FVector2D& NormalizedBall) const
{
    // Meme projection que la boule dans ApplyVisualState : Y sim vers +Z rendu.
    const FVector2D WorldHalf = CurrentWorldHalfExtents();
    return FVector2D(
        NormalizedBall.X * FMath::Max(40.0f, WorldHalf.X - BallRadius),
        NormalizedBall.Y * FMath::Max(40.0f, WorldHalf.Y - BallRadius));
}

void ARicocheyTunnelPawn::TriggerImpactFx(
    const double AbsoluteDepth,
    const FVector2D& Transverse,
    const FLinearColor& Color,
    const float Strength,
    const float ShakeAmplitudeIn,
    const int32 SparkCount)
{
    ImpactLightT = 1.0f;
    ImpactLightStrength = FMath::Clamp(Strength, 0.2f, 1.0f);
    ImpactLightAnchor = FVector(AbsoluteDepth, Transverse.X, Transverse.Y);
    if (ImpactLight != nullptr)
    {
        ImpactLight->SetLightColor(FMath::Lerp(Color, FLinearColor::White, 0.35f));
    }
    if (ShakeAmplitudeIn > 0.0f)
    {
        RequestShake(ShakeAmplitudeIn);
    }
    SpawnSparks(
        ImpactLightAnchor,
        Color,
        SparkCount,
        Strength,
        static_cast<uint32>(Simulation.GetState().Tick) * 7u + 13u);
}

void ARicocheyTunnelPawn::SpawnSparks(
    const FVector& DepthSpaceAnchor,
    const FLinearColor& Color,
    const int32 Count,
    const float Strength,
    uint32 Seed)
{
    if (SparkPositions.IsEmpty() || Count <= 0 || bComfortFx)
    {
        return;
    }
    if (UMaterialInstanceDynamic* Dynamic = Cast<UMaterialInstanceDynamic>(SparkInstances->GetMaterial(0)))
    {
        Dynamic->SetVectorParameterValue(TEXT("Color"), Color * 9.0f);
    }
    Seed = Seed == 0u ? 1u : Seed;
    auto NextUnit = [&Seed]()
    {
        Seed ^= Seed << 13;
        Seed ^= Seed >> 17;
        Seed ^= Seed << 5;
        return static_cast<float>(Seed & 0x00ffffffu) / 8388607.5f - 1.0f;
    };
    const int32 Spawned = FMath::Min(Count, SparkPositions.Num());
    for (int32 Index = 0; Index < Spawned; ++Index)
    {
        const int32 Slot = NextSparkIndex;
        NextSparkIndex = (NextSparkIndex + 1) % SparkPositions.Num();
        const float Speed = (240.0f + 540.0f * FMath::Abs(NextUnit())) * (0.55f + 0.75f * Strength);
        FVector Direction(NextUnit() * 0.9f - 0.55f, NextUnit(), NextUnit());
        Direction.Normalize();
        SparkPositions[Slot] = DepthSpaceAnchor + FVector(NextUnit() * 8.0f, NextUnit() * 8.0f, NextUnit() * 8.0f);
        SparkVelocities[Slot] = Direction * Speed;
        SparkMaxLives[Slot] = 0.30f + 0.28f * FMath::Abs(NextUnit());
        SparkLives[Slot] = SparkMaxLives[Slot];
        SparkSizes[Slot] = 3.2f + 5.0f * FMath::Abs(NextUnit());
        SparkColors[Slot] = Color;
    }
}

void ARicocheyTunnelPawn::UpdateGlassFx(
    const float DeltaSeconds,
    const float ViewOrigin,
    const float HalfWidth,
    const float HalfHeight)
{
    if (GlassPane == nullptr || GlassCrackInstances == nullptr || GlassShardInstances == nullptr)
    {
        return;
    }
    // Vitre « Shufflepuck » (panneau devant la raquette + fissures par vie
    // perdue + explosion d'éclats) RETIRÉE le 17/07 (jugée ratée par David).
    // On force l'état OFF chaque frame : bShowGlass=false masque panneau+fissures
    // (l.1464/1655) et on purge la file fissures/explosion pour que les éclats
    // ne se déclenchent jamais. La vitre PROPRE de la raquette (PaddleGlass,
    // cadre de l'oracle) n'est PAS concernée.
    // FISSURES 3D REACTIVEES le 03/08 (David : « la vitre craque aussi, mais
    // en effet 3D ! »). Ce sont de VRAIES instances de geometrie dans la scene
    // (GlassCrackInstances, materiau emissif) : elles ont donc du volume, elles
    // accrochent la lumiere du couloir et se deplacent avec la perspective —
    // contrairement a un trace 2D plat.
    // En revanche le PANNEAU de verre et l'EXPLOSION d'eclats (choregraphie
    // Shufflepuck) restent desactives : David les avait juges rates.
    GlassShardInstances->SetVisibility(false);
    bGlassShatterPending = false;
    GlassShatterT = 0.0f;
    const bool bShowGlass = false;         // panneau : toujours masque
    // DESACTIVEES le 03/08 apres verification en jeu (capture ap_0005) :
    // epaissir la geometrie a transforme les traits fins en BATONS BLANCS
    // opaques eparpilles sur tout l'ecran, qui masquent le terrain de jeu.
    // Ce n'est pas du verre fendu, et c'est pire que la version 2D. Les degats
    // du vaisseau passent par les balafres des montants + HULL CRITICAL, qui
    // eux fonctionnent. A refaire proprement (traits FINS rayonnant depuis
    // l'impact, translucides et refractifs) avant toute reactivation.
    const bool bShowGlassCracks = true;   // eclat compact, traits fins
    const float PaneX = FMath::Max(60.0f, ViewOrigin - 24.0f);
    const float Proj = PaneX / FMath::Max(1.0f, ViewOrigin);
    const float PaneHalfW = HalfWidth * Proj;
    const float PaneHalfH = HalfHeight * Proj;
    GlassFxTime = FMath::Fmod(GlassFxTime + DeltaSeconds, 1000.0f);
    GlassBreakFlashT = FMath::Max(0.0f, GlassBreakFlashT - DeltaSeconds / 0.09f);

    // Le panneau (recette Codex) : present des le depart (0,052 d'opacite),
    // a peine plus laiteux par fissure, un glint discret toutes les ~8,7 s,
    // ABSENT apres l'explosion (il revient avec les 5 vies neuves).
    const bool bPaneAlive = bShowGlass && GlassShatterT <= 0.0f && !bGlassShatterPending;
    GlassPane->SetVisibility(bPaneAlive, true);
    if (bPaneAlive)
    {
        GlassPane->SetRelativeLocation(FVector(PaneX, 0.0f, 0.0f));
        GlassPane->SetRelativeScale3D(FVector(
            0.0022f, PaneHalfW * 2.0f / 100.0f, PaneHalfH * 2.0f / 100.0f));
        if (UMaterialInstanceDynamic* Dynamic = Cast<UMaterialInstanceDynamic>(GlassPane->GetMaterial(0)))
        {
            const float DamageOpacity = FMath::Min(0.030f, 0.006f * GlassCracks.Num());
            Dynamic->SetScalarParameterValue(TEXT("Opacity"), 0.052f + DamageOpacity);
            const float Glint = FMath::Pow(
                FMath::Max(0.0f, FMath::Sin(GlassFxTime * 0.72f)), 18.0f);
            Dynamic->SetVectorParameterValue(TEXT("Color"),
                FLinearColor(0.58f, 0.78f, 1.0f) * (1.25f + 1.8f * Glint));
        }
    }

    // Fissures (verre trempe, recette Codex) : rayons a noyau dense et
    // directions persistantes + anneaux concentriques casses + quelques
    // micro-branches, hierarchie d'epaisseurs nette. Deterministe par graine,
    // quota de 64 segments par impact, les plus RECENTS d'abord (jamais
    // tronques par les anciens), clipping aux bords du panneau.
    if (bGlassCracksDirty)
    {
        // VERRE FENDU v2 (David 16/07 soir) : les fissures partent des COINS
        // du panneau et progressent vie apres vie vers le centre — a la 4e
        // vie perdue la vitre est fendue de part en part, la 5e l'effondre.
        // Chaque segment porte un jitter de profondeur (vraie parallaxe 3D).
        bGlassCracksDirty = false;
        GlassCrackSegments.Reset();
        GlassCrackWidths.Reset();
        GlassCrackDepths.Reset();
        const int32 PoolCap = GlassCrackInstances->GetInstanceCount();
        const int32 CornerSalt = GlassCracks.IsEmpty() ? 0 : (GlassCracks[0].Seed % 4);
        const FVector2D Corners[4] = {
            FVector2D(-HalfWidth * 0.96f, -HalfHeight * 0.94f),
            FVector2D(HalfWidth * 0.96f, HalfHeight * 0.94f),
            FVector2D(-HalfWidth * 0.96f, HalfHeight * 0.94f),
            FVector2D(HalfWidth * 0.96f, -HalfHeight * 0.94f),
        };
        for (int32 CrackIndex = 0; CrackIndex < GlassCracks.Num(); ++CrackIndex)
        {
            const FRicocheyGlassCrack& Crack = GlassCracks[CrackIndex];
            const FRandomStream Rng(Crack.Seed);
            const FVector2D Corner = Corners[(CrackIndex + CornerSalt) % 4];
            const FVector2D Impact = BallTransverseWorld(Crack.Ball);
            // Progression : chaque mort fend PLUS LOIN vers l'interieur.
            const float Reach = FMath::Lerp(
                0.42f, 0.95f, FMath::Min(1.0f, static_cast<float>(CrackIndex) / 3.0f));
            const int32 SegmentBudget = FMath::Min(GlassCrackSegments.Num() + 30, PoolCap);
            auto AddSegment = [this, &SegmentBudget, &Rng, HalfWidth, HalfHeight](
                const FVector2D& RawA, const FVector2D& RawB, const float Width) -> bool
            {
                if (GlassCrackSegments.Num() >= SegmentBudget)
                {
                    return false;
                }
                const FVector2D A(
                    FMath::Clamp(RawA.X, -HalfWidth, HalfWidth),
                    FMath::Clamp(RawA.Y, -HalfHeight, HalfHeight));
                const FVector2D B(
                    FMath::Clamp(RawB.X, -HalfWidth, HalfWidth),
                    FMath::Clamp(RawB.Y, -HalfHeight, HalfHeight));
                if ((B - A).Size() < 4.0)
                {
                    return true;
                }
                GlassCrackSegments.Add(FVector4(A.X, A.Y, B.X, B.Y));
                GlassCrackWidths.Add(Width);
                GlassCrackDepths.Add(Rng.FRandRange(-2.4f, 2.4f));
                return true;
            };
            // ECLAT DE PARE-BRISE (reecrit le 03/08). L'ancienne recette
            // partait des QUATRE COINS en rotation avec 80 segments par mort :
            // apres cinq morts l'ecran entier etait tisse de traits — verifie
            // en capture (ap_0005), illisible. On dessine desormais UN eclat
            // COMPACT centre sur le point d'impact reel, comme un gravillon
            // dans un pare-brise : une petite etoile radiale + deux anneaux
            // brises, traits FINS. Le relief vient de l'inclinaison par
            // segment cote rendu, pas de la taille.
            const FVector2D Origin(
                FMath::Clamp(Impact.X, -HalfWidth * 0.82f, HalfWidth * 0.82f),
                FMath::Clamp(Impact.Y, -HalfHeight * 0.82f, HalfHeight * 0.82f));
            // L'eclat grossit legerement a chaque vie perdue, sans jamais
            // envahir : il reste localise autour de son impact.
            const float Spread = FMath::Lerp(16.0f, 30.0f, FMath::Min(1.0f, Reach));

            // 1) Etoile radiale : 7 branches fines, legerement brisees.
            const int32 Rays = 7;
            const float RayBase = Rng.FRandRange(0.0f, 2.0f * PI);
            for (int32 Ray = 0; Ray < Rays; ++Ray)
            {
                float Angle = RayBase + (2.0f * PI * Ray) / Rays + Rng.FRandRange(-0.18f, 0.18f);
                FVector2D Point = Origin;
                const float TotalLen = Spread * Rng.FRandRange(0.75f, 1.35f);
                const int32 Steps = 3;
                for (int32 Step = 0; Step < Steps; ++Step)
                {
                    const float T = static_cast<float>(Step) / (Steps - 1);
                    Angle += Rng.FRandRange(-0.20f, 0.20f);
                    const FVector2D Next = Point
                        + FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * (TotalLen / Steps);
                    // Largeur : nette au coeur, quasi nulle a la pointe.
                    if (!AddSegment(Point, Next, FMath::Lerp(0.85f, 0.18f, T)))
                    {
                        break;
                    }
                    Point = Next;
                }
            }

            // 2) Deux anneaux brises autour du point d'impact.
            const float RingRadius[2] = {Spread * 0.34f, Spread * 0.62f};
            for (int32 Ring = 0; Ring < 2; ++Ring)
            {
                const int32 ArcCount = 6 + Ring * 2;
                for (int32 Arc = 0; Arc < ArcCount; ++Arc)
                {
                    if (Rng.FRand() < 0.34f)
                    {
                        continue;   // anneau BRISE, jamais un cercle parfait
                    }
                    const float A0 = (2.0f * PI * Arc) / ArcCount;
                    const float A1 = (2.0f * PI * (Arc + 0.72f)) / ArcCount;
                    const float R0 = RingRadius[Ring] * Rng.FRandRange(0.90f, 1.10f);
                    const float R1 = RingRadius[Ring] * Rng.FRandRange(0.90f, 1.10f);
                    AddSegment(
                        Origin + FVector2D(FMath::Cos(A0), FMath::Sin(A0)) * R0,
                        Origin + FVector2D(FMath::Cos(A1), FMath::Sin(A1)) * R1,
                        Ring == 0 ? 0.42f : 0.24f);
                }
            }
            if (GlassCrackSegments.Num() >= PoolCap)
            {
                break;
            }
        }
    }
    float MaxFlash = 0.0f;
    for (const FRicocheyGlassCrack& Crack : GlassCracks)
    {
        MaxFlash = FMath::Max(MaxFlash, Crack.FlashT);
    }
    if (UMaterialInstanceDynamic* Dynamic = Cast<UMaterialInstanceDynamic>(GlassCrackInstances->GetMaterial(0)))
    {
        // Flash quadratique violent mais court ; le reseau installe reste fin
        // et discret (recalibre apres captures : 1.25 rendait des batons blancs).
        const float Flash = MaxFlash * MaxFlash;
        // Le flash reste vif A L'INSTANT de la casse, mais le reseau
        // installe redescend bas : c'est ce plancher (0.80) qui laissait des
        // traits blancs permanents en travers de l'ecran.
        Dynamic->SetVectorParameterValue(TEXT("Color"),
            FLinearColor(0.52f, 0.76f, 0.96f) * (0.22f + 3.4f * Flash));
    }
    const int32 CrackPool = GlassCrackInstances->GetInstanceCount();
    const int32 SegmentCount = bShowGlassCracks && GlassShatterT <= 0.0f && !bGlassShatterPending
        ? FMath::Min(GlassCrackSegments.Num(), CrackPool)
        : 0;
    for (int32 Index = 0; Index < CrackPool; ++Index)
    {
        FTransform Transform(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector);
        if (Index < SegmentCount)
        {
            const FVector4& Segment = GlassCrackSegments[Index];
            const FVector2D A(Segment.X * Proj, Segment.Y * Proj);
            const FVector2D B(Segment.Z * Proj, Segment.W * Proj);
            const FVector2D Mid = (A + B) * 0.5f;
            const FVector2D Delta = B - A;
            const float Length = FMath::Max(2.0f, static_cast<float>(Delta.Size()));
            const float RollDeg = FMath::RadiansToDegrees(FMath::Atan2(Delta.Y, Delta.X));
            const float Width = GlassCrackWidths.IsValidIndex(Index) ? GlassCrackWidths[Index] : 1.0f;
            // Parallaxe reelle : chaque segment vit a SA profondeur dans
            // l'epaisseur du verre (fini l'effet « sprite plat »).
            const float DepthJitter = GlassCrackDepths.IsValidIndex(Index) ? GlassCrackDepths[Index] : 0.0f;
            // VRAI VOLUME 3D (David 03/08 : « les effets fissure 3D mal faites,
            // on dirait de la 2D »). L'echelle en X valait 0.010, soit UNE
            // unite d'epaisseur sur un cube de 100 : des lamelles de papier,
            // toutes coplanaires — donc lues comme un trace 2D quoi qu'on
            // fasse. On leur donne :
            //  - une EPAISSEUR reelle dans l'axe de vue (eclat de verre),
            //  - une INCLINAISON propre en tangage/lacet, deterministe par
            //    index, pour qu'elles cessent d'etre dans le meme plan : c'est
            //    la rupture de coplanarite qui fait lire le relief,
            //  - un ecartement en profondeur amplifie (parallaxe visible).
            const float Wobble = static_cast<float>((Index * 2654435761u) % 1000u) / 1000.0f;
            const float Wobble2 = static_cast<float>((Index * 40503u + 17u) % 1000u) / 1000.0f;
            const float PitchDeg = (Wobble - 0.5f) * 26.0f;
            const float YawDeg = (Wobble2 - 0.5f) * 20.0f;
            // Les eclats les plus larges sont aussi les plus epais.
            // Fin : c'est l'INCLINAISON qui donne le relief, pas l'epaisseur.
            // Version precedente (2,6 a 5 unites) = batons blancs opaques.
            const float Thickness = (0.9f + Width * 0.8f) * (0.8f + 0.4f * Wobble);
            Transform = FTransform(
                FRotator(PitchDeg, YawDeg, RollDeg).Quaternion(),
                FVector(PaneX - 0.8f + DepthJitter * 3.2f + (Wobble2 - 0.5f) * 5.0f, Mid.X, Mid.Y),
                FVector(Thickness / 100.0f, Length / 100.0f, Width * Proj / 100.0f));
        }
        GlassCrackInstances->UpdateInstanceTransform(
            Index, Transform, false, Index == CrackPool - 1, true);
    }
    GlassCrackInstances->SetVisibility(bShowGlassCracks, true);

    // Boule du game over : approche depuis le couloir, FRACAS au contact du
    // panneau (c'est la qu'explose la vitre), puis elle passe derriere nous.
    if (bBallCrashPending)
    {
        bBallCrashPending = false;
        const FVector2D BallW = BallTransverseWorld(LastDeathBallPos);
        BallCrashPos = FVector(PaneX + 340.0f, BallW.X * Proj, BallW.Y * Proj);
        BallCrashVel = FVector(-980.0f, BallW.X * -0.22f, BallW.Y * -0.22f);
        BallCrashT = 1.8f;
        bBallCrashCrossed = false;
    }
    if (BallCrashT > 0.0f)
    {
        BallCrashT = FMath::Max(0.0f, BallCrashT - DeltaSeconds);
        const float PrevX = BallCrashPos.X;
        BallCrashPos += BallCrashVel * DeltaSeconds;
        if (!bBallCrashCrossed && PrevX >= PaneX && BallCrashPos.X < PaneX)
        {
            // CONTACT : la vitre explose et emporte ses fissures.
            bBallCrashCrossed = true;
            bGlassShatterPending = true;
            GlassBreakFlashT = 1.0f;
            GlassCracks.Reset();
            bGlassCracksDirty = true;
            // GROS fracas de grande vitre (synthese dediee, cascade ~1 s).
            PlaySurfaceImpact(ERicocheyImpactSound::GlassShatter, FName(TEXT("chrome_panels")), 1.0f);
        }
    }

    // Explosion : la vitre entiere part en eclats depuis le point du drame,
    // soufflee VERS le couloir, gravite et rotations libres, ~1,5 s.
    const int32 ShardPool = GlassShardInstances->GetInstanceCount();
    if (bGlassShatterPending && ShardPool > 0)
    {
        bGlassShatterPending = false;
        GlassShatterT = 1.5f;
        const FVector2D Burst = BallTransverseWorld(LastDeathBallPos) * Proj;
        const FRandomStream Rng(static_cast<int32>(Simulation.GetState().Tick & 0x7fffffff) ^ 0x51A55);
        for (int32 Index = 0; Index < ShardPool; ++Index)
        {
            // Concentration pres de l'impact (sqrt) plutot qu'uniforme.
            const FVector2D RandomPane(
                Rng.FRandRange(-PaneHalfW, PaneHalfW),
                Rng.FRandRange(-PaneHalfH, PaneHalfH));
            const float Spread = FMath::Sqrt(Rng.FRand());
            const FVector2D Scatter = FMath::Lerp(Burst, RandomPane, Spread);
            const float U = FMath::Clamp(Scatter.X, -PaneHalfW, PaneHalfW);
            const float V = FMath::Clamp(Scatter.Y, -PaneHalfH, PaneHalfH);
            GlassShardPositions[Index] = FVector(PaneX, U, V);
            FVector2D Radial(U - Burst.X, V - Burst.Y);
            const float Distance = FMath::Max(24.0f, static_cast<float>(Radial.Size()));
            Radial /= Distance;
            // Onde franche : rapide pres de l'impact, souffle dirige VERS le
            // couloir, bords plus lents et lisibles.
            const float NearImpact = FMath::Clamp(260.0f / Distance, 0.25f, 1.0f);
            const float Blast = FMath::Lerp(420.0f, 1280.0f, NearImpact);
            GlassShardVelocities[Index] = FVector(
                Rng.FRandRange(520.0f, 980.0f) + 280.0f * NearImpact,
                Radial.X * Blast * Rng.FRandRange(0.82f, 1.12f),
                Radial.Y * Blast * Rng.FRandRange(0.82f, 1.12f) + Rng.FRandRange(20.0f, 130.0f));
            FVector Axis(Rng.FRand() * 2.0f - 1.0f, Rng.FRand() * 2.0f - 1.0f, Rng.FRand() * 2.0f - 1.0f);
            Axis = Axis.GetSafeNormal();
            GlassShardAxes[Index] = Axis.IsNearlyZero() ? FVector::YAxisVector : Axis;
            GlassShardAngles[Index] = Rng.FRand() * 360.0f;
            // 12 gros eclats lisibles (spin lent), le reste en petits
            // fragments rapides dont ~35 % d'echardes allongees.
            if (Index < 12)
            {
                GlassShardSizes[Index] = FVector2D(
                    Rng.FRandRange(52.0f, 92.0f), Rng.FRandRange(38.0f, 76.0f));
                GlassShardRates[Index] = Rng.FRandRange(180.0f, 420.0f);
            }
            else
            {
                GlassShardSizes[Index] = FVector2D(
                    Rng.FRandRange(9.0f, 34.0f), Rng.FRandRange(7.0f, 27.0f));
                GlassShardRates[Index] = Rng.FRandRange(520.0f, 1180.0f);
                if (Rng.FRand() < 0.35f)
                {
                    GlassShardSizes[Index].X *= Rng.FRandRange(1.8f, 3.0f);
                    GlassShardSizes[Index].Y *= Rng.FRandRange(0.45f, 0.70f);
                }
            }
            GlassShardRates[Index] *= Rng.FRand() < 0.5f ? -1.0f : 1.0f;
        }
    }
    if (GlassShatterT > 0.0f)
    {
        GlassShatterT = FMath::Max(0.0f, GlassShatterT - DeltaSeconds);
        // Le fade passe par l'OPACITE, jamais par la taille (le verre
        // s'eloigne dans le tunnel, il ne se resorbe pas) : opaque 0,75 s,
        // puis extinction quadratique.
        const float Age = 1.5f - GlassShatterT;
        const float Fade = Age < 0.75f
            ? 1.0f
            : FMath::Square(FMath::Clamp((1.5f - Age) / 0.75f, 0.0f, 1.0f));
        if (UMaterialInstanceDynamic* ShardMid = Cast<UMaterialInstanceDynamic>(GlassShardInstances->GetMaterial(0)))
        {
            // Flash HDR de 90 ms au moment exact de la casse, puis le verre
            // s'eteint doucement avec le fade (materiau emissif).
            const float BreakFlash = GlassBreakFlashT * GlassBreakFlashT * GlassBreakFlashT;
            ShardMid->SetVectorParameterValue(TEXT("Color"),
                FLinearColor(0.72f, 0.90f, 1.0f)
                    * (0.9f + 12.0f * BreakFlash) * (0.30f + 0.70f * Fade));
        }
        // Taille pleine pendant la phase opaque ; retrait rapide sur les
        // 0,4 dernieres secondes seulement (compromis materiau emissif).
        const float EndFade = GlassShatterT < 0.4f ? GlassShatterT / 0.4f : 1.0f;
        for (int32 Index = 0; Index < ShardPool; ++Index)
        {
            FTransform Transform(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector);
            if (GlassShatterT > 0.0f)
            {
                GlassShardVelocities[Index].Z -= 980.0f * DeltaSeconds;
                GlassShardVelocities[Index] *= 1.0f / (1.0f + 0.6f * DeltaSeconds);
                GlassShardPositions[Index] += GlassShardVelocities[Index] * DeltaSeconds;
                GlassShardAngles[Index] += GlassShardRates[Index] * DeltaSeconds;
                Transform = FTransform(
                    FQuat(GlassShardAxes[Index], FMath::DegreesToRadians(GlassShardAngles[Index])),
                    GlassShardPositions[Index],
                    FVector(
                        0.012f,
                        GlassShardSizes[Index].X / 100.0f * EndFade,
                        GlassShardSizes[Index].Y / 100.0f * EndFade));
            }
            GlassShardInstances->UpdateInstanceTransform(
                Index, Transform, false, Index == ShardPool - 1, true);
        }
    }
    GlassShardInstances->SetVisibility(bShowGlass, true);
}

void ARicocheyTunnelPawn::UpdateAimReticle(
    const float DeltaSeconds,
    const float ViewOrigin,
    const float TravelValue,
    const float OpeningTime,
    const float HalfWidth,
    const float HalfHeight,
    const float BallVisualRadius)
{
    // Telegraphe du point d'impact : carre de visee neon sur le plan de la
    // prochaine porte, la ou la balle VA arriver (meme physique laterale que
    // StepFixed : derive, replis sur parois, deviation des aimants). Render
    // pur : ne lit que l'etat simule, n'ecrit jamais dedans.
    const FRicocheySimulationState& State = Simulation.GetState();
    const FRicocheyStageData* StagePtr = nullptr;
    float SectionBase = 0.0f;
    FLinearColor PassColor(0.20f, 0.90f, 0.75f);
    if (!CorridorSections.IsEmpty() && LevelPack.IsValidIndex(CorridorSections[0].StageIndex))
    {
        StagePtr = &LevelPack.Stage(CorridorSections[0].StageIndex);
        SectionBase = CorridorSections[0].BaseDepth;
        PassColor = CorridorSections[0].Neon;
    }
    bool bShow = bRunActive && !bEditorActive && StagePtr != nullptr
        && BallCrashT <= 0.0f && !State.bBallStuck && State.BallDepthVelocity > 60.0f;

    // Prochaine porte non franchie devant la balle (meme regle que le bot).
    const double BallAbsoluteDepth = static_cast<double>(TravelValue) + State.BallDepth;
    int32 GateIndex = INDEX_NONE;
    float GateAbsZ = 0.0f;
    if (bShow)
    {
        float BestZ = TNumericLimits<float>::Max();
        for (int32 Index = 0; Index < StagePtr->Gates.Num(); ++Index)
        {
            const float CandidateZ = SectionBase + StagePtr->Gates[Index].Z;
            if (CandidateZ > BallAbsoluteDepth && CandidateZ < BestZ)
            {
                BestZ = CandidateZ;
                GateIndex = Index;
            }
        }
        GateAbsZ = BestZ;
        bShow = GateIndex != INDEX_NONE;
    }
    float FlightTime = 0.0f;
    if (bShow)
    {
        FlightTime = (GateAbsZ - static_cast<float>(BallAbsoluteDepth))
            / FMath::Max(60.0f, State.BallDepthVelocity);
        // Au-dela de ~4 s le telegraphe n'aide plus personne et le point
        // predit serait de toute facon perime au prochain rebond lateral.
        bShow = FlightTime > 0.0f && FlightTime < 4.0f;
    }
    if (!bShow)
    {
        for (UStaticMeshComponent* Bar : AimReticleBars)
        {
            Bar->SetVisibility(false);
        }
        return;
    }

    // Marche laterale identique a la prediction du bot (aimants compris).
    constexpr float BoundX = 0.92f;
    constexpr float BoundY = 0.78f;
    const float GameRadius = FRicocheyOriginalArtSpec::BallGameplayRadius;
    const float ScaleX = FMath::Max(40.0f, HalfWidth - GameRadius);
    const float ScaleY = FMath::Max(40.0f, HalfHeight - GameRadius);
    const float Dt = static_cast<float>(FRicocheySimulation::FixedDeltaSeconds);
    const float BallScale = 0.52f + State.Speed * 0.00022f;
    float Xn = static_cast<float>(State.Ball.X);
    float Yn = static_cast<float>(State.Ball.Y);
    float VelocityX = static_cast<float>(State.BallVelocity.X);
    float VelocityY = static_cast<float>(State.BallVelocity.Y);
    double BallZ = BallAbsoluteDepth;
    float Remaining = FlightTime;
    int32 Guard = 0;
    while (Remaining > 0.0f && Guard < 1600)
    {
        ++Guard;
        if (!StagePtr->Magnets.IsEmpty())
        {
            bool bTouched = false;
            for (const FRicocheyMagnetData& Magnet : StagePtr->Magnets)
            {
                const float Reach = FMath::Max(40.0f, Magnet.Reach);
                const float DepthDistance = FMath::Abs(static_cast<float>(BallZ - Magnet.Z));
                if (DepthDistance > Reach)
                {
                    continue;
                }
                bTouched = true;
                const float Pull = (1.0f - DepthDistance / Reach) * Magnet.Strength * Dt;
                const float BallWorldX = Xn * ScaleX;
                const float BallWorldY = -Yn * ScaleY; // atelier : Y vers le bas
                const float MagnetWorldX = Magnet.X * (HalfWidth / 360.0f);
                const float DeltaX = MagnetWorldX - BallWorldX;
                const float DeltaY = Magnet.Y - BallWorldY;
                const float Length = FMath::Sqrt(DeltaX * DeltaX + DeltaY * DeltaY);
                if (Length > 1.0f)
                {
                    VelocityX += Pull * (DeltaX / Length) / ScaleX;
                    VelocityY += Pull * (-DeltaY / Length) / ScaleY;
                }
            }
            if (bTouched)
            {
                VelocityX = FMath::Clamp(VelocityX, -0.72f, 0.72f);
                VelocityY = FMath::Clamp(VelocityY, -0.62f, 0.62f);
            }
        }
        Xn += VelocityX * BallScale * Dt;
        Yn += VelocityY * BallScale * Dt;
        if (Xn < -BoundX)
        {
            Xn = -BoundX;
            VelocityX = FMath::Abs(VelocityX);
        }
        else if (Xn > BoundX)
        {
            Xn = BoundX;
            VelocityX = -FMath::Abs(VelocityX);
        }
        if (Yn < -BoundY)
        {
            Yn = -BoundY;
            VelocityY = FMath::Abs(VelocityY);
        }
        else if (Yn > BoundY)
        {
            Yn = BoundY;
            VelocityY = -FMath::Abs(VelocityY);
        }
        BallZ += static_cast<double>(State.BallDepthVelocity) * Dt;
        Remaining -= Dt;
    }

    // Verdict : une ouverture admet-elle le point predit a l'arrivee ?
    const FVector2D PredictedAuthored(Xn * ScaleX, -(Yn * ScaleY));
    const FVector2D WorldHalf(HalfWidth, HalfHeight);
    bool bWillPass = false;
    for (const FRicocheyHoleData& Hole : StagePtr->Gates[GateIndex].Holes)
    {
        const FRicocheyHoleData Effective =
            FRicocheyLevelPack::EffectiveOpening(Hole, OpeningTime + FlightTime, WorldHalf);
        if (FRicocheyLevelPack::OpeningAdmits(Effective, PredictedAuthored, GameRadius))
        {
            bWillPass = true;
            break;
        }
    }
    // Lissage du verdict : la couleur glisse au lieu de papilloter quand la
    // prediction oscille au bord d'une ouverture mobile.
    AimReticlePassAlpha = FMath::FInterpTo(
        AimReticlePassAlpha, bWillPass ? 1.0f : 0.0f, DeltaSeconds, 9.0f);
    const FLinearColor BarColor = FMath::Lerp(
        FLinearColor(1.0f, 0.34f, 0.10f), PassColor, AimReticlePassAlpha);

    // Wall-glow d'imminence : le carre grossit et s'embrase legerement sur
    // les derniers 0,45 s avant l'impact — un seul systeme, sobre.
    const float Imminent = FMath::Clamp(1.0f - FlightTime / 0.45f, 0.0f, 1.0f);
    const float Side = 30.0f + BallVisualRadius * 1.35f + 14.0f * Imminent;
    const float Thickness = 2.8f + 2.2f * Imminent;
    const float BarLength = Side * 0.66f;
    const float WallX = ViewOrigin + GateAbsZ - TravelValue - 5.0f;
    const FVector Center(
        WallX,
        Xn * FMath::Max(40.0f, HalfWidth - BallVisualRadius),
        Yn * FMath::Max(40.0f, HalfHeight - BallVisualRadius));
    const bool bOnScreen = WallX > 250.0f && WallX < 9000.0f;
    const FVector BarOffsets[4] = {
        FVector(0.0f, 0.0f, Side * 0.5f),
        FVector(0.0f, 0.0f, -Side * 0.5f),
        FVector(0.0f, -Side * 0.5f, 0.0f),
        FVector(0.0f, Side * 0.5f, 0.0f)
    };
    for (int32 BarIndex = 0; BarIndex < AimReticleBars.Num() && BarIndex < 4; ++BarIndex)
    {
        UStaticMeshComponent* Bar = AimReticleBars[BarIndex];
        Bar->SetRelativeLocation(Center + BarOffsets[BarIndex]);
        Bar->SetRelativeScale3D(BarIndex < 2
            ? FVector(0.03f, BarLength / 100.0f, Thickness / 100.0f)
            : FVector(0.03f, Thickness / 100.0f, BarLength / 100.0f));
        if (UMaterialInstanceDynamic* Dynamic = Cast<UMaterialInstanceDynamic>(Bar->GetMaterial(0)))
        {
            // Intensite contenue : le carre doit guider, jamais bloomer en
            // tache blanche (vu en capture QA a x16 : halo crame au mur).
            Dynamic->SetVectorParameterValue(
                TEXT("Color"), BarColor * (2.1f + 3.4f * Imminent));
        }
        Bar->SetVisibility(bOnScreen);
    }
}

void ARicocheyTunnelPawn::UpdateJuiceFx(
    const float DeltaSeconds,
    const float ViewOrigin,
    const FLinearColor& StageNeon)
{
    const float Travel = bRunActive ? static_cast<float>(Simulation.GetState().Travel) : 0.0f;
    ShakeClock += DeltaSeconds;
    ShakeT = FMath::Max(0.0f, ShakeT - DeltaSeconds / 0.42f);
    ImpactFlashT = FMath::Max(0.0f, ImpactFlashT - DeltaSeconds / 0.16f);
    DangerFlashT = FMath::Max(0.0f, DangerFlashT - DeltaSeconds / 0.30f);
    StageClearT = FMath::Max(0.0f, StageClearT - DeltaSeconds / 0.80f);
    CatchPulseT = FMath::Max(0.0f, CatchPulseT - DeltaSeconds / 0.35f);
    ImpactLightT = FMath::Max(0.0f, ImpactLightT - DeltaSeconds / 0.28f);
    MusicDuck = FMath::Max(0.0f, MusicDuck - DeltaSeconds / 0.60f);
    for (float& Flash : GateImpactFlash)
    {
        Flash = FMath::Max(0.0f, Flash - DeltaSeconds / 0.35f);
    }

    if (ImpactLight != nullptr)
    {
        const float Falloff = ImpactLightT * ImpactLightT;
        ImpactLight->SetIntensity((bUltraVisuals ? 5200.0f : 1500.0f) * ImpactLightStrength * Falloff);
        ImpactLight->SetRelativeLocation(FVector(
            ViewOrigin + static_cast<float>(ImpactLightAnchor.X) - Travel,
            ImpactLightAnchor.Y,
            ImpactLightAnchor.Z));
        ImpactLight->SetVisibility(ImpactLightT > 0.001f && bRunActive, true);
    }

    if (SparkInstances != nullptr && !SparkPositions.IsEmpty())
    {
        const int32 SparkCount = SparkPositions.Num();
        for (int32 Index = 0; Index < SparkCount; ++Index)
        {
            FTransform Transform(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector);
            if (SparkLives[Index] > 0.0f)
            {
                SparkLives[Index] -= DeltaSeconds;
                SparkVelocities[Index].Z -= 860.0f * DeltaSeconds;
                SparkVelocities[Index] *= 1.0f / (1.0f + 2.1f * DeltaSeconds);
                SparkPositions[Index] += SparkVelocities[Index] * DeltaSeconds;
                const float LifeFraction = FMath::Clamp(
                    SparkLives[Index] / FMath::Max(0.05f, SparkMaxLives[Index]), 0.0f, 1.0f);
                const float Scale = SparkSizes[Index] * (0.35f + 0.65f * LifeFraction) / 100.0f;
                const FVector Location(
                    ViewOrigin + static_cast<float>(SparkPositions[Index].X) - Travel,
                    SparkPositions[Index].Y,
                    SparkPositions[Index].Z);
                if (Location.X > 60.0f && Location.X < 9000.0f)
                {
                    Transform = FTransform(FQuat::Identity, Location, FVector(Scale));
                }
            }
            SparkInstances->UpdateInstanceTransform(
                Index, Transform, false, Index == SparkCount - 1, true);
        }
        SparkInstances->SetVisibility(bRunActive && !bEditorActive, true);
    }

    if (SpeedStreakInstances != nullptr && StreakLayout.Num() > 0)
    {
        const FVector2D WorldHalf = CurrentWorldHalfExtents();
        const bool bShowStreaks = bRunActive && !bEditorActive && !bComfortFx && SmoothedBoostAlpha > 0.03f;
        constexpr float StreakLoop = 5200.0f;
        for (int32 Index = 0; Index < StreakLayout.Num(); ++Index)
        {
            FTransform Transform(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector);
            if (bShowStreaks)
            {
                const FVector4& Layout = StreakLayout[Index];
                float Along = FMath::Fmod(Layout.Y * StreakLoop - Travel * 1.65f, StreakLoop);
                if (Along < 0.0f)
                {
                    Along += StreakLoop;
                }
                const float Length = (340.0f + 300.0f * Layout.W) * (0.5f + 0.5f * SmoothedBoostAlpha);
                const int32 Side = static_cast<int32>(Layout.X);
                const float Lateral = Layout.Z * 0.82f;
                FVector Location(ViewOrigin + Along, 0.0f, 0.0f);
                FVector Scale(Length / 100.0f, 0.035f, 0.035f);
                switch (Side)
                {
                case 0: Location.Y = Lateral * WorldHalf.X; Location.Z = -WorldHalf.Y + 6.0f; break;
                case 1: Location.Y = Lateral * WorldHalf.X; Location.Z = WorldHalf.Y - 6.0f; break;
                case 2: Location.Y = -WorldHalf.X + 6.0f; Location.Z = Lateral * WorldHalf.Y; break;
                default: Location.Y = WorldHalf.X - 6.0f; Location.Z = Lateral * WorldHalf.Y; break;
                }
                Transform = FTransform(FQuat::Identity, Location, Scale);
            }
            SpeedStreakInstances->UpdateInstanceTransform(
                Index, Transform, false, Index == StreakLayout.Num() - 1, true);
        }
        if (UMaterialInstanceDynamic* Dynamic = Cast<UMaterialInstanceDynamic>(SpeedStreakInstances->GetMaterial(0)))
        {
            Dynamic->SetVectorParameterValue(
                TEXT("Color"), StageNeon * (0.55f * SmoothedBoostAlpha));
        }
        SpeedStreakInstances->SetVisibility(bShowStreaks, true);
    }
}

void ARicocheyTunnelPawn::InitializeBallReflection()
{
    if (BallReflectionCapture == nullptr || BallReflectionTarget != nullptr)
    {
        return;
    }

    BallReflectionTarget = NewObject<UTextureRenderTargetCube>(this);
    BallReflectionTarget->ClearColor = FLinearColor(0.005f, 0.008f, 0.018f, 1.0f);
    BallReflectionTarget->bHDR = true;
    BallReflectionTarget->bForceLinearGamma = true;
    // La bille est quasiment parfaite (roughness 0.006) : elle n'utilise pas
    // de mip flou. Eviter leur generation retire un cout GPU inutile a chaque
    // rafraichissement des six faces.
    BallReflectionTarget->bAutoGenerateMips = false;
    BallReflectionTarget->MipsSamplerFilter = TextureFilter::TF_Trilinear;
    BallReflectionTarget->InitAutoFormat(BallReflectionResolution);
    BallReflectionTarget->UpdateResourceImmediate(true);
    BallReflectionCapture->TextureTarget = BallReflectionTarget;

    // La bille ne doit jamais photographier sa propre surface. Les balles
    // Multi partagent la meme cubemap et sont cachees elles aussi pour eviter
    // toute boucle de feedback dans le render target.
    if (BallMesh != nullptr)
    {
        BallReflectionCapture->HideComponent(BallMesh);
    }
    for (UStaticMeshComponent* ExtraMesh : ExtraBallMeshes)
    {
        if (ExtraMesh != nullptr)
        {
            BallReflectionCapture->HideComponent(ExtraMesh);
        }
    }
}

void ARicocheyTunnelPawn::UpdateBallReflection(
    const float DeltaSeconds,
    const FVector& BallLocation,
    const bool bVisible)
{
    if (!bVisible || BallReflectionCapture == nullptr || BallReflectionTarget == nullptr)
    {
        return;
    }
    // Au titre, une capture suffit : le decor ne voyage pas. En jeu, la sonde
    // suit la balle mais reste volontairement lente, car chaque capture cube
    // represente six vues. Le reflet se deforme toujours naturellement avec
    // ReflectionVectorWS entre deux mises a jour.
    if (!bRunActive && bBallReflectionCaptured)
    {
        return;
    }
    BallReflectionCaptureAccumulator += FMath::Max(0.0f, DeltaSeconds);
    const float Interval = bHighQualityRequested
        ? BallReflectionCaptureInterval
        : BallReflectionCaptureInterval * 2.0f;
    if (bBallReflectionCaptured && BallReflectionCaptureAccumulator < Interval)
    {
        return;
    }
    BallReflectionCaptureAccumulator = 0.0f;
    bBallReflectionCaptured = true;
    BallReflectionCapture->SetRelativeLocation(BallLocation);
    // Differe au prochain rendu principal : pas de stall synchrone de six
    // faces dans le tick de gameplay.
    BallReflectionCapture->CaptureSceneDeferred();
}

void ARicocheyTunnelPawn::UpdateMusic()
{
    if (MusicComponent == nullptr || MusicWave == nullptr)
    {
        return;
    }
    const bool bWantMusic = bMusicEnabled && bAudioEnabled;
    if (!bWantMusic)
    {
        if (MusicComponent->IsPlaying())
        {
            MusicComponent->Stop();
            MusicWave->ResetAudio();
        }
        return;
    }
    int32 Intensity = 0;
    if (bRunActive && !bEditorActive)
    {
        const FRicocheySimulationState& State = Simulation.GetState();
        Intensity = State.Lives <= 2 ? 3 : (CurrentInput.bBoost ? 2 : 1);
    }
    MusicIntensity = Intensity;
    const int32 BarSamplesPerChannel = FMath::RoundToInt(
        48000.0f * FRicocheySynthMusic::BeatsPerBar * 60.0f / FRicocheySynthMusic::BeatsPerMinute);
    const int32 BarBytes = BarSamplesPerChannel * 2 * static_cast<int32>(sizeof(int16));
    int32 Guard = 0;
    while (static_cast<int32>(MusicWave->GetAvailableAudioByteCount()) < BarBytes * 2 && Guard++ < 3)
    {
        // Composition stable : la graine n'evolue que toutes les 8 mesures,
        // la variation fine vient de BarIndex dans le sequenceur.
        const uint32 Seed = 0x52C07E1Fu + static_cast<uint32>(MusicBarIndex >> 3);
        const FRicocheyMusicBar Bar = FRicocheySynthMusic::BuildBar(Seed, MusicBarIndex, Intensity, true);
        if (Bar.Pcm.IsEmpty())
        {
            break;
        }
        MusicWave->QueueAudio(
            reinterpret_cast<const uint8*>(Bar.Pcm.GetData()),
            Bar.Pcm.Num() * sizeof(int16));
        ++MusicBarIndex;
    }
    if (!MusicComponent->IsPlaying())
    {
        MusicComponent->Play();
    }
    const float Duck = 1.0f - 0.45f * FMath::Clamp(MusicDuck, 0.0f, 1.0f);
    MusicComponent->SetVolumeMultiplier(0.58f * Duck * (bRunActive ? 1.0f : 0.85f));
}

void ARicocheyTunnelPawn::SetAudioEnabled(const bool bEnabled)
{
    if (bAudioEnabled == bEnabled)
    {
        return;
    }
    bAudioEnabled = bEnabled;
    if (!bAudioEnabled)
    {
        StopImpactAudioPool();
        if (MusicComponent != nullptr)
        {
            MusicComponent->Stop();
        }
        if (MusicWave != nullptr)
        {
            MusicWave->ResetAudio();
        }
    }
}

void ARicocheyTunnelPawn::SetMusicEnabled(const bool bEnabled)
{
    if (bMusicEnabled == bEnabled)
    {
        return;
    }
    bMusicEnabled = bEnabled;
    if (!bMusicEnabled)
    {
        if (MusicComponent != nullptr)
        {
            MusicComponent->Stop();
        }
        if (MusicWave != nullptr)
        {
            MusicWave->ResetAudio();
        }
    }
}

void ARicocheyTunnelPawn::PlayUiStinger(const ERicocheyStinger Kind)
{
    PlayStingerInternal(Kind);
}

void ARicocheyTunnelPawn::PlayStingerInternal(const ERicocheyStinger Kind)
{
    if (!bAudioEnabled || GetWorld() == nullptr)
    {
        return;
    }

    // Les evenements de jeu reprennent les recettes exactes du prototype
    // Godot. Le synthé musical Unreal reste reserve aux trois sons de menu.
    ERicocheyImpactSound OriginalSound = ERicocheyImpactSound::Perfect;
    bool bUseOriginalSound = true;
    switch (Kind)
    {
    case ERicocheyStinger::StageClear:
        OriginalSound = ERicocheyImpactSound::LevelUp;
        break;
    case ERicocheyStinger::GameOver:
        OriginalSound = ERicocheyImpactSound::GameOver;
        break;
    case ERicocheyStinger::LifeLost:
        OriginalSound = ERicocheyImpactSound::Lose;
        break;
    case ERicocheyStinger::ComboMilestone:
        OriginalSound = ERicocheyImpactSound::Perfect;
        break;
    default:
        bUseOriginalSound = false;
        break;
    }
    if (bUseOriginalSound)
    {
        PlaySurfaceImpact(OriginalSound, ActiveStageSurfaceToken, 1.0f);
        MusicDuck = FMath::Max(MusicDuck, 0.6f);
        return;
    }

    const uint32 Seed = 0x0BADB0B1u ^ static_cast<uint32>(Simulation.GetState().Tick);
    const FRicocheyMusicBar Stinger = FRicocheySynthMusic::BuildStinger(Kind, Seed, true);
    if (Stinger.Pcm.IsEmpty())
    {
        return;
    }
    USoundWaveProcedural* Wave = NewObject<USoundWaveProcedural>(this);
    Wave->SetSampleRate(Stinger.SampleRate);
    Wave->NumChannels = Stinger.NumChannels;
    Wave->Duration = Stinger.DurationSeconds();
    Wave->bLooping = false;
    Wave->QueueAudio(
        reinterpret_cast<const uint8*>(Stinger.Pcm.GetData()),
        Stinger.Pcm.Num() * sizeof(int16));
    UAudioComponent* Audio = NewObject<UAudioComponent>(this);
    Audio->bAutoActivate = false;
    Audio->bAutoDestroy = true;
    Audio->bStopWhenOwnerDestroyed = true;
    Audio->bAllowSpatialization = false;
    Audio->bIsUISound = true;
    Audio->SetupAttachment(SceneRoot);
    AddInstanceComponent(Audio);
    Audio->RegisterComponent();
    Audio->SetVolumeMultiplier(0.88f);
    Audio->SetSound(Wave);
    Audio->Play();
    if (Kind != ERicocheyStinger::UiClick
        && Kind != ERicocheyStinger::UiConfirm
        && Kind != ERicocheyStinger::UiBack)
    {
        MusicDuck = FMath::Max(MusicDuck, 0.6f);
    }
}

void ARicocheyTunnelPawn::SetLevelPieceDepthColor(
    UStaticMeshComponent* Component,
    const FLinearColor& BaseColor,
    const float FarScale,
    const float NearScale)
{
    const int32 Index = LevelPieces.IndexOfByKey(Component);
    if (LevelPieceBaseColors.IsValidIndex(Index) && LevelPieceDepthColorScales.IsValidIndex(Index))
    {
        LevelPieceBaseColors[Index] = BaseColor;
        LevelPieceDepthColorScales[Index] = FVector2D(FarScale, NearScale);
    }
}

void ARicocheyTunnelPawn::Tick(const float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (bRunActive && !bQaFreeze)
    {
        Simulation.SetWorldHalfExtents(CurrentWorldHalfExtents());
        CurrentInput.bGodMode = IsGodMode();
        if (bAutoPilot)
        {
            // Pilote honnete : le CERVEAU (visee des ouvertures, throttle
            // prudent) choisit la cible ; la raquette y court a vitesse
            // humaine plafonnee, jamais de teleportation, jamais de triche.
            static const FRicocheyStageData EmptyStage;
            const FRicocheyStageData& BrainStage = LevelPack.IsValidIndex(CurrentStageIndex)
                ? LevelPack.Stage(CurrentStageIndex)
                : EmptyStage;
            const FVector2D WorldHalf = CurrentWorldHalfExtents();
            FRicocheyBrainInput Brain = FRicocheyAutoPilotBrain::ComputeInput(
                Simulation.GetState(), BrainStage, WorldHalf, AutoPilotPaddle, DeltaSeconds);
#if !UE_BUILD_SHIPPING
            if (bAutoPilotSabotage)
            {
                // QA vitre : fuir la balle pour la rater a coup sur.
                Brain.PaddleX = -FMath::Clamp(static_cast<float>(Simulation.GetState().Ball.X), -1.0f, 1.0f);
                Brain.PaddleY = -FMath::Clamp(static_cast<float>(Simulation.GetState().Ball.Y), -1.0f, 1.0f);
                Brain.bBoost = false;
            }
            if (bAutoPilotJitter)
            {
                // Imprecision humaine : un biais de visee tire au sort, tenu
                // pendant un quart de seconde puis retire. Applique a la CIBLE,
                // pas a chaque tick — un bruit par tick se moyennerait a zero
                // et ne changerait rien au resultat.
                AutoPilotJitterAge += DeltaSeconds;
                if (AutoPilotJitterAge >= 0.25f)
                {
                    AutoPilotJitterAge = 0.0f;
                    AutoPilotJitterOffset.X = AutoPilotJitter.FRandRange(
                        -AutoPilotJitterAmplitude, AutoPilotJitterAmplitude);
                    AutoPilotJitterOffset.Y = AutoPilotJitter.FRandRange(
                        -AutoPilotJitterAmplitude, AutoPilotJitterAmplitude);
                }
                Brain.PaddleX = FMath::Clamp(
                    Brain.PaddleX + static_cast<float>(AutoPilotJitterOffset.X), -1.0f, 1.0f);
                Brain.PaddleY = FMath::Clamp(
                    Brain.PaddleY + static_cast<float>(AutoPilotJitterOffset.Y), -1.0f, 1.0f);
            }
            if (bAutoPilotHold)
            {
                // Bench statique : rallier sans jamais avancer -> la scene reste
                // celle d'UN stage, donc la queue de latence mesure le regime
                // permanent et non les transitions de stage.
                Brain.bAdvance = false;
                Brain.bBoost = false;
            }
#endif
            const float PaddleHalf = Simulation.GetEffectivePaddleHalf(WorldHalf);
            const float SpanX = FMath::Max(40.0f, WorldHalf.X - PaddleHalf);
            const float SpanY = FMath::Max(40.0f, WorldHalf.Y - PaddleHalf);
            const float StepX = FRicocheyAutoPilotBrain::HumanPaddleSpeed * DeltaSeconds / SpanX;
            const float StepY = FRicocheyAutoPilotBrain::HumanPaddleSpeed * DeltaSeconds / SpanY;
            AutoPilotPaddle.X += FMath::Clamp(Brain.PaddleX - AutoPilotPaddle.X, -StepX, StepX);
            AutoPilotPaddle.Y += FMath::Clamp(Brain.PaddleY - AutoPilotPaddle.Y, -StepY, StepY);
            AutoPilotPaddle.X = FMath::Clamp(AutoPilotPaddle.X, -1.0, 1.0);
            AutoPilotPaddle.Y = FMath::Clamp(AutoPilotPaddle.Y, -1.0, 1.0);
            CurrentInput.PaddleX = static_cast<float>(AutoPilotPaddle.X);
            CurrentInput.PaddleY = static_cast<float>(AutoPilotPaddle.Y);
            CurrentInput.bPaddleAbsolute = true;
            CurrentInput.bAdvance = Brain.bAdvance;
            CurrentInput.bBoost = Brain.bBoost;
#if !UE_BUILD_SHIPPING
            if ((Simulation.GetState().Tick % 97) == 0)  // 97 = premier : aucun alias possible sur un rallye periodique
            {
                const FRicocheySimulationState& DbgState = Simulation.GetState();
                UE_LOG(LogTemp, Display,
                    TEXT("RICOCHEY_BRAIN_DBG tick=%lld ball=(%.3f,%.3f) bvel=(%.3f,%.3f) depth=%.0f vz=%.0f target=(%.3f,%.3f) pad=(%.3f,%.3f) adv=%d travel=%.0f"),
                    DbgState.Tick,
                    static_cast<float>(DbgState.Ball.X), static_cast<float>(DbgState.Ball.Y),
                    static_cast<float>(DbgState.BallVelocity.X), static_cast<float>(DbgState.BallVelocity.Y),
                    DbgState.BallDepth, DbgState.BallDepthVelocity,
                    Brain.PaddleX, Brain.PaddleY,
                    static_cast<float>(AutoPilotPaddle.X), static_cast<float>(AutoPilotPaddle.Y),
                    Brain.bAdvance ? 1 : 0,
                    static_cast<float>(DbgState.Travel));
            }
#endif
        }
        FixedAccumulator = FMath::Min(FixedAccumulator + static_cast<double>(DeltaSeconds), 0.25);
        CurrentInput.bLaunch = bLaunchQueued;
        while (FixedAccumulator >= FRicocheySimulation::FixedDeltaSeconds)
        {
            // Hit-stop tick-exact : on consomme l'accumulateur sans avancer la
            // simulation, comme le gel en ticks de l'oracle (game.gd). La sim
            // reste deterministe tick a tick ; seul le rythme d'affichage change.
            if (HitStopTicks > 0)
            {
                --HitStopTicks;
                FixedAccumulator -= FRicocheySimulation::FixedDeltaSeconds;
                continue;
            }
            const FRicocheySimulationState Previous = Simulation.GetState();
            Simulation.StepFixed(CurrentInput);
            if (CurrentInput.bLaunch)
            {
                bLaunchQueued = false;
                CurrentInput.bLaunch = false;
            }
            const FRicocheySimulationState Current = Simulation.GetState();
            ProcessStageProgress(Previous, Current);
            FixedAccumulator -= FRicocheySimulation::FixedDeltaSeconds;
        }
        DrainedEvents.Reset();
        Simulation.DrainEvents(DrainedEvents);
        ImpactAudioThisFrame = 0;
        for (const FRicocheySimEventRecord& Event : DrainedEvents)
        {
#if !UE_BUILD_SHIPPING
            if (bAutoPilot)
            {
                switch (Event.Type)
                {
                case ERicocheySimEvent::PaddleMiss:
                    ++AutoPilotDeathsMiss;
                    UE_LOG(LogTemp, Display, TEXT("RICOCHEY_AUTOPILOT death=miss stage=%d lives=%d tick=%lld"),
                        Simulation.GetState().Stage + 1, Simulation.GetState().Lives, Simulation.GetState().Tick);
                    break;
                case ERicocheySimEvent::GateHit:
                    ++AutoPilotDeathsGate;
                    UE_LOG(LogTemp, Display, TEXT("RICOCHEY_AUTOPILOT hit=gate stage=%d lives=%d tick=%lld"),
                        Simulation.GetState().Stage + 1, Simulation.GetState().Lives, Simulation.GetState().Tick);
                    break;
                case ERicocheySimEvent::Timeout:
                    ++AutoPilotDeathsTimeout;
                    UE_LOG(LogTemp, Display, TEXT("RICOCHEY_AUTOPILOT death=timeout stage=%d lives=%d tick=%lld"),
                        Simulation.GetState().Stage + 1, Simulation.GetState().Lives, Simulation.GetState().Tick);
                    break;
                case ERicocheySimEvent::PaddleCatch:
                    ++AutoPilotCatches;
                    break;
                default:
                    break;
                }
            }
#endif
            ReactToSimEvent(Event);
        }
        // Vitre Shufflepuck (David 16/07) : chaque vie perdue FISSURE l'ecran
        // a l'endroit du drame et la fissure RESTE ; les vies recuperees
        // reparent les plus anciennes ; au game over la vitre casse (overlay).
        const int32 LivesNow = Simulation.GetState().Lives;
        if (GlassLivesCache >= 0 && LivesNow < GlassLivesCache)
        {
            FRicocheyGlassCrack Crack;
            Crack.Ball = LastDeathBallPos;
            Crack.Seed = static_cast<int32>(Simulation.GetState().Tick & 0x7fffffff);
            Crack.FlashT = 1.0f;
            GlassCracks.Add(Crack);
            bGlassCracksDirty = true;
            // GROS craquement de verre dedie (David : « gros bruit de grosse
            // vitre ») — synthese GlassCrack, plus de Break generique.
            PlaySurfaceImpact(ERicocheyImpactSound::GlassCrack, FName(TEXT("chrome_panels")), 1.0f);
        }
        GlassLivesCache = LivesNow;
        const int32 MaxCracks = FMath::Max(0, 5 - LivesNow);
        while (GlassCracks.Num() > MaxCracks)
        {
            GlassCracks.RemoveAt(0);
            bGlassCracksDirty = true;
        }
        for (FRicocheyGlassCrack& Crack : GlassCracks)
        {
            // Attaque tres courte (Codex) : le flash claque puis le reseau
            // de fissures reste fin, jamais neon en continu.
            Crack.FlashT = FMath::Max(0.0f, Crack.FlashT - DeltaSeconds / 0.14f);
        }
    }
    else if (!bEditorActive)
    {
        MenuTravel += DeltaSeconds * 52.0f;
        Simulation.ClearEvents();
    }
    UpdateMusic();
    ApplyVisualState(DeltaSeconds);
}

void ARicocheyTunnelPawn::SetRunActive(
    const bool bActive,
    const ERicocheyRunMode Mode,
    const int32 StartStage)
{
    bRunActive = bActive;
    bQaFreeze = false;
    bEditorActive = false;
    FixedAccumulator = 0.0;
    CurrentInput = FRicocheyInputFrame{};
    bLaunchQueued = false;
    CurrentMode = Mode;
    // Etat feel remis a neuf : aucun flash, gel ou tremblement ne survit a un
    // changement de run, et les captures QA demarrent toujours proprement.
    HitStopTicks = 0;
    ShakeT = 0.0f;
    ShakeAmplitude = 0.0f;
    ImpactFlashT = 0.0f;
    DangerFlashT = 0.0f;
    StageClearT = 0.0f;
    CatchPulseT = 0.0f;
    bLastCatchClutch = false;
    bLastCatchClean = false;
    ImpactLightT = 0.0f;
    MusicDuck = 0.0f;
    SmoothedBoostAlpha = 0.0f;
    PendingGameOverScore = -1;
    PendingVictoryScore = -1;
    bVictoryReached = false;
    PendingVibrations.Reset();
    GlassCracks.Reset();
    GlassLivesCache = -1;
    LastDeathBallPos = FVector2D::ZeroVector;
    bGlassCracksDirty = true;
    bGlassShatterPending = false;
    GlassShatterT = 0.0f;
    GlassBreakFlashT = 0.0f;
    bBallCrashPending = false;
    bBallCrashCrossed = false;
    BallCrashT = 0.0f;
    for (float& Life : SparkLives)
    {
        Life = 0.0f;
    }
    if (bActive)
    {
        // Le pack doit correspondre au mode AVANT tout clamp de stage : un run
        // Episode 2 sur le pack de l'Episode 1 serait un faux run.
        EnsurePackForMode(Mode);
        const FString Seed = Mode == ERicocheyRunMode::Daily ? TEXT("RICOCHEY-DAILY") : TEXT("RICOCHEY-RUN");
        Simulation.Reset(Seed, Mode);
        Simulation.SetWorldHalfExtents(CurrentWorldHalfExtents());
        CurrentStageIndex = LevelPack.Num() > 0 ? FMath::Clamp(StartStage, 0, LevelPack.Num() - 1) : 0;
        Simulation.ResetStage(CurrentStageIndex, false);
        ResetGateTraversalState();
        RebuildStageVisuals();
        PlaySurfaceImpact(ERicocheyImpactSound::Launch, ActiveStageSurfaceToken, 1.0f);
    }
    else
    {
        Simulation.ClearEvents();
    }
}

void ARicocheyTunnelPawn::EnsurePackForMode(const ERicocheyRunMode Mode)
{
    int32 Wanted = 1;
    switch (Mode)
    {
    case ERicocheyRunMode::Episode2: Wanted = 2; break;
    case ERicocheyRunMode::Episode3: Wanted = 3; break;
    default: Wanted = 1; break; // Infini/Daily restent sur le pack de base
    }
    if (Wanted == LoadedEpisode && LevelPack.Num() > 0)
    {
        return;
    }
    // L'Episode 1 garde son brouillon d'editeur ; les packs 2/3 sont fixes.
    const bool bLoaded = (Wanted == 1)
        ? LevelPack.LoadDraftOrBundled()
        : LevelPack.LoadBundledEpisode(Wanted);
    if (!bLoaded)
    {
        // Repli EXPLICITE : jamais de run sur un pack vide.
        UE_LOG(LogTemp, Error,
            TEXT("Ricochey: pack Episode %d introuvable, repli sur Episode 1"), Wanted);
        LevelPack.LoadDraftOrBundled();
        LoadedEpisode = 1;
        return;
    }
    LoadedEpisode = Wanted;
    UE_LOG(LogTemp, Display,
        TEXT("Ricochey: pack Episode %d charge (%d stages)"), Wanted, LevelPack.Num());
}

void ARicocheyTunnelPawn::SetPreviewMode(const ERicocheyRunMode Mode)
{
    if (bRunActive || bEditorActive || CurrentMode == Mode)
    {
        return;
    }
    CurrentMode = Mode;
    RebuildStageVisuals();
}

void ARicocheyTunnelPawn::SetPaddleInput(const float X, const float Y, const bool bAbsolute)
{
    CurrentInput.PaddleX = X;
    CurrentInput.PaddleY = Y;
    CurrentInput.bPaddleAbsolute = bAbsolute;
}

bool ARicocheyTunnelPawn::GetPaddleGrabZone(APlayerController* PC, FVector2D& OutCenterPx, float& OutRadiusPx) const
{
    if (PC == nullptr)
    {
        return false;
    }

    int32 ViewWidth = 0;
    int32 ViewHeight = 0;
    PC->GetViewportSize(ViewWidth, ViewHeight);
    if (ViewWidth <= 1 || ViewHeight <= 1)
    {
        return false;
    }

    if (CachedPaddleWorldHalf > 0.0f)
    {
        FVector2D CenterPx;
        FVector2D EdgeYPx;
        FVector2D EdgeZPx;
        const FVector EdgeYWorld =
            CachedPaddleWorldCenter + FVector(0.0f, CachedPaddleWorldHalf, 0.0f);
        const FVector EdgeZWorld =
            CachedPaddleWorldCenter + FVector(0.0f, 0.0f, CachedPaddleWorldHalf);
        if (PC->ProjectWorldLocationToScreen(CachedPaddleWorldCenter, CenterPx)
            && PC->ProjectWorldLocationToScreen(EdgeYWorld, EdgeYPx)
            && PC->ProjectWorldLocationToScreen(EdgeZWorld, EdgeZPx))
        {
            const float ProjectedRadius = FMath::Max(
                FVector2D::Distance(CenterPx, EdgeYPx),
                FVector2D::Distance(CenterPx, EdgeZPx));
            if (FMath::IsFinite(CenterPx.X)
                && FMath::IsFinite(CenterPx.Y)
                && FMath::IsFinite(ProjectedRadius)
                && ProjectedRadius > 1.0f)
            {
                OutCenterPx = CenterPx;
                OutRadiusPx = ProjectedRadius;
                return true;
            }
        }
    }

    // La projection peut etre indisponible pendant la toute premiere frame
    // Metal. Reconstituer alors exactement le plan de jeu normalise evite le
    // vieux fallback "toucher n'importe ou" qui recentrait la raquette.
    const FVector2D Paddle = Simulation.GetState().Paddle;
    if (LastWorldHalfWidth > 1.0f
        && LastWorldHalfHeight > 1.0f
        && CachedPaddleWorldHalf > 1.0f)
    {
        const float SpanX = FMath::Max(40.0f, LastWorldHalfWidth - CachedPaddleWorldHalf);
        const float SpanY = FMath::Max(40.0f, LastWorldHalfHeight - CachedPaddleWorldHalf);
        OutCenterPx = FVector2D(
            ViewWidth * (0.5f + 0.5f * Paddle.X * SpanX / LastWorldHalfWidth),
            ViewHeight * (0.5f - 0.5f * Paddle.Y * SpanY / LastWorldHalfHeight));
        OutRadiusPx = FMath::Max(
            CachedPaddleWorldHalf / LastWorldHalfWidth * ViewWidth * 0.5f,
            CachedPaddleWorldHalf / LastWorldHalfHeight * ViewHeight * 0.5f);
        return FMath::IsFinite(OutRadiusPx) && OutRadiusPx > 1.0f;
    }

    // Avant le premier rendu, la raquette neuve est au centre. La zone reste
    // locale et volontairement petite ; jamais de prise plein ecran.
    OutCenterPx = FVector2D(ViewWidth * 0.5f, ViewHeight * 0.5f);
    OutRadiusPx = FMath::Min(ViewWidth, ViewHeight) * 0.12f;
    return true;
}

void ARicocheyTunnelPawn::SetAdvancePressed(const bool bPressed)
{
    CurrentInput.bAdvance = bPressed;
}

void ARicocheyTunnelPawn::SetBoostPressed(const bool bPressed)
{
    CurrentInput.bBoost = bPressed;
    if (bPressed)
    {
        CurrentInput.bAdvance = true;
    }
}

void ARicocheyTunnelPawn::QueueLaunchTap()
{
    if (bRunActive)
    {
        bLaunchQueued = true;
    }
}

void ARicocheyTunnelPawn::SetColorAssist(const bool bEnabled)
{
    if (bColorAssist == bEnabled)
    {
        return;
    }
    bColorAssist = bEnabled;
    RebuildStageVisuals();
}

void ARicocheyTunnelPawn::SetHighQuality(const bool bEnabled)
{
    bHighQualityRequested = bEnabled;
    const bool bTargetUltra = bEnabled && FRicocheyPerformanceProfile::IsUltraHardware();
    const bool bVisualDensityChanged = bUltraVisuals != bTargetUltra;
    bUltraVisuals = bTargetUltra;

    BallMesh->SetCastShadow(bUltraVisuals);
    for (UStaticMeshComponent* Panel : TunnelShell)
    {
        Panel->SetCastShadow(bUltraVisuals);
    }
    Fog->SetVolumetricFog(bUltraVisuals);
    Fog->SetVolumetricFogScatteringDistribution(0.72f);
    Fog->SetVolumetricFogExtinctionScale(bUltraVisuals ? 0.10f : 0.04f);
    CyanLight->SetIntensity(bUltraVisuals ? 1800.0f : 520.0f);
    CyanLight->SetVolumetricScatteringIntensity(bUltraVisuals ? 0.12f : 0.0f);
    CyanLight->SetCastShadows(bUltraVisuals);
    MagentaLight->SetIntensity(bUltraVisuals ? 620.0f : 210.0f);
    MagentaLight->SetVolumetricScatteringIntensity(bUltraVisuals ? 0.05f : 0.0f);
    MagentaLight->SetCastShadows(bUltraVisuals);
    AccentLight->SetIntensity(bUltraVisuals ? 720.0f : 240.0f);
    AccentLight->SetVolumetricScatteringIntensity(bUltraVisuals ? 0.05f : 0.0f);
    AccentLight->SetCastShadows(bUltraVisuals);
    BallKeyLight->SetIntensity(bUltraVisuals ? 2700.0f : 1050.0f);
    BallRimLight->SetIntensity(bUltraVisuals ? 1550.0f : 600.0f);
    BallFillLight->SetIntensity(bUltraVisuals ? 950.0f : 380.0f);
    // Reapplique toujours ce choix apres le profil graphique : le profil Ultra
    // ne doit jamais rallumer bloom/lens flare si CONFORT est persiste.
    SetComfortFx(bComfortFx);
    if (bVisualDensityChanged)
    {
        RebuildStageVisuals();
    }
}

void ARicocheyTunnelPawn::SetComfortFx(const bool bEnabled)
{
    bComfortFx = bEnabled;
    PostProcess->Settings.BloomIntensity = bComfortFx ? 0.30f : (bUltraVisuals ? 0.66f : 0.54f);
    PostProcess->Settings.BloomThreshold = bComfortFx ? 1.04f : (bUltraVisuals ? 0.86f : 0.96f);
    PostProcess->Settings.LensFlareIntensity = bComfortFx ? 0.0f : (bUltraVisuals ? 0.10f : 0.0f);
    PostProcess->Settings.SceneFringeIntensity = 0.0f;
    PostProcess->Settings.VignetteIntensity = bComfortFx ? 0.04f : 0.06f;
    Camera->PostProcessSettings = PostProcess->Settings;
}

void ARicocheyTunnelPawn::SetCosmeticStyles(const int32 BallStyle, const int32 PaddleStyle)
{
    CosmeticBallStyle = FMath::Clamp(BallStyle, 0, 4);
    CosmeticPaddleStyle = FMath::Clamp(PaddleStyle, 0, 4);

    static const FLinearColor BallTints[] = {
        FLinearColor(0.47f, 0.59f, 0.86f), FLinearColor(0.90f, 0.74f, 0.35f),
        FLinearColor(0.67f, 0.47f, 0.27f), FLinearColor(0.59f, 0.86f, 0.92f),
        FLinearColor(0.75f, 0.43f, 0.94f)};
    static const float Roughness[] = {0.024f, 0.040f, 0.13f, 0.020f, 0.050f};
    const FLinearColor Chrome(0.96f, 0.97f, 1.0f);
    const FLinearColor BallColor = CosmeticBallStyle == 0
        ? Chrome
        : FMath::Lerp(Chrome, BallTints[CosmeticBallStyle], 0.46f);
    auto ApplyBallStyle = [this, &BallColor](UStaticMeshComponent* Mesh)
    {
        if (Mesh != nullptr)
        {
            if (UMaterialInstanceDynamic* Dynamic = Cast<UMaterialInstanceDynamic>(Mesh->GetMaterial(0)))
            {
                Dynamic->SetVectorParameterValue(TEXT("Color"), BallColor);
                Dynamic->SetVectorParameterValue(TEXT("Tint"), BallColor);
                Dynamic->SetScalarParameterValue(TEXT("Metallic"), 1.0f);
                Dynamic->SetScalarParameterValue(
                    TEXT("Roughness"),
                    FMath::Min(Roughness[CosmeticBallStyle], 0.012f));
                Dynamic->SetScalarParameterValue(TEXT("Specular"), 1.0f);
                Dynamic->SetScalarParameterValue(TEXT("AmbientEmission"), 0.0f);
                Dynamic->SetScalarParameterValue(TEXT("EdgeLift"), 0.004f);
                Dynamic->SetScalarParameterValue(TEXT("MirrorStrength"), 0.76f);
                if (BallReflectionTarget != nullptr)
                {
                    Dynamic->SetTextureParameterValue(TEXT("MirrorCube"), BallReflectionTarget);
                }
            }
        }
    };
    ApplyBallStyle(BallMesh);
    for (UStaticMeshComponent* ExtraMesh : ExtraBallMeshes)
    {
        ApplyBallStyle(ExtraMesh);
    }
    ApplyVisualState(0.0f);
}

void ARicocheyTunnelPawn::SetDifficulty(const int32 Difficulty)
{
    Simulation.SetDifficulty(Difficulty);
}

void ARicocheyTunnelPawn::SetStageForAdmin(const int32 StageIndex)
{
    if (LevelPack.Num() <= 0)
    {
        return;
    }
    CurrentStageIndex = FMath::Clamp(StageIndex, 0, LevelPack.Num() - 1);
    Simulation.ResetStage(CurrentStageIndex, false);
    ResetGateTraversalState();
    RebuildStageVisuals();
}

#if !UE_BUILD_SHIPPING
void ARicocheyTunnelPawn::SetQaCaptureState(
    const double Travel,
    const float BallDepth,
    const int32 Score,
    const float StageTime,
    const bool bFreeze)
{
    Simulation.SetQaState(Travel, BallDepth, Score, StageTime);
    bQaFreeze = bFreeze;
    ResetGateTraversalState();
    if (LevelPack.IsValidIndex(CurrentStageIndex))
    {
        const double AbsoluteBallDepth = Travel + BallDepth;
        const FRicocheyStageData& Stage = LevelPack.Stage(CurrentStageIndex);
        for (int32 GateIndex = 0; GateIndex < Stage.Gates.Num(); ++GateIndex)
        {
            const float Back = Stage.Gates[GateIndex].Z + FMath::Clamp(Stage.Gates[GateIndex].Thickness, 40.0f, 700.0f);
            if (AbsoluteBallDepth > Back + BallRadius)
            {
                GateTraversalStates[GateIndex] = GateAfter | GateScoredMask;
            }
        }
    }
    ApplyVisualState(0.0f);
}

void ARicocheyTunnelPawn::ConfigureQaEditorCaptureStage()
{
    if (!bEditorActive || !LevelPack.IsValidIndex(EditorStageIndex))
    {
        return;
    }
    if (!QaEditorOriginalStage.IsSet())
    {
        QaEditorOriginalStage = LevelPack.Stage(EditorStageIndex);
    }

    // Scène de démonstration utilisée par la version Godot finale pour sa
    // capture Atelier. Elle reste strictement en mémoire et sera restaurée
    // avant de quitter l'éditeur : aucun niveau officiel ni brouillon disque
    // n'est modifié par la QA.
    FRicocheyStageData Stage;
    Stage.Name = TEXT("EPISODE 1 · BROUILLON");
    Stage.Status = TEXT("brouillon");
    Stage.Span = 4200.0f;
    Stage.Theme.Hue = 0.56f;
    Stage.Theme.Saturation = 0.70f;
    Stage.Theme.ValueScale = 0.38f;
    Stage.Theme.Floor = TEXT("grid");
    Stage.Theme.Light = TEXT("normal");

    FRicocheyObstacleData Primary;
    Primary.Id = TEXT("o1");
    Primary.Z = 900.0f;
    Primary.Width = 300.0f;
    Primary.Height = 240.0f;
    Primary.Depth = 200.0f;
    Primary.bCube = true;
    Primary.Color = TEXT("ff5f46");
    Stage.Obstacles.Add(Primary);

    FRicocheyObstacleData Secondary;
    Secondary.Id = TEXT("o2");
    Secondary.Z = 1320.0f;
    Secondary.X = -210.0f;
    Secondary.Y = 180.0f;
    Secondary.Width = 230.0f;
    Secondary.Height = 230.0f;
    Secondary.Depth = 220.0f;
    Secondary.Shape = TEXT("sphere");
    Secondary.Color = TEXT("3fd0ff");
    Stage.Obstacles.Add(Secondary);

    FRicocheyGateData Gate;
    Gate.Id = TEXT("g1");
    Gate.Z = 1900.0f;
    Gate.Thickness = 180.0f;
    FRicocheyHoleData Hole;
    Hole.Width = 460.0f;
    Hole.Height = 380.0f;
    Gate.Holes.Add(Hole);
    Stage.Gates.Add(Gate);

    FRicocheyMagnetData Magnet;
    Magnet.Id = TEXT("m1");
    Magnet.Z = 620.0f;
    Magnet.Side = 1;
    // normalize_pack() derive exactement ces trois valeurs du side=1 dans
    // la version Godot de reference.
    Magnet.X = 360.0f;
    Magnet.RotationZ = -90.0f;
    Magnet.Thickness = 44.0f;
    Magnet.Reach = 400.0f;
    Magnet.Strength = 900.0f;
    Stage.Magnets.Add(Magnet);

    LevelPack.Stage(EditorStageIndex) = MoveTemp(Stage);
    EditorDepth = 900.0f;
    EditorTool = ERicocheyEditorTool::Select;
    SelectedEditorType = 1;
    SelectedEditorIndex = 0;
    SelectedEditorSubIndex = -1;
    bEditorDirty = false;
    RebuildStageVisuals();
    ApplyVisualState(0.0f);
}

void ARicocheyTunnelPawn::RestoreQaEditorCaptureStage()
{
    if (!QaEditorOriginalStage.IsSet() || !LevelPack.IsValidIndex(EditorStageIndex))
    {
        return;
    }
    LevelPack.Stage(EditorStageIndex) = MoveTemp(QaEditorOriginalStage.GetValue());
    QaEditorOriginalStage.Reset();
    EditorDepth = InitialEditorDepth(LevelPack.Stage(EditorStageIndex));
    SelectedEditorType = -1;
    SelectedEditorIndex = -1;
    SelectedEditorSubIndex = -1;
    bEditorDirty = false;
    RebuildStageVisuals();
}
#endif

void ARicocheyTunnelPawn::SetAutoPilot(const bool bEnabled)
{
    bAutoPilot = bEnabled;
    AutoPilotPaddle = FVector2D::ZeroVector;
#if !UE_BUILD_SHIPPING
    AutoPilotDeathsMiss = 0;
    AutoPilotDeathsGate = 0;
    AutoPilotDeathsTimeout = 0;
    AutoPilotGameOvers = 0;
    AutoPilotStagesCleared = 0;
    AutoPilotCatches = 0;
#endif
}

#if !UE_BUILD_SHIPPING
void ARicocheyTunnelPawn::LogAutoPilotSummary() const
{
    UE_LOG(LogTemp, Display,
        TEXT("RICOCHEY_AUTOPILOT_SUMMARY stage=%d catches=%d cleared=%d deaths_miss=%d gate_hits=%d deaths_timeout=%d gameovers=%d score=%d lives=%d"),
        Simulation.GetState().Stage + 1,
        AutoPilotCatches,
        AutoPilotStagesCleared,
        AutoPilotDeathsMiss,
        AutoPilotDeathsGate,
        AutoPilotDeathsTimeout,
        AutoPilotGameOvers,
        Simulation.GetState().Score,
        Simulation.GetState().Lives);
}
#endif

void ARicocheyTunnelPawn::SetEditorActive(const bool bActive)
{
    if (bEditorActive == bActive)
    {
        return;
    }
    bEditorActive = bActive;
    bRunActive = false;
    CurrentInput = FRicocheyInputFrame{};
    bLaunchQueued = false;
    if (bActive)
    {
        const int32 TargetStageIndex = FMath::Clamp(CurrentStageIndex, 0, FMath::Max(0, LevelPack.Num() - 1));
        SwitchEditorHistory(TargetStageIndex);
        EditorDepth = LevelPack.IsValidIndex(EditorStageIndex)
            ? InitialEditorDepth(LevelPack.Stage(EditorStageIndex)) : 900.0f;
        SelectedEditorType = -1;
        SelectedEditorIndex = -1;
        SelectedEditorSubIndex = -1;
    }
    RebuildStageVisuals();
}

void ARicocheyTunnelPawn::SetEditorTool(const ERicocheyEditorTool Tool)
{
    EditorTool = Tool;
    SelectedEditorType = -1;
    SelectedEditorIndex = -1;
    SelectedEditorSubIndex = -1;
}

void ARicocheyTunnelPawn::PushEditorUndo()
{
    if (!LevelPack.IsValidIndex(EditorStageIndex))
    {
        return;
    }
    EditorUndoStack.Add(LevelPack.Stage(EditorStageIndex));
    if (EditorUndoStack.Num() > 64)
    {
        EditorUndoStack.RemoveAt(0);
    }
    EditorRedoStack.Reset();
}

void ARicocheyTunnelPawn::SwitchEditorHistory(const int32 TargetStageIndex)
{
    if (TargetStageIndex == EditorStageIndex)
    {
        return;
    }
    EditorUndoHistory.Add(EditorStageIndex, MoveTemp(EditorUndoStack));
    EditorRedoHistory.Add(EditorStageIndex, MoveTemp(EditorRedoStack));
    EditorStageIndex = TargetStageIndex;
    if (TArray<FRicocheyStageData>* Undo = EditorUndoHistory.Find(EditorStageIndex))
    {
        EditorUndoStack = MoveTemp(*Undo);
        EditorUndoHistory.Remove(EditorStageIndex);
    }
    else
    {
        EditorUndoStack.Reset();
    }
    if (TArray<FRicocheyStageData>* Redo = EditorRedoHistory.Find(EditorStageIndex))
    {
        EditorRedoStack = MoveTemp(*Redo);
        EditorRedoHistory.Remove(EditorStageIndex);
    }
    else
    {
        EditorRedoStack.Reset();
    }
}

void ARicocheyTunnelPawn::SortEditorGates(FRicocheyStageData& Stage)
{
    FString SelectedGateId;
    if (SelectedEditorType == 0 && Stage.Gates.IsValidIndex(SelectedEditorIndex))
    {
        SelectedGateId = Stage.Gates[SelectedEditorIndex].Id;
    }
    Stage.Gates.StableSort([](const FRicocheyGateData& A, const FRicocheyGateData& B)
    {
        return A.Z < B.Z;
    });
    if (SelectedEditorType != 0)
    {
        return;
    }
    SelectedEditorIndex = Stage.Gates.IndexOfByPredicate([&SelectedGateId](const FRicocheyGateData& Gate)
    {
        return Gate.Id == SelectedGateId;
    });
    if (!Stage.Gates.IsValidIndex(SelectedEditorIndex))
    {
        SelectedEditorType = -1;
        SelectedEditorIndex = -1;
        SelectedEditorSubIndex = -1;
    }
}

void ARicocheyTunnelPawn::EditorUndo()
{
    if (!LevelPack.IsValidIndex(EditorStageIndex) || EditorUndoStack.IsEmpty())
    {
        return;
    }
    EditorRedoStack.Add(LevelPack.Stage(EditorStageIndex));
    LevelPack.Stage(EditorStageIndex) = EditorUndoStack.Pop();
    SelectedEditorType = -1;
    SelectedEditorIndex = -1;
    SelectedEditorSubIndex = -1;
    bEditorDirty = true;
    RebuildStageVisuals();
}

void ARicocheyTunnelPawn::EditorRedo()
{
    if (!LevelPack.IsValidIndex(EditorStageIndex) || EditorRedoStack.IsEmpty())
    {
        return;
    }
    EditorUndoStack.Add(LevelPack.Stage(EditorStageIndex));
    LevelPack.Stage(EditorStageIndex) = EditorRedoStack.Pop();
    SelectedEditorType = -1;
    SelectedEditorIndex = -1;
    SelectedEditorSubIndex = -1;
    bEditorDirty = true;
    RebuildStageVisuals();
}

bool ARicocheyTunnelPawn::EditorSave()
{
    const bool bSaved = LevelPack.SaveDraft();
    if (bSaved)
    {
        bEditorDirty = false;
    }
    return bSaved;
}

bool ARicocheyTunnelPawn::HasEditorSelection() const
{
    FRicocheyEditorSelectionSnapshot Snapshot;
    return GetEditorSelectionSnapshot(Snapshot);
}

bool ARicocheyTunnelPawn::GetEditorSelectionSnapshot(FRicocheyEditorSelectionSnapshot& OutSnapshot) const
{
    OutSnapshot = FRicocheyEditorSelectionSnapshot{};
    if (!LevelPack.IsValidIndex(EditorStageIndex) || SelectedEditorType < 0)
    {
        return false;
    }

    const FRicocheyStageData& Stage = LevelPack.Stage(EditorStageIndex);
    if (SelectedEditorType == 0 && Stage.Gates.IsValidIndex(SelectedEditorIndex))
    {
        const FRicocheyGateData& Item = Stage.Gates[SelectedEditorIndex];
        const FRicocheyHoleData* Hole = Item.Holes.IsValidIndex(SelectedEditorSubIndex)
            ? &Item.Holes[SelectedEditorSubIndex] : nullptr;
        OutSnapshot.Title = Hole != nullptr
            ? FString::Printf(TEXT("OUVERTURE %d/%d  %s"), SelectedEditorSubIndex + 1, Item.Holes.Num(), *Item.Id)
            : FString::Printf(TEXT("MUR  %s"), *Item.Id);
        OutSnapshot.X = Hole != nullptr ? Hole->X : 0.0f;
        OutSnapshot.Y = Hole != nullptr ? Hole->Y : 0.0f;
        OutSnapshot.Z = Item.Z;
        OutSnapshot.Width = Hole != nullptr ? Hole->Width : 0.0f;
        OutSnapshot.Height = Hole != nullptr ? Hole->Height : 0.0f;
        OutSnapshot.Depth = Item.Thickness;
        OutSnapshot.Rotation = Hole != nullptr ? Hole->Rotation : 0.0f;
        OutSnapshot.Shape = Hole != nullptr ? Hole->Shape : Item.Cover;
        OutSnapshot.bHasX = Hole != nullptr;
        OutSnapshot.bHasY = Hole != nullptr;
        OutSnapshot.bHasSize = Hole != nullptr;
        OutSnapshot.bHasDepth = true;
        OutSnapshot.bHasRotation = Hole != nullptr;
        OutSnapshot.bHasShape = Hole != nullptr;
        return true;
    }
    if (SelectedEditorType == 1 && Stage.Obstacles.IsValidIndex(SelectedEditorIndex))
    {
        const FRicocheyObstacleData& Item = Stage.Obstacles[SelectedEditorIndex];
        OutSnapshot.Title = FString::Printf(TEXT("OBSTACLE  %s"), *Item.Id);
        OutSnapshot.X = Item.X;
        OutSnapshot.Y = Item.Y;
        OutSnapshot.Z = Item.Z;
        OutSnapshot.Width = Item.Width;
        OutSnapshot.Height = Item.Height;
        OutSnapshot.Depth = Item.Depth;
        OutSnapshot.Rotation = Item.Angle;
        OutSnapshot.Shape = Item.Shape;
        OutSnapshot.bHasX = true;
        OutSnapshot.bHasY = true;
        OutSnapshot.bHasSize = true;
        OutSnapshot.bHasDepth = true;
        OutSnapshot.bHasRotation = true;
        OutSnapshot.bHasShape = true;
        OutSnapshot.bHasLock = true;
        OutSnapshot.bLocked = Item.bLocked;
        return true;
    }
    if (SelectedEditorType == 2 && Stage.PowerUps.IsValidIndex(SelectedEditorIndex))
    {
        const FRicocheyPowerUpData& Item = Stage.PowerUps[SelectedEditorIndex];
        OutSnapshot.Title = FString::Printf(TEXT("LOOT  %s"), *Item.Id);
        OutSnapshot.Shape = Item.Kind;
        OutSnapshot.X = Item.X;
        OutSnapshot.Y = Item.Y;
        OutSnapshot.Z = Item.Z;
        OutSnapshot.bHasX = true;
        OutSnapshot.bHasY = true;
        return true;
    }
    if (SelectedEditorType == 3 && Stage.Magnets.IsValidIndex(SelectedEditorIndex))
    {
        const FRicocheyMagnetData& Item = Stage.Magnets[SelectedEditorIndex];
        OutSnapshot.Title = FString::Printf(TEXT("AIMANT  %s"), *Item.Id);
        OutSnapshot.X = Item.X;
        OutSnapshot.Y = Item.Y;
        OutSnapshot.Z = Item.Z;
        OutSnapshot.Depth = Item.Thickness;
        OutSnapshot.Rotation = Item.RotationZ;
        OutSnapshot.bHasX = true;
        OutSnapshot.bHasY = true;
        OutSnapshot.bHasDepth = true;
        OutSnapshot.bHasRotation = true;
        OutSnapshot.bHasLock = true;
        OutSnapshot.bLocked = Item.bLocked;
        return true;
    }
    if (SelectedEditorType == 4 && Stage.Finishes.IsValidIndex(SelectedEditorIndex))
    {
        const FRicocheyFinishData& Item = Stage.Finishes[SelectedEditorIndex];
        OutSnapshot.Title = FString::Printf(TEXT("ARRIVEE  %s"), *Item.Id);
        OutSnapshot.Z = Item.Z;
        OutSnapshot.bHasLock = true;
        OutSnapshot.bLocked = Item.bLocked;
        return true;
    }
    return false;
}

void ARicocheyTunnelPawn::EditorAdjustSelection(const ERicocheyEditorAdjustment Adjustment)
{
    FRicocheyEditorSelectionSnapshot Snapshot;
    if (!GetEditorSelectionSnapshot(Snapshot) || !LevelPack.IsValidIndex(EditorStageIndex))
    {
        return;
    }

    const bool bSupported =
        ((Adjustment == ERicocheyEditorAdjustment::MoveXNegative || Adjustment == ERicocheyEditorAdjustment::MoveXPositive) && Snapshot.bHasX)
        || ((Adjustment == ERicocheyEditorAdjustment::MoveYNegative || Adjustment == ERicocheyEditorAdjustment::MoveYPositive) && Snapshot.bHasY)
        || Adjustment == ERicocheyEditorAdjustment::MoveZNegative
        || Adjustment == ERicocheyEditorAdjustment::MoveZPositive
        || ((Adjustment == ERicocheyEditorAdjustment::WidthNegative || Adjustment == ERicocheyEditorAdjustment::WidthPositive
            || Adjustment == ERicocheyEditorAdjustment::HeightNegative || Adjustment == ERicocheyEditorAdjustment::HeightPositive) && Snapshot.bHasSize)
        || ((Adjustment == ERicocheyEditorAdjustment::DepthNegative || Adjustment == ERicocheyEditorAdjustment::DepthPositive) && Snapshot.bHasDepth)
        || ((Adjustment == ERicocheyEditorAdjustment::RotationNegative || Adjustment == ERicocheyEditorAdjustment::RotationPositive) && Snapshot.bHasRotation)
        || (Adjustment == ERicocheyEditorAdjustment::CycleShape && Snapshot.bHasShape)
        || (Adjustment == ERicocheyEditorAdjustment::ToggleLock && Snapshot.bHasLock)
        || Adjustment == ERicocheyEditorAdjustment::Duplicate
        || Adjustment == ERicocheyEditorAdjustment::Delete;
    if (!bSupported)
    {
        return;
    }

    PushEditorUndo();
    FRicocheyStageData& Stage = LevelPack.Stage(EditorStageIndex);
    const FVector2D WorldHalf = CurrentWorldHalfExtents();
    const float MaximumZ = FMath::Max(120.0f, Stage.Span - 120.0f);
    const int32 Serial = Stage.Gates.Num() + Stage.Obstacles.Num() + Stage.PowerUps.Num()
        + Stage.Magnets.Num() + Stage.Finishes.Num() + 1;

    auto SelectedHole = [&]() -> FRicocheyHoleData*
    {
        if (SelectedEditorType == 0 && Stage.Gates.IsValidIndex(SelectedEditorIndex)
            && Stage.Gates[SelectedEditorIndex].Holes.IsValidIndex(SelectedEditorSubIndex))
        {
            return &Stage.Gates[SelectedEditorIndex].Holes[SelectedEditorSubIndex];
        }
        return nullptr;
    };

    auto SelectedX = [&]() -> float*
    {
        if (SelectedEditorType == 0 && Stage.Gates.IsValidIndex(SelectedEditorIndex))
        {
            return SelectedHole() != nullptr ? &SelectedHole()->X : nullptr;
        }
        if (SelectedEditorType == 1 && Stage.Obstacles.IsValidIndex(SelectedEditorIndex)) return &Stage.Obstacles[SelectedEditorIndex].X;
        if (SelectedEditorType == 2 && Stage.PowerUps.IsValidIndex(SelectedEditorIndex)) return &Stage.PowerUps[SelectedEditorIndex].X;
        if (SelectedEditorType == 3 && Stage.Magnets.IsValidIndex(SelectedEditorIndex)) return &Stage.Magnets[SelectedEditorIndex].X;
        return nullptr;
    };
    auto SelectedY = [&]() -> float*
    {
        if (SelectedEditorType == 0 && Stage.Gates.IsValidIndex(SelectedEditorIndex))
        {
            return SelectedHole() != nullptr ? &SelectedHole()->Y : nullptr;
        }
        if (SelectedEditorType == 1 && Stage.Obstacles.IsValidIndex(SelectedEditorIndex)) return &Stage.Obstacles[SelectedEditorIndex].Y;
        if (SelectedEditorType == 2 && Stage.PowerUps.IsValidIndex(SelectedEditorIndex)) return &Stage.PowerUps[SelectedEditorIndex].Y;
        if (SelectedEditorType == 3 && Stage.Magnets.IsValidIndex(SelectedEditorIndex)) return &Stage.Magnets[SelectedEditorIndex].Y;
        return nullptr;
    };
    auto SelectedZ = [&]() -> float*
    {
        if (SelectedEditorType == 0 && Stage.Gates.IsValidIndex(SelectedEditorIndex)) return &Stage.Gates[SelectedEditorIndex].Z;
        if (SelectedEditorType == 1 && Stage.Obstacles.IsValidIndex(SelectedEditorIndex)) return &Stage.Obstacles[SelectedEditorIndex].Z;
        if (SelectedEditorType == 2 && Stage.PowerUps.IsValidIndex(SelectedEditorIndex)) return &Stage.PowerUps[SelectedEditorIndex].Z;
        if (SelectedEditorType == 3 && Stage.Magnets.IsValidIndex(SelectedEditorIndex)) return &Stage.Magnets[SelectedEditorIndex].Z;
        if (SelectedEditorType == 4 && Stage.Finishes.IsValidIndex(SelectedEditorIndex)) return &Stage.Finishes[SelectedEditorIndex].Z;
        return nullptr;
    };
    auto SelectedWidth = [&]() -> float*
    {
        if (SelectedEditorType == 0 && Stage.Gates.IsValidIndex(SelectedEditorIndex))
        {
            return SelectedHole() != nullptr ? &SelectedHole()->Width : nullptr;
        }
        if (SelectedEditorType == 1 && Stage.Obstacles.IsValidIndex(SelectedEditorIndex)) return &Stage.Obstacles[SelectedEditorIndex].Width;
        return nullptr;
    };
    auto SelectedHeight = [&]() -> float*
    {
        if (SelectedEditorType == 0 && Stage.Gates.IsValidIndex(SelectedEditorIndex))
        {
            return SelectedHole() != nullptr ? &SelectedHole()->Height : nullptr;
        }
        if (SelectedEditorType == 1 && Stage.Obstacles.IsValidIndex(SelectedEditorIndex)) return &Stage.Obstacles[SelectedEditorIndex].Height;
        return nullptr;
    };
    auto SelectedDepth = [&]() -> float*
    {
        if (SelectedEditorType == 0 && Stage.Gates.IsValidIndex(SelectedEditorIndex)) return &Stage.Gates[SelectedEditorIndex].Thickness;
        if (SelectedEditorType == 1 && Stage.Obstacles.IsValidIndex(SelectedEditorIndex)) return &Stage.Obstacles[SelectedEditorIndex].Depth;
        if (SelectedEditorType == 3 && Stage.Magnets.IsValidIndex(SelectedEditorIndex)) return &Stage.Magnets[SelectedEditorIndex].Thickness;
        return nullptr;
    };
    auto SelectedRotation = [&]() -> float*
    {
        if (FRicocheyHoleData* Hole = SelectedHole()) return &Hole->Rotation;
        if (SelectedEditorType == 1 && Stage.Obstacles.IsValidIndex(SelectedEditorIndex)) return &Stage.Obstacles[SelectedEditorIndex].Angle;
        if (SelectedEditorType == 3 && Stage.Magnets.IsValidIndex(SelectedEditorIndex)) return &Stage.Magnets[SelectedEditorIndex].RotationZ;
        return nullptr;
    };

    bool bChanged = true;
    switch (Adjustment)
    {
    case ERicocheyEditorAdjustment::MoveXNegative:
    case ERicocheyEditorAdjustment::MoveXPositive:
        if (float* Value = SelectedX())
        {
            *Value = FMath::Clamp(*Value + (Adjustment == ERicocheyEditorAdjustment::MoveXPositive ? 20.0f : -20.0f), -WorldHalf.X + 20.0f, WorldHalf.X - 20.0f);
        }
        break;
    case ERicocheyEditorAdjustment::MoveYNegative:
    case ERicocheyEditorAdjustment::MoveYPositive:
        if (float* Value = SelectedY())
        {
            *Value = FMath::Clamp(*Value + (Adjustment == ERicocheyEditorAdjustment::MoveYPositive ? 20.0f : -20.0f), -WorldHalf.Y + 20.0f, WorldHalf.Y - 20.0f);
        }
        break;
    case ERicocheyEditorAdjustment::MoveZNegative:
    case ERicocheyEditorAdjustment::MoveZPositive:
        if (float* Value = SelectedZ())
        {
            *Value = FMath::Clamp(*Value + (Adjustment == ERicocheyEditorAdjustment::MoveZPositive ? 100.0f : -100.0f), 120.0f, MaximumZ);
            EditorDepth = *Value;
        }
        break;
    case ERicocheyEditorAdjustment::WidthNegative:
    case ERicocheyEditorAdjustment::WidthPositive:
        if (float* Value = SelectedWidth())
        {
            *Value = FMath::Clamp(*Value + (Adjustment == ERicocheyEditorAdjustment::WidthPositive ? 20.0f : -20.0f), 60.0f, WorldHalf.X * 2.0f);
        }
        break;
    case ERicocheyEditorAdjustment::HeightNegative:
    case ERicocheyEditorAdjustment::HeightPositive:
        if (float* Value = SelectedHeight())
        {
            *Value = FMath::Clamp(*Value + (Adjustment == ERicocheyEditorAdjustment::HeightPositive ? 20.0f : -20.0f), 60.0f, WorldHalf.Y * 2.0f);
        }
        break;
    case ERicocheyEditorAdjustment::DepthNegative:
    case ERicocheyEditorAdjustment::DepthPositive:
        if (float* Value = SelectedDepth())
        {
            *Value = FMath::Clamp(*Value + (Adjustment == ERicocheyEditorAdjustment::DepthPositive ? 20.0f : -20.0f), 20.0f, 900.0f);
        }
        break;
    case ERicocheyEditorAdjustment::RotationNegative:
    case ERicocheyEditorAdjustment::RotationPositive:
        if (float* Value = SelectedRotation())
        {
            *Value = FMath::UnwindDegrees(*Value + (Adjustment == ERicocheyEditorAdjustment::RotationPositive ? 5.0f : -5.0f));
        }
        break;
    case ERicocheyEditorAdjustment::CycleShape:
        if (FRicocheyHoleData* Hole = SelectedHole())
        {
            static const TCHAR* Shapes[] = {TEXT("rect"), TEXT("round"), TEXT("triangle"), TEXT("losange")};
            FString& Shape = Hole->Shape;
            int32 Index = 0;
            while (Index < UE_ARRAY_COUNT(Shapes) && !Shape.Equals(Shapes[Index], ESearchCase::IgnoreCase)) ++Index;
            Shape = Shapes[(Index + 1) % UE_ARRAY_COUNT(Shapes)];
        }
        else if (SelectedEditorType == 1 && Stage.Obstacles.IsValidIndex(SelectedEditorIndex))
        {
            FRicocheyObstacleData& Item = Stage.Obstacles[SelectedEditorIndex];
            Item.Shape = Item.Shape.Equals(TEXT("sphere"), ESearchCase::IgnoreCase) ? TEXT("box") : TEXT("sphere");
            Item.bCube = !Item.Shape.Equals(TEXT("sphere"), ESearchCase::IgnoreCase);
        }
        break;
    case ERicocheyEditorAdjustment::ToggleLock:
        if (SelectedEditorType == 1 && Stage.Obstacles.IsValidIndex(SelectedEditorIndex)) Stage.Obstacles[SelectedEditorIndex].bLocked = !Stage.Obstacles[SelectedEditorIndex].bLocked;
        else if (SelectedEditorType == 3 && Stage.Magnets.IsValidIndex(SelectedEditorIndex)) Stage.Magnets[SelectedEditorIndex].bLocked = !Stage.Magnets[SelectedEditorIndex].bLocked;
        else if (SelectedEditorType == 4 && Stage.Finishes.IsValidIndex(SelectedEditorIndex)) Stage.Finishes[SelectedEditorIndex].bLocked = !Stage.Finishes[SelectedEditorIndex].bLocked;
        break;
    case ERicocheyEditorAdjustment::Duplicate:
        if (SelectedEditorType == 0 && Stage.Gates.IsValidIndex(SelectedEditorIndex))
        {
            FRicocheyGateData& Gate = Stage.Gates[SelectedEditorIndex];
            if (Gate.Holes.IsValidIndex(SelectedEditorSubIndex))
            {
                FRicocheyHoleData Hole = Gate.Holes[SelectedEditorSubIndex];
                Hole.X = FMath::Clamp(Hole.X + 40.0f, -WorldHalf.X + 20.0f, WorldHalf.X - 20.0f);
                Hole.Y = FMath::Clamp(Hole.Y + 40.0f, -WorldHalf.Y + 20.0f, WorldHalf.Y - 20.0f);
                SelectedEditorSubIndex = Gate.Holes.Add(MoveTemp(Hole));
            }
            else
            {
                FRicocheyGateData Item = Gate;
                Item.Id = FString::Printf(TEXT("%s_copy_%d"), *Item.Id, Serial);
                Item.Z = FMath::Clamp(Item.Z + 240.0f, 120.0f, MaximumZ);
                SelectedEditorIndex = Stage.Gates.Add(MoveTemp(Item));
                SelectedEditorSubIndex = -1;
            }
        }
        else if (SelectedEditorType == 1 && Stage.Obstacles.IsValidIndex(SelectedEditorIndex))
        {
            FRicocheyObstacleData Item = Stage.Obstacles[SelectedEditorIndex];
            Item.Id = FString::Printf(TEXT("%s_copy_%d"), *Item.Id, Serial);
            Item.Z = FMath::Clamp(Item.Z + 240.0f, 120.0f, MaximumZ);
            SelectedEditorIndex = Stage.Obstacles.Add(MoveTemp(Item));
            SelectedEditorSubIndex = -1;
        }
        else if (SelectedEditorType == 2 && Stage.PowerUps.IsValidIndex(SelectedEditorIndex))
        {
            FRicocheyPowerUpData Item = Stage.PowerUps[SelectedEditorIndex];
            Item.Id = FString::Printf(TEXT("%s_copy_%d"), *Item.Id, Serial);
            Item.Z = FMath::Clamp(Item.Z + 240.0f, 120.0f, MaximumZ);
            SelectedEditorIndex = Stage.PowerUps.Add(MoveTemp(Item));
            SelectedEditorSubIndex = -1;
        }
        else if (SelectedEditorType == 3 && Stage.Magnets.IsValidIndex(SelectedEditorIndex))
        {
            FRicocheyMagnetData Item = Stage.Magnets[SelectedEditorIndex];
            Item.Id = FString::Printf(TEXT("%s_copy_%d"), *Item.Id, Serial);
            Item.Z = FMath::Clamp(Item.Z + 240.0f, 120.0f, MaximumZ);
            SelectedEditorIndex = Stage.Magnets.Add(MoveTemp(Item));
            SelectedEditorSubIndex = -1;
        }
        else if (SelectedEditorType == 4 && Stage.Finishes.IsValidIndex(SelectedEditorIndex))
        {
            FRicocheyFinishData Item = Stage.Finishes[SelectedEditorIndex];
            Item.Id = FString::Printf(TEXT("%s_copy_%d"), *Item.Id, Serial);
            Item.Z = FMath::Clamp(Item.Z + 240.0f, 120.0f, MaximumZ);
            SelectedEditorIndex = Stage.Finishes.Add(MoveTemp(Item));
            SelectedEditorSubIndex = -1;
        }
        if (float* Value = SelectedZ()) EditorDepth = *Value;
        break;
    case ERicocheyEditorAdjustment::Delete:
        if (SelectedEditorType == 0 && Stage.Gates.IsValidIndex(SelectedEditorIndex))
        {
            FRicocheyGateData& Gate = Stage.Gates[SelectedEditorIndex];
            if (Gate.Holes.IsValidIndex(SelectedEditorSubIndex)) Gate.Holes.RemoveAt(SelectedEditorSubIndex);
            else Stage.Gates.RemoveAt(SelectedEditorIndex);
        }
        else if (SelectedEditorType == 1 && Stage.Obstacles.IsValidIndex(SelectedEditorIndex)) Stage.Obstacles.RemoveAt(SelectedEditorIndex);
        else if (SelectedEditorType == 2 && Stage.PowerUps.IsValidIndex(SelectedEditorIndex)) Stage.PowerUps.RemoveAt(SelectedEditorIndex);
        else if (SelectedEditorType == 3 && Stage.Magnets.IsValidIndex(SelectedEditorIndex)) Stage.Magnets.RemoveAt(SelectedEditorIndex);
        else if (SelectedEditorType == 4 && Stage.Finishes.IsValidIndex(SelectedEditorIndex)) Stage.Finishes.RemoveAt(SelectedEditorIndex);
        SelectedEditorType = -1;
        SelectedEditorIndex = -1;
        SelectedEditorSubIndex = -1;
        break;
    default:
        bChanged = false;
        break;
    }

    if (!bChanged)
    {
        EditorUndoStack.Pop();
        return;
    }
    Stage.Status = TEXT("brouillon");
    FRicocheyLevelPack::ApplyPassageComfort(Stage);
    SortEditorGates(Stage);
    bEditorDirty = true;
    RebuildStageVisuals();
}

FString ARicocheyTunnelPawn::GetEditorSelectionDescription() const
{
    if (!LevelPack.IsValidIndex(EditorStageIndex) || SelectedEditorType < 0)
    {
        return TEXT("Aucune selection | touchez un objet, puis sa destination");
    }
    const FRicocheyStageData& Stage = LevelPack.Stage(EditorStageIndex);
    if (SelectedEditorType == 0 && Stage.Gates.IsValidIndex(SelectedEditorIndex))
    {
        const FRicocheyGateData& Gate = Stage.Gates[SelectedEditorIndex];
        if (Gate.Holes.IsValidIndex(SelectedEditorSubIndex))
        {
            return FString::Printf(TEXT("Ouverture %d/%d · mur %s | z %.0f"),
                SelectedEditorSubIndex + 1, Gate.Holes.Num(), *Gate.Id, Gate.Z);
        }
        return FString::Printf(TEXT("Mur %s | z %.0f"), *Gate.Id, Gate.Z);
    }
    if (SelectedEditorType == 1 && Stage.Obstacles.IsValidIndex(SelectedEditorIndex))
    {
        return FString::Printf(TEXT("Obstacle %s | z %.0f"), *Stage.Obstacles[SelectedEditorIndex].Id, Stage.Obstacles[SelectedEditorIndex].Z);
    }
    if (SelectedEditorType == 2 && Stage.PowerUps.IsValidIndex(SelectedEditorIndex))
    {
        return FString::Printf(TEXT("Loot %s | z %.0f"), *Stage.PowerUps[SelectedEditorIndex].Id, Stage.PowerUps[SelectedEditorIndex].Z);
    }
    if (SelectedEditorType == 3 && Stage.Magnets.IsValidIndex(SelectedEditorIndex))
    {
        return FString::Printf(TEXT("Aimant %s | z %.0f"), *Stage.Magnets[SelectedEditorIndex].Id, Stage.Magnets[SelectedEditorIndex].Z);
    }
    if (SelectedEditorType == 4 && Stage.Finishes.IsValidIndex(SelectedEditorIndex))
    {
        return FString::Printf(TEXT("Arrivee %s | z %.0f"), *Stage.Finishes[SelectedEditorIndex].Id, Stage.Finishes[SelectedEditorIndex].Z);
    }
    return TEXT("Selection invalide");
}

void ARicocheyTunnelPawn::StepEditorStage(const int32 Delta)
{
    if (LevelPack.Num() <= 0)
    {
        return;
    }
    SwitchEditorHistory(FMath::Clamp(EditorStageIndex + Delta, 0, LevelPack.Num() - 1));
    CurrentStageIndex = EditorStageIndex;
    EditorDepth = InitialEditorDepth(LevelPack.Stage(EditorStageIndex));
    SelectedEditorType = -1;
    SelectedEditorIndex = -1;
    SelectedEditorSubIndex = -1;
    RebuildStageVisuals();
}

void ARicocheyTunnelPawn::StepEditorDepth(const float Delta)
{
    if (!LevelPack.IsValidIndex(EditorStageIndex))
    {
        return;
    }
    EditorDepth = FMath::Clamp(EditorDepth + Delta, 300.0f, LevelPack.Stage(EditorStageIndex).Span - 200.0f);
}

void ARicocheyTunnelPawn::EditorInteract(const FVector2D& NormalizedPosition)
{
    if (!bEditorActive || !LevelPack.IsValidIndex(EditorStageIndex))
    {
        return;
    }
    const FVector2D WorldHalf = CurrentWorldHalfExtents();
    const float XLimit = FMath::Max(40.0f, WorldHalf.X - 40.0f);
    const float YLimit = FMath::Max(40.0f, WorldHalf.Y - 40.0f);
    const float X = FMath::Clamp((NormalizedPosition.X - 0.5f) * XLimit * 2.0f, -XLimit, XLimit);
    const float Y = FMath::Clamp((NormalizedPosition.Y - 0.5f) * YLimit * 2.0f, -YLimit, YLimit);
    FRicocheyStageData& Stage = LevelPack.Stage(EditorStageIndex);
    if (EditorTool == ERicocheyEditorTool::Select)
    {
        if (SelectedEditorType >= 0)
        {
            PushEditorUndo();
            if (SelectedEditorType == 0 && Stage.Gates.IsValidIndex(SelectedEditorIndex))
            {
                FRicocheyGateData& Item = Stage.Gates[SelectedEditorIndex];
                Item.Z = EditorDepth;
                if (Item.Holes.IsValidIndex(SelectedEditorSubIndex))
                {
                    Item.Holes[SelectedEditorSubIndex].X = X;
                    Item.Holes[SelectedEditorSubIndex].Y = Y;
                }
                else
                {
                    Item.X = X;
                    Item.Y = Y;
                }
            }
            else if (SelectedEditorType == 1 && Stage.Obstacles.IsValidIndex(SelectedEditorIndex))
            {
                FRicocheyObstacleData& Item = Stage.Obstacles[SelectedEditorIndex];
                Item.Z = EditorDepth;
                Item.X = X;
                Item.Y = Y;
                Item.X2 = X;
                Item.Y2 = Y;
            }
            else if (SelectedEditorType == 2 && Stage.PowerUps.IsValidIndex(SelectedEditorIndex))
            {
                FRicocheyPowerUpData& Item = Stage.PowerUps[SelectedEditorIndex];
                Item.Z = EditorDepth;
                Item.X = X;
                Item.Y = Y;
            }
            else if (SelectedEditorType == 3 && Stage.Magnets.IsValidIndex(SelectedEditorIndex))
            {
                FRicocheyMagnetData& Item = Stage.Magnets[SelectedEditorIndex];
                Item.Z = EditorDepth;
                Item.X = X;
                Item.Y = Y;
            }
            else if (SelectedEditorType == 4 && Stage.Finishes.IsValidIndex(SelectedEditorIndex))
            {
                Stage.Finishes[SelectedEditorIndex].Z = EditorDepth;
            }
            bEditorDirty = true;
            FRicocheyLevelPack::ApplyPassageComfort(Stage);
            SortEditorGates(Stage);
            RebuildStageVisuals();
        }
        else
        {
            SelectNearestEditorItem(X, Y);
            RebuildStageVisuals();
        }
        return;
    }
    if (EditorTool == ERicocheyEditorTool::Eraser)
    {
        PushEditorUndo();
        DeleteNearestEditorItem(X, Y);
        bEditorDirty = true;
        RebuildStageVisuals();
        return;
    }

    PushEditorUndo();
    const int32 Serial = Stage.Gates.Num() + Stage.Obstacles.Num() + Stage.PowerUps.Num()
        + Stage.Magnets.Num() + Stage.Finishes.Num();
    if (EditorTool == ERicocheyEditorTool::Cube)
    {
        FRicocheyObstacleData Item;
        Item.Id = FString::Printf(TEXT("edit_o_%d"), Serial);
        Item.Z = EditorDepth;
        Item.X = X;
        Item.Y = Y;
        Item.X2 = X;
        Item.Y2 = Y;
        Item.Width = 170.0f;
        Item.Height = 170.0f;
        Item.Depth = 220.0f;
        Item.bCube = true;
        Item.Color = TEXT("ffd23f");
        Stage.Obstacles.Add(MoveTemp(Item));
    }
    else if (EditorTool == ERicocheyEditorTool::Wall || EditorTool == ERicocheyEditorTool::Opening)
    {
        if (EditorTool == ERicocheyEditorTool::Opening)
        {
            FRicocheyHoleData Hole;
            Hole.X = X;
            Hole.Y = Y;
            Hole.Width = 420.0f;
            Hole.Height = 420.0f;
            int32 WallIndex = INDEX_NONE;
            float BestDepth = 241.0f;
            for (int32 Index = 0; Index < Stage.Gates.Num(); ++Index)
            {
                const float DepthDistance = FMath::Abs(Stage.Gates[Index].Z - EditorDepth);
                if (Stage.Gates[Index].Holes.Num() < 4 && DepthDistance < BestDepth)
                {
                    BestDepth = DepthDistance;
                    WallIndex = Index;
                }
            }
            if (WallIndex != INDEX_NONE)
            {
                SelectedEditorType = 0;
                SelectedEditorIndex = WallIndex;
                SelectedEditorSubIndex = Stage.Gates[WallIndex].Holes.Add(Hole);
            }
            else
            {
                FRicocheyGateData Item;
                Item.Id = FString::Printf(TEXT("edit_g_%d"), Serial);
                Item.Z = EditorDepth;
                Item.Thickness = 180.0f;
                Item.Color = TEXT("45e6e6");
                Item.Holes.Add(Hole);
                SelectedEditorType = 0;
                SelectedEditorIndex = Stage.Gates.Add(MoveTemp(Item));
                SelectedEditorSubIndex = 0;
            }
        }
        else
        {
            FRicocheyGateData Item;
            Item.Id = FString::Printf(TEXT("edit_g_%d"), Serial);
            Item.Z = EditorDepth;
            Item.Thickness = 180.0f;
            Item.Color = TEXT("ff6548");
            Stage.Gates.Add(MoveTemp(Item));
        }
    }
    else if (EditorTool == ERicocheyEditorTool::Loot)
    {
        FRicocheyPowerUpData Item;
        Item.Id = FString::Printf(TEXT("edit_p_%d"), Serial);
        Item.Z = EditorDepth;
        Item.X = X;
        Item.Y = Y;
        Item.Kind = TEXT("life");
        Stage.PowerUps.Add(MoveTemp(Item));
    }
    else if (EditorTool == ERicocheyEditorTool::Magnet)
    {
        FRicocheyMagnetData Item;
        Item.Id = FString::Printf(TEXT("edit_m_%d"), Serial);
        Item.Z = EditorDepth;
        Item.X = X;
        Item.Y = Y;
        Stage.Magnets.Add(MoveTemp(Item));
    }
    else if (EditorTool == ERicocheyEditorTool::Finish)
    {
        FRicocheyFinishData Item;
        Item.Id = FString::Printf(TEXT("edit_f_%d"), Serial);
        Item.Z = EditorDepth;
        Stage.Finishes.Add(MoveTemp(Item));
    }
    FRicocheyLevelPack::ApplyPassageComfort(Stage);
    SortEditorGates(Stage);
    bEditorDirty = true;
    RebuildStageVisuals();
}

void ARicocheyTunnelPawn::SelectNearestEditorItem(const float X, const float Y)
{
    SelectedEditorType = -1;
    SelectedEditorIndex = -1;
    SelectedEditorSubIndex = -1;
    if (!LevelPack.IsValidIndex(EditorStageIndex))
    {
        return;
    }
    const FRicocheyStageData& Stage = LevelPack.Stage(EditorStageIndex);
    float Best = TNumericLimits<float>::Max();
    auto Consider = [&](const int32 Type, const int32 Index, const int32 SubIndex,
        const float ItemX, const float ItemY, const float Z)
    {
        const float Distance = FVector(ItemX - X, ItemY - Y, (Z - EditorDepth) * 0.22f).SizeSquared();
        if (Distance < Best)
        {
            Best = Distance;
            SelectedEditorType = Type;
            SelectedEditorIndex = Index;
            SelectedEditorSubIndex = SubIndex;
        }
    };
    for (int32 Index = 0; Index < Stage.Gates.Num(); ++Index)
    {
        const FRicocheyGateData& Item = Stage.Gates[Index];
        if (Item.Holes.IsEmpty())
        {
            Consider(0, Index, -1, Item.X, Item.Y, Item.Z);
        }
        else
        {
            for (int32 HoleIndex = 0; HoleIndex < Item.Holes.Num(); ++HoleIndex)
            {
                const FRicocheyHoleData& Hole = Item.Holes[HoleIndex];
                Consider(0, Index, HoleIndex, Hole.X, Hole.Y, Item.Z);
            }
        }
    }
    for (int32 Index = 0; Index < Stage.Obstacles.Num(); ++Index)
    {
        const FRicocheyObstacleData& Item = Stage.Obstacles[Index];
        Consider(1, Index, -1, Item.X, Item.Y, Item.Z);
    }
    for (int32 Index = 0; Index < Stage.PowerUps.Num(); ++Index)
    {
        const FRicocheyPowerUpData& Item = Stage.PowerUps[Index];
        Consider(2, Index, -1, Item.X, Item.Y, Item.Z);
    }
    for (int32 Index = 0; Index < Stage.Magnets.Num(); ++Index)
    {
        const FRicocheyMagnetData& Item = Stage.Magnets[Index];
        Consider(3, Index, -1, Item.X, Item.Y, Item.Z);
    }
    for (int32 Index = 0; Index < Stage.Finishes.Num(); ++Index)
    {
        Consider(4, Index, -1, 0.0f, 0.0f, Stage.Finishes[Index].Z);
    }
    if (Best > FMath::Square(320.0f))
    {
        SelectedEditorType = -1;
        SelectedEditorIndex = -1;
        SelectedEditorSubIndex = -1;
    }
}

void ARicocheyTunnelPawn::DeleteNearestEditorItem(const float X, const float Y)
{
    SelectNearestEditorItem(X, Y);
    if (!LevelPack.IsValidIndex(EditorStageIndex))
    {
        return;
    }
    FRicocheyStageData& Stage = LevelPack.Stage(EditorStageIndex);
    if (SelectedEditorType == 0 && Stage.Gates.IsValidIndex(SelectedEditorIndex))
    {
        FRicocheyGateData& Gate = Stage.Gates[SelectedEditorIndex];
        if (Gate.Holes.IsValidIndex(SelectedEditorSubIndex)) Gate.Holes.RemoveAt(SelectedEditorSubIndex);
        else Stage.Gates.RemoveAt(SelectedEditorIndex);
    }
    else if (SelectedEditorType == 1 && Stage.Obstacles.IsValidIndex(SelectedEditorIndex))
    {
        Stage.Obstacles.RemoveAt(SelectedEditorIndex);
    }
    else if (SelectedEditorType == 2 && Stage.PowerUps.IsValidIndex(SelectedEditorIndex))
    {
        Stage.PowerUps.RemoveAt(SelectedEditorIndex);
    }
    else if (SelectedEditorType == 3 && Stage.Magnets.IsValidIndex(SelectedEditorIndex))
    {
        Stage.Magnets.RemoveAt(SelectedEditorIndex);
    }
    else if (SelectedEditorType == 4 && Stage.Finishes.IsValidIndex(SelectedEditorIndex))
    {
        Stage.Finishes.RemoveAt(SelectedEditorIndex);
    }
    SelectedEditorType = -1;
    SelectedEditorIndex = -1;
    SelectedEditorSubIndex = -1;
}

void ARicocheyTunnelPawn::ClearStageVisuals()
{
    ++VisualGeneration;
    for (UStaticMeshComponent* Piece : LevelPieces)
    {
        if (Piece != nullptr)
        {
            Piece->DestroyComponent();
        }
    }
    LevelPieces.Reset();
    LevelPieceDepths.Reset();
    LevelPieceOffsets.Reset();
    LevelPieceObstacleIndices.Reset();
    LevelPiecePowerUpIndices.Reset();
    LevelPieceBaseColors.Reset();
    LevelPieceDepthColorScales.Reset();
    LevelPieceSlots.Reset();
    CorridorSections.Reset();
    ActiveBuildSlot = 0;
    for (UProceduralMeshComponent* GateWall : GateWallMeshes)
    {
        if (GateWall != nullptr)
        {
            GateWall->DestroyComponent();
        }
    }
    for (UInstancedStaticMeshComponent* GateOutline : GateOutlineInstances)
    {
        if (GateOutline != nullptr)
        {
            GateOutline->DestroyComponent();
        }
    }
    GateWallMeshes.Reset();
    GateOutlineInstances.Reset();
    GateFillBaseColors.Reset();
    GateOutlineBaseColors.Reset();
    GateFillDepthColorScales.Reset();
    GateSurfaceTokens.Reset();
    GateDynamicFlags.Reset();
    LastGateVisualUpdateTime = -1000.0f;
    FloorDarkTiles->ClearInstances();
    FloorLightTiles->ClearInstances();
    FloorDarkTilesB->ClearInstances();
    FloorLightTilesB->ClearInstances();
}

UStaticMeshComponent* ARicocheyTunnelPawn::AddLevelBox(
    const FString& Name,
    const float DataDepth,
    const FVector& TransverseOffset,
    const FVector& Size,
    const FLinearColor& Color,
    const bool bEmissive,
    const float ForwardRotation)
{
    const FName UniqueName(*FString::Printf(TEXT("V%d_%s"), VisualGeneration, *Name));
    UStaticMeshComponent* Piece = NewObject<UStaticMeshComponent>(this, UniqueName);
    Piece->SetStaticMesh(CubeMesh);
    Piece->SetMobility(EComponentMobility::Movable);
    Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Piece->SetCastShadow(!bEmissive && bUltraVisuals);
    Piece->SetupAttachment(SceneRoot);
    Piece->RegisterComponent();
    Piece->SetRelativeScale3D(FVector(
        FMath::Max(2.0f, Size.X) / 100.0f,
        FMath::Max(2.0f, Size.Y) / 100.0f,
        FMath::Max(2.0f, Size.Z) / 100.0f));
    Piece->SetRelativeRotation(FRotator(0.0f, 0.0f, ForwardRotation));
    ConfigureMesh(Piece, Color, bEmissive);
    LevelPieces.Add(Piece);
    LevelPieceDepths.Add(DataDepth);
    LevelPieceOffsets.Add(TransverseOffset);
    LevelPieceObstacleIndices.Add(INDEX_NONE);
    LevelPiecePowerUpIndices.Add(INDEX_NONE);
    LevelPieceBaseColors.Add(Color);
    LevelPieceDepthColorScales.Add(FVector2D(1.0f, 1.0f));
    LevelPieceSlots.Add(ActiveBuildSlot);
    return Piece;
}

UStaticMeshComponent* ARicocheyTunnelPawn::AddLevelSphere(
    const FString& Name,
    const float DataDepth,
    const FVector& TransverseOffset,
    const FVector& Size,
    const FLinearColor& Color,
    const bool bEmissive)
{
    const FName UniqueName(*FString::Printf(TEXT("V%d_%s"), VisualGeneration, *Name));
    UStaticMeshComponent* Piece = NewObject<UStaticMeshComponent>(this, UniqueName);
    Piece->SetStaticMesh(SphereMesh);
    Piece->SetMobility(EComponentMobility::Movable);
    Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Piece->SetCastShadow(!bEmissive && bUltraVisuals);
    Piece->SetupAttachment(SceneRoot);
    Piece->RegisterComponent();
    Piece->SetRelativeScale3D(FVector(
        FMath::Max(2.0f, Size.X) / 100.0f,
        FMath::Max(2.0f, Size.Y) / 100.0f,
        FMath::Max(2.0f, Size.Z) / 100.0f));
    ConfigureMesh(Piece, Color, bEmissive);
    LevelPieces.Add(Piece);
    LevelPieceDepths.Add(DataDepth);
    LevelPieceOffsets.Add(TransverseOffset);
    LevelPieceObstacleIndices.Add(INDEX_NONE);
    LevelPiecePowerUpIndices.Add(INDEX_NONE);
    LevelPieceBaseColors.Add(Color);
    LevelPieceDepthColorScales.Add(FVector2D(1.0f, 1.0f));
    LevelPieceSlots.Add(ActiveBuildSlot);
    return Piece;
}

UStaticMeshComponent* ARicocheyTunnelPawn::AddLevelPickup(
    const FString& Name,
    const float DataDepth,
    const FVector& TransverseOffset,
    const FVector& Size,
    const FLinearColor& Color)
{
    const FName UniqueName(*FString::Printf(TEXT("V%d_%s"), VisualGeneration, *Name));
    UStaticMeshComponent* Piece = NewObject<UStaticMeshComponent>(this, UniqueName);
    Piece->SetStaticMesh(PickupArtMesh != nullptr ? PickupArtMesh.Get() : SphereMesh.Get());
    Piece->SetMobility(EComponentMobility::Movable);
    Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Piece->SetCastShadow(false);
    Piece->SetupAttachment(SceneRoot);
    Piece->RegisterComponent();
    Piece->SetRelativeScale3D(FVector(
        FMath::Max(2.0f, Size.X) / 100.0f,
        FMath::Max(2.0f, Size.Y) / 100.0f,
        FMath::Max(2.0f, Size.Z) / 100.0f));
    ConfigureMesh(Piece, Color, true);
    LevelPieces.Add(Piece);
    LevelPieceDepths.Add(DataDepth);
    LevelPieceOffsets.Add(TransverseOffset);
    LevelPieceObstacleIndices.Add(INDEX_NONE);
    LevelPiecePowerUpIndices.Add(INDEX_NONE);
    LevelPieceBaseColors.Add(Color);
    LevelPieceDepthColorScales.Add(FVector2D(1.0f, 1.0f));
    LevelPieceSlots.Add(ActiveBuildSlot);
    return Piece;
}

void ARicocheyTunnelPawn::AddGateVisual(
    const FRicocheyGateData& Gate,
    const FRicocheyStageTheme& Theme,
    const int32 GateIndex,
    const FRicocheyCorridorSection& Section)
{
    constexpr float FarScale = 0.68f;
    constexpr float NearScale = 0.98f;
    const FLinearColor OutlineColor = SaturatedThemeColor(Theme, 0.72f, 0.96f);

    auto CreateInstances = [this, GateIndex](const TCHAR* Suffix, const bool bEmissive)
    {
        const FName UniqueName(*FString::Printf(TEXT("V%d_Gate_%d_%s"), VisualGeneration, GateIndex, Suffix));
        UInstancedStaticMeshComponent* Component = NewObject<UInstancedStaticMeshComponent>(this, UniqueName);
        Component->SetStaticMesh(CubeMesh);
        Component->SetMobility(EComponentMobility::Movable);
        Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Component->SetCastShadow(!bEmissive && bUltraVisuals);
        Component->SetupAttachment(SceneRoot);
        Component->RegisterComponent();
        return Component;
    };

    const FName WallName(*FString::Printf(TEXT("V%d_Gate_%d_Wall"), VisualGeneration, GateIndex));
    UProceduralMeshComponent* Wall = FRicocheyGateGeometry::CreateWallComponent(this, SceneRoot, WallName);
    if (Wall == nullptr)
    {
        return;
    }
    Wall->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Wall->SetCastShadow(false);
    FLinearColor SurfaceTint = FLinearColor::White;
    const FName SurfaceToken = ApplyGateSurfaceMaterial(Wall, Section, SurfaceTint);
    UInstancedStaticMeshComponent* Outline = CreateInstances(TEXT("Outline"), true);
    ConfigureMesh(Outline, OutlineColor, true);
    if (UMaterialInstanceDynamic* Dynamic = Cast<UMaterialInstanceDynamic>(Outline->GetMaterial(0)))
    {
        Dynamic->SetScalarParameterValue(TEXT("EmissiveStrength"), 0.30f);
        Dynamic->SetScalarParameterValue(TEXT("Roughness"), 0.28f);
        Dynamic->SetScalarParameterValue(TEXT("Metallic"), 0.24f);
    }

    GateWallMeshes.Add(Wall);
    GateOutlineInstances.Add(Outline);
    GateFillBaseColors.Add(SurfaceTint);
    GateOutlineBaseColors.Add(OutlineColor);
    GateFillDepthColorScales.Add(FVector2D(FarScale, NearScale));
    GateSurfaceTokens.Add(SurfaceToken);
    GateDynamicFlags.Add(Gate.Holes.ContainsByPredicate([](const FRicocheyHoleData& Hole)
    {
        return IsDynamicOpening(Hole);
    }));
    BuildGateInstances(Gate, GateIndex, bRunActive
        ? static_cast<float>(Simulation.GetState().Tick * FRicocheySimulation::FixedDeltaSeconds)
        : GetWorld() != nullptr ? GetWorld()->GetTimeSeconds() : 0.0f);
}

void ARicocheyTunnelPawn::BuildGateInstances(
    const FRicocheyGateData& Gate,
    const int32 GateIndex,
    const float TimeSeconds)
{
    if (!GateWallMeshes.IsValidIndex(GateIndex) || !GateOutlineInstances.IsValidIndex(GateIndex))
    {
        return;
    }
    UProceduralMeshComponent* Wall = GateWallMeshes[GateIndex];
    UInstancedStaticMeshComponent* Outline = GateOutlineInstances[GateIndex];
    Wall->ClearAllMeshSections();
    Outline->ClearInstances();

    const FVector2D WorldHalf = CurrentWorldHalfExtents();
    const float Left = -WorldHalf.X;
    const float Right = WorldHalf.X;
    const float Top = -WorldHalf.Y;
    const float Bottom = WorldHalf.Y;
    TArray<FRicocheyHoleData> Openings;
    Openings.Reserve(Gate.Holes.Num());
    for (const FRicocheyHoleData& SourceHole : Gate.Holes)
    {
        Openings.Add(FRicocheyLevelPack::EffectiveOpening(SourceHole, TimeSeconds, WorldHalf));
    }
    FRicocheyGateGeometry::UpdateWallComponent(
        Wall,
        0,
        FBox2D(FVector2D(Left, Top), FVector2D(Right, Bottom)),
        Gate.Thickness,
        Openings,
        false);

    // The cut sleeve is now the opening edge. A second emissive frame made
    // circles look dashed and rectangles look like bulky door casings.
    // Keeping this instance set empty yields one integrated silhouette.
}

void ARicocheyTunnelPawn::UpdateDynamicGateVisuals(const float TimeSeconds)
{
    if (TimeSeconds - LastGateVisualUpdateTime < 1.0f / 60.0f)
    {
        return;
    }
    // Les ouvertures animees de TOUTES les tranches suivent la meme horloge
    // que la simulation (le tick ne se remet pas a zero au passage de stage) :
    // la porte lointaine est deja dans la phase que la balle rencontrera.
    for (const FRicocheyCorridorSection& Section : CorridorSections)
    {
        if (!LevelPack.IsValidIndex(Section.StageIndex))
        {
            continue;
        }
        const FRicocheyStageData& Stage = LevelPack.Stage(Section.StageIndex);
        const int32 Count = FMath::Min(Stage.Gates.Num(), Section.GateCount);
        for (int32 LocalIndex = 0; LocalIndex < Count; ++LocalIndex)
        {
            const int32 GateIndex = Section.FirstGate + LocalIndex;
            if (GateDynamicFlags.IsValidIndex(GateIndex) && GateDynamicFlags[GateIndex])
            {
                BuildGateInstances(Stage.Gates[LocalIndex], GateIndex, TimeSeconds);
            }
        }
    }
    LastGateVisualUpdateTime = TimeSeconds;
}

void ARicocheyTunnelPawn::AddGateVisualLegacy(
    const FRicocheyGateData& Gate,
    const FRicocheyStageTheme& Theme,
    const int32 GateIndex)
{
    const bool bCustomColor = !Gate.Color.TrimStartAndEnd().IsEmpty();
    FLinearColor BaseColor = bCustomColor
        ? FRicocheyLevelPack::ParseHexColor(Gate.Color, SaturatedThemeColor(Theme, 1.0f))
        : SaturatedThemeColor(Theme, 1.0f);
    if (bCustomColor)
    {
        // Le pipeline Godot donne au cyan auteur une dominante bleue dans le
        // couloir. Cette correction compense le tonemapper ACES d'Unreal.
        BaseColor.R *= 0.62f;
        BaseColor.G *= 0.55f;
    }
    const float FarScale = bCustomColor
        ? 0.32f * 0.30f
        : (Theme.ValueScale * 0.85f + 0.14f) * 0.55f;
    const float NearScale = bCustomColor
        ? 0.92f * 0.30f
        : (Theme.ValueScale * 1.35f + 0.14f) * 0.55f;
    auto AddGatePiece = [this, &BaseColor, FarScale, NearScale](
        const FString& Name,
        const float Depth,
        const FVector& Offset,
        const FVector& Size)
    {
        UStaticMeshComponent* Piece = AddLevelBox(Name, Depth, Offset, Size, BaseColor * NearScale, false);
        SetLevelPieceDepthColor(Piece, BaseColor, FarScale, NearScale);
        return Piece;
    };
    const FVector2D WorldHalf = CurrentWorldHalfExtents();
    // Godot remplit toujours toute la section visible, indépendamment du format
    // d'auteur 720x960. Les ouvertures, elles, restent en coordonnées monde.
    const float OuterWidth = WorldHalf.X * 2.0f;
    const float OuterHeight = WorldHalf.Y * 2.0f;
    const float Thickness = FMath::Clamp(Gate.Thickness, 70.0f, 320.0f);
    if (Gate.Holes.IsEmpty())
    {
        AddGatePiece(
            FString::Printf(TEXT("Gate_%d_Full"), GateIndex),
            Gate.Z + Thickness * 0.5f,
            FVector(0.0f, Gate.X, -Gate.Y),
            FVector(Thickness, OuterWidth, OuterHeight));
        return;
    }

    const float Left = -OuterWidth * 0.5f + Gate.X;
    const float Right = OuterWidth * 0.5f + Gate.X;
    const float Top = -OuterHeight * 0.5f + Gate.Y;
    const float Bottom = OuterHeight * 0.5f + Gate.Y;

    struct FOpeningRect
    {
        float Left;
        float Right;
        float Top;
        float Bottom;
    };
    TArray<FOpeningRect> OpeningRects;
    TArray<float> XBreaks = {Left, Right};
    TArray<float> YBreaks = {Top, Bottom};
    OpeningRects.Reserve(Gate.Holes.Num());
    for (const FRicocheyHoleData& Hole : Gate.Holes)
    {
        // La decoupe rectangulaire est volontairement un peu plus large que la
        // silhouette exacte. Elle laisse respirer les profils ronds/triangulaires
        // et couvre correctement une ouverture auteur qui a ete tournee.
        const float HalfWidth = FMath::Clamp(Hole.Width, 220.0f, OuterWidth - 40.0f) * 0.5f;
        const float HalfHeight = FMath::Clamp(Hole.Height, 220.0f, OuterHeight - 40.0f) * 0.5f;
        const float Angle = FMath::DegreesToRadians(Hole.Rotation);
        const float RotatedHalfWidth = FMath::Abs(FMath::Cos(Angle)) * HalfWidth
            + FMath::Abs(FMath::Sin(Angle)) * HalfHeight;
        const float RotatedHalfHeight = FMath::Abs(FMath::Sin(Angle)) * HalfWidth
            + FMath::Abs(FMath::Cos(Angle)) * HalfHeight;
        FOpeningRect& Rect = OpeningRects.AddDefaulted_GetRef();
        Rect.Left = FMath::Clamp(Hole.X - RotatedHalfWidth, Left + 18.0f, Right - 38.0f);
        Rect.Right = FMath::Clamp(Hole.X + RotatedHalfWidth, Left + 38.0f, Right - 18.0f);
        Rect.Top = FMath::Clamp(Hole.Y - RotatedHalfHeight, Top + 18.0f, Bottom - 38.0f);
        Rect.Bottom = FMath::Clamp(Hole.Y + RotatedHalfHeight, Top + 38.0f, Bottom - 18.0f);
        XBreaks.Add(Rect.Left);
        XBreaks.Add(Rect.Right);
        YBreaks.Add(Rect.Top);
        YBreaks.Add(Rect.Bottom);
    }
    XBreaks.Sort();
    YBreaks.Sort();
    auto RemoveNearDuplicates = [](TArray<float>& Values)
    {
        for (int32 Index = Values.Num() - 1; Index > 0; --Index)
        {
            if (FMath::IsNearlyEqual(Values[Index], Values[Index - 1], 0.1f))
            {
                Values.RemoveAt(Index);
            }
        }
    };
    RemoveNearDuplicates(XBreaks);
    RemoveNearDuplicates(YBreaks);

    // La grille de dalles gere aussi les rares murs a deux ouvertures du pack.
    // Chaque cellule est soit entierement dans une decoupe, soit entierement mur.
    int32 PieceIndex = 0;
    for (int32 XIndex = 0; XIndex + 1 < XBreaks.Num(); ++XIndex)
    {
        for (int32 YIndex = 0; YIndex + 1 < YBreaks.Num(); ++YIndex)
        {
            const float CellLeft = XBreaks[XIndex];
            const float CellRight = XBreaks[XIndex + 1];
            const float CellTop = YBreaks[YIndex];
            const float CellBottom = YBreaks[YIndex + 1];
            const float CellWidth = CellRight - CellLeft;
            const float CellHeight = CellBottom - CellTop;
            const float CenterX = (CellLeft + CellRight) * 0.5f;
            const float CenterY = (CellTop + CellBottom) * 0.5f;
            const bool bInsideOpening = OpeningRects.ContainsByPredicate(
                [CenterX, CenterY](const FOpeningRect& Rect)
                {
                    return CenterX > Rect.Left && CenterX < Rect.Right
                        && CenterY > Rect.Top && CenterY < Rect.Bottom;
                });
            if (!bInsideOpening && CellWidth > 3.0f && CellHeight > 3.0f)
            {
                AddGatePiece(FString::Printf(TEXT("Gate_%d_P%02d"), GateIndex, PieceIndex++),
                    Gate.Z + Thickness * 0.5f,
                    FVector(0.0f, CenterX, -CenterY),
                    FVector(Thickness, CellWidth, CellHeight));
            }
        }
    }
    const FLinearColor OutlineColor = SaturatedThemeColor(Theme, 0.72f, 0.96f);
    for (int32 OpeningIndex = 0; OpeningIndex < Gate.Holes.Num(); ++OpeningIndex)
    {
        AddOpeningOutline(Gate, Gate.Holes[OpeningIndex], OutlineColor, OpeningIndex);
    }
}

void ARicocheyTunnelPawn::AddOpeningOutline(
    const FRicocheyGateData& Gate,
    const FRicocheyHoleData& Hole,
    const FLinearColor& Color,
    const int32 OpeningIndex)
{
    TArray<FVector2D> Points;
    const float HalfW = Hole.Width * 0.5f;
    const float HalfH = Hole.Height * 0.5f;
    if (Hole.Shape.Equals(TEXT("round"), ESearchCase::IgnoreCase))
    {
        // Un cercle peu segmente donnait une ouverture octogonale tres visible.
        // Vingt-quatre petites sections restent legeres mais lisent comme une
        // courbe continue, meme dans les captures wide de david-pc.
        constexpr int32 Segments = 24;
        for (int32 Index = 0; Index < Segments; ++Index)
        {
            const float Angle = static_cast<float>(Index) / Segments * 2.0f * PI;
            Points.Add(FVector2D(Hole.X + FMath::Cos(Angle) * HalfW, Hole.Y + FMath::Sin(Angle) * HalfH));
        }
    }
    else if (Hole.Shape.Equals(TEXT("triangle"), ESearchCase::IgnoreCase))
    {
        Points = {FVector2D(Hole.X, Hole.Y - HalfH), FVector2D(Hole.X + HalfW, Hole.Y + HalfH),
            FVector2D(Hole.X - HalfW, Hole.Y + HalfH)};
    }
    else if (Hole.Shape.Equals(TEXT("losange"), ESearchCase::IgnoreCase)
        || Hole.Shape.Equals(TEXT("diamond"), ESearchCase::IgnoreCase))
    {
        Points = {FVector2D(Hole.X, Hole.Y - HalfH), FVector2D(Hole.X + HalfW, Hole.Y),
            FVector2D(Hole.X, Hole.Y + HalfH), FVector2D(Hole.X - HalfW, Hole.Y)};
    }
    else
    {
        Points = {FVector2D(Hole.X - HalfW, Hole.Y - HalfH), FVector2D(Hole.X + HalfW, Hole.Y - HalfH),
            FVector2D(Hole.X + HalfW, Hole.Y + HalfH), FVector2D(Hole.X - HalfW, Hole.Y + HalfH)};
    }

    if (!FMath::IsNearlyZero(Hole.Rotation))
    {
        const FVector2D Center(Hole.X, Hole.Y);
        for (FVector2D& Point : Points)
        {
            Point = Center + (Point - Center).GetRotated(Hole.Rotation);
        }
    }

    // Le contour sert uniquement de guide visuel. Il doit sembler grave
    // dans la face du mur, jamais devenir un deuxieme obstacle pose devant elle.
    const float StrokeWidth = FMath::Clamp(FMath::Min(Hole.Width, Hole.Height) * 0.012f, 3.6f, 4.8f);
    constexpr float StrokeDepth = 4.0f;
    constexpr float FaceRelief = 1.0f;
    const float OutlineDepth = Gate.Z + FaceRelief;
    const bool bNeedsCornerCaps = !Hole.Shape.Equals(TEXT("round"), ESearchCase::IgnoreCase);
    auto StyleOutlinePiece = [this, &Color](UStaticMeshComponent* Piece)
    {
        SetLevelPieceDepthColor(Piece, Color, 0.12f, 0.38f);
        if (UMaterialInstanceDynamic* Dynamic = Piece != nullptr
            ? Cast<UMaterialInstanceDynamic>(Piece->GetMaterial(0))
            : nullptr)
        {
            Dynamic->SetScalarParameterValue(TEXT("EmissiveStrength"), 0.70f);
            Dynamic->SetScalarParameterValue(TEXT("Roughness"), 0.28f);
            Dynamic->SetScalarParameterValue(TEXT("Metallic"), 0.24f);
        }
    };

    for (int32 Index = 0; Index < Points.Num(); ++Index)
    {
        const FVector2D A = Points[Index];
        const FVector2D B = Points[(Index + 1) % Points.Num()];
        const FVector2D Delta = B - A;
        const float Length = Delta.Size();
        const FVector2D Mid = (A + B) * 0.5f;
        const float Roll = FMath::RadiansToDegrees(FMath::Atan2(-Delta.Y, Delta.X));
        // Les petits retraits evitent le paquet de cubes aux raccords. Une
        // micro-calotte termine ensuite proprement les formes anguleuses.
        const float TrimmedLength = FMath::Max(StrokeWidth, Length - StrokeWidth * 0.30f);
        UStaticMeshComponent* Piece = AddLevelBox(
            FString::Printf(TEXT("Opening_%s_%d_%d"), *Gate.Id, OpeningIndex, Index), OutlineDepth,
            FVector(0.0f, Mid.X, -Mid.Y), FVector(StrokeDepth, TrimmedLength, StrokeWidth), Color, true, Roll);
        StyleOutlinePiece(Piece);
    }

    if (bNeedsCornerCaps)
    {
        for (int32 Index = 0; Index < Points.Num(); ++Index)
        {
            const FVector2D Point = Points[Index];
            UStaticMeshComponent* Cap = AddLevelSphere(
                FString::Printf(TEXT("Opening_%s_%d_Corner_%d"), *Gate.Id, OpeningIndex, Index), OutlineDepth,
                FVector(0.0f, Point.X, -Point.Y),
                FVector(StrokeDepth, StrokeWidth * 1.06f, StrokeWidth * 1.06f), Color, true);
            StyleOutlinePiece(Cap);
        }
    }
}

void ARicocheyTunnelPawn::AddFloorInstances(
    const FRicocheyStageData& Stage,
    UInstancedStaticMeshComponent* DarkTiles,
    UInstancedStaticMeshComponent* LightTiles,
    const bool bTrimAtSpan)
{
    if (DarkTiles == nullptr || LightTiles == nullptr)
    {
        return;
    }
    DarkTiles->ClearInstances();
    LightTiles->ClearInstances();
    constexpr int32 Columns = 6;
    const FVector2D WorldHalf = CurrentWorldHalfExtents();
    const float TileWidth = WorldHalf.X * 2.0f / Columns;
    constexpr float TileDepth = RingSpacing;
    // Fenetre par position : en course, la derniere rangee s'arrete PILE au
    // span pour abouter la tranche suivante sans chevauchement ni trou. Hors
    // course (menu/atelier), on garde le leger deborde historique.
    const int32 Rows = bTrimAtSpan
        ? FMath::CeilToInt(Stage.Span / TileDepth)
        : FMath::CeilToInt(Stage.Span / TileDepth) + 3;
    const bool bChecker = Stage.Theme.Floor.Contains(TEXT("checker"))
        || Stage.Theme.Floor.Contains(TEXT("disco"))
        || Stage.Theme.Floor.Contains(TEXT("grid"));
    for (int32 Row = 0; Row < Rows; ++Row)
    {
        const float RowStart = Row * TileDepth;
        const float RowDepth = bTrimAtSpan
            ? FMath::Min(TileDepth, Stage.Span - RowStart)
            : TileDepth;
        if (RowDepth <= 2.0f)
        {
            continue;
        }
        for (int32 Column = 0; Column < Columns; ++Column)
        {
            const float X = RowStart + RowDepth * 0.5f;
            const float Y = -WorldHalf.X + TileWidth * (Column + 0.5f);
            const bool bLight = bChecker ? ((Row + Column) % 2 == 0) : (Column % 3 == 1);
            UInstancedStaticMeshComponent* Target = bLight ? LightTiles : DarkTiles;
            Target->AddInstance(FTransform(
                FRotator::ZeroRotator,
                FVector(X, Y, 0.0f),
                FVector(RowDepth / 100.0f, TileWidth / 100.0f, 0.045f)));
        }
    }
}

void ARicocheyTunnelPawn::RebuildSynthwaveDecor()
{
    SynthwavePrimaryBars->ClearInstances();
    SynthwaveSecondaryBars->ClearInstances();
    SynthwaveAccentBars->ClearInstances();
    SynthwaveGridLines->ClearInstances();
    SynthwaveStars->ClearInstances();

    const int32 StageIndex = bEditorActive ? EditorStageIndex : CurrentStageIndex;
    const FSynthwavePalette Palette = ApplyColorAssist(SynthwavePaletteForMode(CurrentMode, StageIndex), bColorAssist);
    auto ConfigureGlow = [this](UStaticMeshComponent* Component, const FLinearColor& Color,
        const float EmissiveStrength, const float Roughness)
    {
        ConfigureMesh(Component, Color, true);
        if (UMaterialInstanceDynamic* Dynamic = Cast<UMaterialInstanceDynamic>(Component->GetMaterial(0)))
        {
            Dynamic->SetScalarParameterValue(TEXT("EmissiveStrength"), EmissiveStrength);
            Dynamic->SetScalarParameterValue(TEXT("Roughness"), Roughness);
            Dynamic->SetScalarParameterValue(TEXT("Metallic"), 0.28f);
        }
    };
    ConfigureGlow(SynthwavePrimaryBars, Palette.Primary, bUltraVisuals ? 2.20f : 1.10f, 0.12f);
    ConfigureGlow(SynthwaveSecondaryBars, Palette.Secondary, bUltraVisuals ? 2.05f : 1.05f, 0.12f);
    ConfigureGlow(SynthwaveAccentBars, Palette.Accent, bUltraVisuals ? 1.65f : 0.90f, 0.16f);
    ConfigureGlow(SynthwaveGridLines, Palette.Secondary * 0.30f, bUltraVisuals ? 0.72f : 0.42f, 0.24f);
    ConfigureGlow(SynthwaveStars, FMath::Lerp(Palette.Primary, Palette.Accent, 0.34f),
        bUltraVisuals ? 1.80f : 0.85f, 0.20f);
    ConfigureGlow(SynthwaveSun, Palette.Sun, bUltraVisuals ? 2.85f : 1.45f, 0.16f);

    const FLinearColor SunMask(0.002f, 0.001f, 0.008f);
    for (UStaticMeshComponent* Band : SynthwaveSunBands)
    {
        ConfigureMesh(Band, SunMask, false);
        if (UMaterialInstanceDynamic* Dynamic = Cast<UMaterialInstanceDynamic>(Band->GetMaterial(0)))
        {
            Dynamic->SetScalarParameterValue(TEXT("Roughness"), 0.22f);
            Dynamic->SetScalarParameterValue(TEXT("Metallic"), 0.68f);
        }
    }

    CyanLight->SetLightColor(Palette.Primary);
    MagentaLight->SetLightColor(Palette.Secondary);
    AccentLight->SetLightColor(Palette.Accent);
    Fog->SetFogInscatteringColor(Palette.Secondary * 0.16f + Palette.Primary * 0.06f);

    const FVector2D WorldHalf = CurrentWorldHalfExtents();
    const float HalfWidth = FMath::Max(180.0f, WorldHalf.X - 18.0f);
    const float HalfHeight = FMath::Max(170.0f, WorldHalf.Y - 15.0f);
    const float Chamfer = FMath::Clamp(FMath::Min(HalfWidth, HalfHeight) * 0.22f, 42.0f, 82.0f);
    const TArray<FVector2D> ArchPoints = {
        FVector2D(-HalfWidth, -HalfHeight + Chamfer),
        FVector2D(-HalfWidth + Chamfer, -HalfHeight),
        FVector2D(HalfWidth - Chamfer, -HalfHeight),
        FVector2D(HalfWidth, -HalfHeight + Chamfer),
        FVector2D(HalfWidth, HalfHeight - Chamfer),
        FVector2D(HalfWidth - Chamfer, HalfHeight),
        FVector2D(-HalfWidth + Chamfer, HalfHeight),
        FVector2D(-HalfWidth, HalfHeight - Chamfer),
    };
    auto AddTransverseBeam = [](UInstancedStaticMeshComponent* Target, const float Depth,
        const FVector2D& A, const FVector2D& B, const float StrokeWidth, const float StrokeDepth)
    {
        const FVector2D Delta = B - A;
        const float Length = Delta.Size();
        if (Target == nullptr || Length < 1.0f)
        {
            return;
        }
        const FVector2D Mid = (A + B) * 0.5f;
        const float Roll = FMath::RadiansToDegrees(FMath::Atan2(Delta.Y, Delta.X));
        Target->AddInstance(FTransform(
            FRotator(0.0f, 0.0f, Roll),
            FVector(Depth, Mid.X, Mid.Y),
            FVector(StrokeDepth / 100.0f, Length / 100.0f, StrokeWidth / 100.0f)));
    };

    constexpr float LoopLength = RingSpacing * RingCount;
    const float ArchStride = RingSpacing * (bUltraVisuals ? 2.0f : 3.0f);
    const int32 ArchCount = FMath::CeilToInt(LoopLength / ArchStride) + 1;
    for (int32 CopyIndex = 0; CopyIndex < 2; ++CopyIndex)
    {
        for (int32 ArchIndex = 0; ArchIndex < ArchCount; ++ArchIndex)
        {
            const float Depth = RingSpacing * 1.5f + ArchIndex * ArchStride + CopyIndex * LoopLength;
            UInstancedStaticMeshComponent* ArchTarget = (ArchIndex % 6 == 1 || ArchIndex % 6 == 4)
                ? SynthwaveSecondaryBars.Get()
                : ArchIndex % 6 == 3 ? SynthwaveAccentBars.Get() : SynthwavePrimaryBars.Get();
            for (int32 PointIndex = 0; PointIndex < ArchPoints.Num(); ++PointIndex)
            {
                AddTransverseBeam(ArchTarget, Depth, ArchPoints[PointIndex],
                    ArchPoints[(PointIndex + 1) % ArchPoints.Num()], 5.4f, 5.0f);
            }

            // Entre deux arches : tubes de plafond/sol et piliers lateraux. Ce
            // second rythme evite l'impression d'une simple pile de rectangles.
            if (bUltraVisuals || ArchIndex % 2 == 0)
            {
                const float TubeDepth = Depth + RingSpacing;
                UInstancedStaticMeshComponent* TubeTarget = ArchIndex % 2 == 0
                    ? SynthwaveSecondaryBars.Get() : SynthwavePrimaryBars.Get();
                AddTransverseBeam(TubeTarget, TubeDepth,
                    FVector2D(-HalfWidth * 0.62f, HalfHeight - 4.0f),
                    FVector2D(HalfWidth * 0.62f, HalfHeight - 4.0f), 5.0f, 4.5f);
                AddTransverseBeam(TubeTarget, TubeDepth,
                    FVector2D(-HalfWidth * 0.62f, -HalfHeight + 4.0f),
                    FVector2D(HalfWidth * 0.62f, -HalfHeight + 4.0f), 5.0f, 4.5f);
                AddTransverseBeam(ArchTarget, TubeDepth,
                    FVector2D(-HalfWidth + 4.0f, -HalfHeight * 0.42f),
                    FVector2D(-HalfWidth + 4.0f, HalfHeight * 0.42f), 4.2f, 4.0f);
                AddTransverseBeam(ArchTarget, TubeDepth,
                    FVector2D(HalfWidth - 4.0f, -HalfHeight * 0.42f),
                    FVector2D(HalfWidth - 4.0f, HalfHeight * 0.42f), 4.2f, 4.0f);
            }
        }
    }

    // Grille perspective continue : une seule matiere tres faible, separee des
    // tubes HDR pour conserver les noirs et la lisibilite des obstacles.
    const float GridLength = LoopLength * 2.0f;
    const int32 FloorRailCount = bUltraVisuals ? 8 : 6;
    for (int32 RailIndex = 0; RailIndex <= FloorRailCount; ++RailIndex)
    {
        const float Y = FMath::Lerp(
            -HalfWidth, HalfWidth, static_cast<float>(RailIndex) / static_cast<float>(FloorRailCount));
        SynthwaveGridLines->AddInstance(FTransform(
            FRotator::ZeroRotator,
            FVector(LoopLength, Y, -HalfHeight + 3.0f),
            FVector(GridLength / 100.0f, 0.018f, 0.014f)));
    }
    for (int32 CrossIndex = 0; CrossIndex <= RingCount * 2; ++CrossIndex)
    {
        SynthwaveGridLines->AddInstance(FTransform(
            FRotator::ZeroRotator,
            FVector(CrossIndex * RingSpacing, 0.0f, -HalfHeight + 3.2f),
            FVector(0.018f, HalfWidth * 2.0f / 100.0f, 0.014f)));
    }
    for (int32 RailIndex = -1; RailIndex <= 1; ++RailIndex)
    {
        const float Z = RailIndex * HalfHeight * 0.52f;
        for (const float Side : {-1.0f, 1.0f})
        {
            SynthwaveGridLines->AddInstance(FTransform(
                FRotator::ZeroRotator,
                FVector(LoopLength, Side * (HalfWidth - 3.0f), Z),
                FVector(GridLength / 100.0f, 0.014f, 0.014f)));
        }
    }

    FRandomStream StarStream(1986 + static_cast<int32>(CurrentMode) * 113);
    const int32 StarCount = bUltraVisuals ? 64 : 18;
    for (int32 StarIndex = 0; StarIndex < StarCount; ++StarIndex)
    {
        const float Size = StarStream.FRandRange(3.5f, 8.0f);
        SynthwaveStars->AddInstance(FTransform(
            FRotator::ZeroRotator,
            FVector(
                StarStream.FRandRange(6100.0f, 7500.0f),
                StarStream.FRandRange(-HalfWidth * 0.88f, HalfWidth * 0.88f),
                StarStream.FRandRange(-HalfHeight * 0.76f, HalfHeight * 0.88f)),
            FVector(Size / 100.0f)));
    }
}

void ARicocheyTunnelPawn::RebuildStageVisuals()
{
#if !UE_BUILD_SHIPPING
    // Mesure du hitch de transition (backlog perf) : cout reel du rebuild
    // complet des visuels de stage, logge en millisecondes.
    const double RebuildStart = FPlatformTime::Seconds();
#endif
    // Le nouveau stage doit fournir sa propre ambiance a la bille. La capture
    // sera faite au prochain rendu, une fois tous ses meshes reconstruits.
    bBallReflectionCaptured = false;
    BallReflectionCaptureAccumulator = 0.0f;
    ClearStageVisuals();
    const int32 StageIndex = bEditorActive ? EditorStageIndex : CurrentStageIndex;
    if (!LevelPack.IsValidIndex(StageIndex))
    {
        return;
    }
    const FRicocheyStageData& Stage = LevelPack.Stage(StageIndex);
    if (bEditorActive)
    {
        const FRicocheyPassabilityReport Passability = FRicocheyLevelPack::AuditStagePassability(
            Stage,
            CurrentWorldHalfExtents());
        EditorPassabilitySummary = Passability.HardFailures > 0
            ? FString::Printf(TEXT("PASSAGE BLOQUE  x%d"), Passability.HardFailures)
            : Passability.ComfortWarnings > 0
                ? FString::Printf(TEXT("PASSAGE OK  · CONFORT x%d"), Passability.ComfortWarnings)
                : TEXT("PASSAGE OK");
    }
    // Fenetre par position (oracle Godot « par position », build 54) :
    // tranche 0 = stage courant (base 0), tranche 1 = stage reellement joue
    // ensuite, construit d'emblee avec SA famille PBR et SON neon. Le prochain
    // stage apparait donc au loin deja correct.
    FRicocheyCorridorSection Near;
    Near.StageIndex = StageIndex;
    Near.BaseDepth = 0.0f;
    Near.Span = Stage.Span;
    Near.VisualSet = 0;
    CorridorSections.Add(Near);
    const int32 FarStageIndex = NextStageIndexForWindow();
    if (FarStageIndex != INDEX_NONE && LevelPack.IsValidIndex(FarStageIndex))
    {
        FRicocheyCorridorSection Far;
        Far.StageIndex = FarStageIndex;
        Far.BaseDepth = Stage.Span;
        Far.Span = LevelPack.Stage(FarStageIndex).Span;
        Far.VisualSet = 1;
        CorridorSections.Add(Far);
    }
    BuildCorridorSection(0);
    if (CorridorSections.Num() > 1)
    {
        // Generation distincte : noms de composants uniques pour la tranche 1.
        ++VisualGeneration;
        BuildCorridorSection(1);
    }
    // Gameplay et audio restent references au stage COURANT.
    ActiveStageSurfaceToken = CorridorSections[0].SurfaceToken;
    ActiveStageSurfaceTint = CorridorSections[0].SurfaceTint;

    const FSynthwavePalette Palette = ApplyColorAssist(SynthwavePaletteForMode(CurrentMode, StageIndex), bColorAssist);
    const FLinearColor StageNeon = CorridorSections[0].Neon;
    const bool bReferenceWorld = bRunActive || bEditorActive;
    const FLinearColor VisualPrimary = bReferenceWorld ? StageNeon : Palette.Primary;
    RebuildSynthwaveDecor();
    if (bReferenceWorld)
    {
        // Une seule famille lumineuse par stage, comme Godot. Le magenta du
        // menu ne fuit plus dans le gameplay bleu, jaune, violet, etc.
        const FLinearColor FillLight = FMath::Lerp(
            StageNeon,
            FLinearColor(0.34f, 0.54f, 1.0f),
            0.22f);
        CyanLight->SetLightColor(StageNeon);
        MagentaLight->SetLightColor(FillLight);
        // La rim de la boule epouse l'ambiance du stage (55 % de neon du
        // theme) au lieu d'un cyan fixe : le chrome refléte le bon monde.
        BallRimLight->SetLightColor(FMath::Lerp(
            FLinearColor(0.12f, 0.78f, 1.0f), StageNeon, 0.55f));
        AccentLight->SetLightColor(FMath::Lerp(StageNeon, FillLight, 0.30f));
        BallRimLight->SetLightColor(FMath::Lerp(StageNeon, FLinearColor(0.70f, 0.82f, 1.0f), 0.24f));
        BallFillLight->SetLightColor(FMath::Lerp(
            FLinearColor(1.0f, 0.34f, 0.64f), StageNeon, 0.28f));
        CyanLight->SetIntensity(bUltraVisuals ? 1800.0f : 520.0f);
        MagentaLight->SetIntensity(bUltraVisuals ? 620.0f : 210.0f);
        AccentLight->SetIntensity(bUltraVisuals ? 720.0f : 240.0f);
        CyanLight->SetVolumetricScatteringIntensity(bUltraVisuals ? 0.12f : 0.0f);
        MagentaLight->SetVolumetricScatteringIntensity(bUltraVisuals ? 0.05f : 0.0f);
        AccentLight->SetVolumetricScatteringIntensity(bUltraVisuals ? 0.05f : 0.0f);
        // 0.022 * neon = brouillard NOIR : le couloir etait noye dans un voile
        // sombre. On garde la teinte du stage mais a une luminosite reelle.
        Fog->SetFogInscatteringColor(FMath::Lerp(StageNeon, FLinearColor::White, 0.14f) * 0.30f);
    }

    const FLinearColor Line = VisualPrimary;
    for (int32 Index = 0; Index < TunnelPieces.Num(); ++Index)
    {
        ConfigureMesh(TunnelPieces[Index], Line, true);
        if (UMaterialInstanceDynamic* Dynamic = Cast<UMaterialInstanceDynamic>(TunnelPieces[Index]->GetMaterial(0)))
        {
            Dynamic->SetScalarParameterValue(TEXT("EmissiveStrength"), bUltraVisuals ? 0.68f : 0.48f);
            Dynamic->SetScalarParameterValue(TEXT("Roughness"), 0.22f);
        }
    }
    for (UStaticMeshComponent* Edge : TunnelEdges)
    {
        ConfigureMesh(Edge, Line, true);
        if (UMaterialInstanceDynamic* Dynamic = Cast<UMaterialInstanceDynamic>(Edge->GetMaterial(0)))
        {
            Dynamic->SetScalarParameterValue(TEXT("EmissiveStrength"), 0.36f);
        }
    }
#if !UE_BUILD_SHIPPING
    UE_LOG(LogTemp, Display, TEXT("RICOCHEY_REBUILD_MS=%.2f stage=%d pieces=%d"),
        (FPlatformTime::Seconds() - RebuildStart) * 1000.0,
        StageIndex,
        LevelPieces.Num());
#endif
}

void ARicocheyTunnelPawn::BuildCorridorSection(const int32 SectionSlot)
{
    if (!CorridorSections.IsValidIndex(SectionSlot)
        || !LevelPack.IsValidIndex(CorridorSections[SectionSlot].StageIndex))
    {
        return;
    }
    FRicocheyCorridorSection& Section = CorridorSections[SectionSlot];
    const FRicocheyStageData& Stage = LevelPack.Stage(Section.StageIndex);
    ActiveBuildSlot = SectionSlot;

    // Une seule famille STRUCTURELLE par stage (cahier des charges) : la
    // variete est inter-stages, par position. La tranche resout SA famille et
    // SA teinte une fois pour toutes.
    Section.SurfaceToken = FName(FRicocheySurfaceCatalog::EffectiveToken(
        TEXT("auto"), Stage.Theme.Wall, Section.StageIndex, 0));
    const FRicocheySurfacePreset& StageSurface = FRicocheySurfaceCatalog::Resolve(
        Section.SurfaceToken.ToString());
    // Godot attribue une teinte franche a tout le stage. Les textures PBR
    // restent visibles, mais elles ne doivent jamais reprendre le dessus au
    // point de transformer le stage bleu 1 en couloir d'acier gris.
    // Le tag `bright` est reserve aux stages d'accueil : texture claire,
    // couleur lisible et reflets PBR visibles avant meme le premier depart.
    // Les autres stages conservent exactement leur contraste historique.
    const bool bBrightStage = Section.StageIndex == 0
        || Stage.Theme.Light.Equals(TEXT("bright"), ESearchCase::IgnoreCase);
    // PALETTE NEON 80 (David 03/08 : « du neo 80 comme couleurs, la on est
    // dans le sombre »). La VALEUR HSV des themes etait 0.68 : les couleurs
    // etaient donc sombres PAR CONSTRUCTION, ce qu'aucun reglage d'exposition
    // ne pouvait rattraper. On monte la luminosite et on garde la saturation
    // haute : c'est ce couple (clair + sature) qui fait le neon des annees 80.
    const FLinearColor StageThemeTint = SaturatedThemeColor(
        Stage.Theme,
        bBrightStage ? 0.98f : 0.90f,
        bBrightStage ? 0.70f : 0.88f);
    // CORRECTIF 03/08 : ce Max(0.92, ...) saturait TOUJOURS (le plus grand
    // ThemeInfluence du catalogue vaut 0.78), donc les 20 familles recevaient
    // 92 % de la teinte du stage en MULTIPLY sur la BaseColor — c'est-a-dire
    // sur le F0 du metal. Resultat : tout devenait de la meme couleur laiteuse,
    // et l'or virait litteralement au noir sur un stage bleu. On debride donc
    // les familles franchement metalliques ; neon_liquid / led_tiles gardent
    // leur teinte de stage (leur identite EST la couleur du stage).
    const float MetalWeight = FMath::SmoothStep(0.80f, 1.00f, StageSurface.MetallicScale);
    const float ThemeBlend = FMath::Lerp(
        FMath::Max(0.92f, StageSurface.ThemeInfluence), 0.30f, MetalWeight);
    Section.SurfaceTint = FLinearColor(
        FMath::Lerp(1.0f, StageThemeTint.R, ThemeBlend),
        FMath::Lerp(1.0f, StageThemeTint.G, ThemeBlend),
        FMath::Lerp(1.0f, StageThemeTint.B, ThemeBlend),
        1.0f);
    Section.Neon = bColorAssist
        ? FLinearColor(0.04f, 0.78f, 1.0f)
        : SaturatedThemeColor(Stage.Theme, 1.0f, 0.82f);
    const FLinearColor Theme = Stage.Theme.MainColor(Stage.Theme.ValueScale);
    const FSynthwavePalette Palette = ApplyColorAssist(
        SynthwavePaletteForMode(CurrentMode, Section.StageIndex), bColorAssist);
    const bool bReferenceWorld = bRunActive || bEditorActive;
    const FLinearColor VisualPrimary = bReferenceWorld ? Section.Neon : Palette.Primary;

    // Sols de la tranche : paire dediee (VisualSet), avec le damier et la
    // teinte de SON stage.
    UInstancedStaticMeshComponent* DarkTiles = Section.VisualSet == 0
        ? FloorDarkTiles.Get() : FloorDarkTilesB.Get();
    UInstancedStaticMeshComponent* LightTiles = Section.VisualSet == 0
        ? FloorLightTiles.Get() : FloorLightTilesB.Get();
    // Le sol occupe la moitie basse de l'ecran et etait a 2-9 % d'albedo :
    // quasi noir. Releve pour qu'il porte enfin la couleur du stage.
    const FLinearColor Dark(
        0.055f + VisualPrimary.R * 0.200f,
        0.062f + VisualPrimary.G * 0.200f,
        0.085f + VisualPrimary.B * 0.240f,
        1.0f);
    const FLinearColor LightFloor(
        0.120f + VisualPrimary.R * 0.420f,
        0.130f + VisualPrimary.G * 0.420f,
        0.060f + VisualPrimary.B * 0.200f,
        1.0f);
    ConfigureMesh(DarkTiles, Dark, false);
    // Le damier doit rester une surface metallique sombre. Les vraies lignes neon
    // sont ajoutees separement; un sol emissif faisait bruler toute l'image en HDR.
    ConfigureMesh(LightTiles, LightFloor, false);
    for (UInstancedStaticMeshComponent* Floor : {DarkTiles, LightTiles})
    {
        if (UMaterialInstanceDynamic* Dynamic = Cast<UMaterialInstanceDynamic>(Floor->GetMaterial(0)))
        {
            Dynamic->SetScalarParameterValue(TEXT("Roughness"), Floor == DarkTiles ? 0.14f : 0.20f);
            Dynamic->SetScalarParameterValue(TEXT("Metallic"), Floor == DarkTiles ? 0.74f : 0.58f);
        }
    }
    AddFloorInstances(Stage, DarkTiles, LightTiles, bRunActive && !bEditorActive);

    // The shell, solid gates and ordinary obstacles share one PBR family for
    // the whole stage. UV repetition follows real dimensions so wood, brick
    // and metal panels do not stretch across the full corridor length.
    const FVector2D WorldHalf = CurrentWorldHalfExtents();
    const float Pattern = FMath::Max(0.1f, StageSurface.PatternScale);
    const float LongitudinalTiles = FMath::Clamp(Stage.Span / 520.0f, 2.0f, 48.0f) / Pattern;
    const FVector2D SideUV(
        LongitudinalTiles,
        FMath::Max(1.0f, WorldHalf.Y * 2.0f / 520.0f) / Pattern);
    const FVector2D CeilingUV(
        LongitudinalTiles,
        FMath::Max(1.0f, WorldHalf.X * 2.0f / 520.0f) / Pattern);
    const int32 ShellBase = Section.VisualSet * 3;
    if (TunnelShell.IsValidIndex(ShellBase + 2))
    {
        ApplySurfaceMaterial(TunnelShell[ShellBase + 0], Section.SurfaceToken, Section.SurfaceTint, SideUV);
        ApplySurfaceMaterial(TunnelShell[ShellBase + 1], Section.SurfaceToken, Section.SurfaceTint, SideUV);
        ApplySurfaceMaterial(TunnelShell[ShellBase + 2], Section.SurfaceToken, Section.SurfaceTint, CeilingUV);
        // Ultra : parois legerement plus lisses -> Lumen y reflete les neons
        // et la boule chrome, sans transformer le couloir en miroir (0.68).
        if (bUltraVisuals)
        {
            for (int32 Panel = 0; Panel < 3; ++Panel)
            {
                if (UMaterialInstanceDynamic* Dynamic = Cast<UMaterialInstanceDynamic>(
                    TunnelShell[ShellBase + Panel]->GetMaterial(0)))
                {
                    Dynamic->SetScalarParameterValue(TEXT("RoughnessScale"), 0.68f);
                }
            }
        }
    }

    // Les gates du stage courant restent en TETE des tableaux partages :
    // l'index visuel global coincide avec l'index de gate de la simulation.
    Section.FirstGate = GateWallMeshes.Num();
    for (int32 Index = 0; Index < Stage.Gates.Num(); ++Index)
    {
        AddGateVisual(Stage.Gates[Index], Stage.Theme, GateWallMeshes.Num(), Section);
    }
    Section.GateCount = GateWallMeshes.Num() - Section.FirstGate;
    for (int32 Index = 0; Index < Stage.Obstacles.Num(); ++Index)
    {
        const FRicocheyObstacleData& Item = Stage.Obstacles[Index];
        const FLinearColor Color = FRicocheyLevelPack::ParseHexColor(Item.Color, WithValue(Theme, 1.12f));
        const FVector Offset(0.0f, Item.X, -Item.Y);
        // Dans les donnees Godot, z designe la face AVANT et d s'etend vers
        // le fond. Centrer le mesh directement sur z decalait rendu et
        // collision d'une demi-profondeur, surtout visible dans l'Atelier.
        const float VisualDepth = Item.Z + Item.Depth * 0.5f;
        UStaticMeshComponent* Obstacle = nullptr;
        if (Item.Shape.Equals(TEXT("sphere"), ESearchCase::IgnoreCase))
        {
            Obstacle = AddLevelSphere(FString::Printf(TEXT("Obstacle_%d"), Index), VisualDepth, Offset,
                FVector(Item.Depth, Item.Width, Item.Height), Color, Item.bBreakable);
        }
        else
        {
            Obstacle = AddLevelBox(FString::Printf(TEXT("Obstacle_%d"), Index), VisualDepth, Offset,
                FVector(Item.Depth, Item.Width, Item.Height), Color, Item.bBreakable, Item.Angle);
            if (Item.Shape.Equals(TEXT("cylinder"), ESearchCase::IgnoreCase))
            {
                Obstacle->SetStaticMesh(CylinderArtMesh);
            }
            else if (Item.Shape.Equals(TEXT("cone"), ESearchCase::IgnoreCase))
            {
                Obstacle->SetStaticMesh(ConeArtMesh);
            }
            else if (Item.Shape.Equals(TEXT("pyramid"), ESearchCase::IgnoreCase))
            {
                Obstacle->SetStaticMesh(PyramidArtMesh);
            }
            else if (Item.bBreakable)
            {
                // Brique cassable : panneaux biseautes du kit Blender.
                Obstacle->SetStaticMesh(BrickArtMesh);
            }
        }
        // Le plot bombe du kit remplace la forme brute pour les bumpers.
        if (Item.Kind.Equals(TEXT("bumper"), ESearchCase::IgnoreCase) && BumperArtMesh != nullptr)
        {
            Obstacle->SetStaticMesh(BumperArtMesh);
        }
        // Correspondance des axes : Godot x/y/z = ecran horizontal/ecran
        // vertical/profondeur, Unreal Y/-Z/X. Angle est le roulis ecran;
        // rx et ry inclinent maintenant aussi le vrai volume visuel.
        Obstacle->SetRelativeRotation(FRotator(Item.RotationX, -Item.RotationY, Item.Angle));
        // Meme texture que la tranche (famille de SA position), mais la
        // couleur auteur de l'obstacle reste prioritaire (le rouge ff5f46
        // etait auparavant repeint en bleu).
        const FLinearColor ObstacleTint(Color.R * 3.00f, Color.G * 3.00f, Color.B * 3.00f, 1.0f);
        ApplySurfaceMaterial(Obstacle, Section.SurfaceToken, ObstacleTint);
        if (UMaterialInstanceDynamic* Dynamic = Cast<UMaterialInstanceDynamic>(Obstacle->GetMaterial(0)))
        {
            // Keep the authored obstacle colour legible over the stage PBR
            // texture. It still receives normals, roughness and real tunnel
            // reflections; only its minimum luminance is lifted.
            Dynamic->SetScalarParameterValue(TEXT("AmbientEmission"), bUltraVisuals ? 1.18f : 1.02f);
        }
        if (!LevelPieceObstacleIndices.IsEmpty())
        {
            LevelPieceObstacleIndices.Last() = Index;
        }
    }
    for (int32 Index = 0; Index < Stage.PowerUps.Num(); ++Index)
    {
        const FRicocheyPowerUpData& Item = Stage.PowerUps[Index];
        // Silhouettes Blender par famille + palette de l'oracle
        // (accessibility.gd:32-62) : chaque bonus est identifiable de loin.
        auto KindIs = [&Item](const TCHAR* Kind)
        {
            return Item.Kind.Equals(Kind, ESearchCase::IgnoreCase);
        };
        UStaticMesh* PickupMesh = PickupGenericArtMesh;
        FLinearColor Color(0.38f, 0.92f, 1.0f);
        if (KindIs(TEXT("life")))
        {
            PickupMesh = PickupLifeArtMesh;
            Color = FLinearColor(0.30f, 1.0f, 0.40f);
        }
        else if (KindIs(TEXT("shield")))
        {
            PickupMesh = PickupShieldArtMesh;
            Color = FLinearColor(0.70f, 0.90f, 1.0f);
        }
        else if (KindIs(TEXT("x2")))
        {
            PickupMesh = PickupX2ArtMesh;
            Color = FLinearColor(1.0f, 0.90f, 0.30f);
        }
        else if (KindIs(TEXT("bigger"))) { Color = FLinearColor(0.40f, 0.90f, 1.0f); }
        else if (KindIs(TEXT("smaller"))) { Color = FLinearColor(1.0f, 0.55f, 0.25f); }
        else if (KindIs(TEXT("glue"))) { Color = FLinearColor(0.90f, 0.80f, 0.30f); }
        else if (KindIs(TEXT("slow"))) { Color = FLinearColor(0.50f, 0.70f, 1.0f); }
        else if (KindIs(TEXT("fast"))) { Color = FLinearColor(1.0f, 0.40f, 0.30f); }
        else if (KindIs(TEXT("pierce"))) { Color = FLinearColor(1.0f, 0.60f, 1.0f); }
        else if (KindIs(TEXT("multi"))) { Color = FLinearColor(0.60f, 1.0f, 0.70f); }
        else if (KindIs(TEXT("twin"))) { Color = FLinearColor(1.0f, 0.72f, 0.35f); }
        else if (KindIs(TEXT("fog"))) { Color = FLinearColor(0.60f, 0.50f, 0.60f); }
        UStaticMeshComponent* Pickup = AddLevelPickup(FString::Printf(TEXT("Power_%d"), Index), Item.Z,
            FVector(0.0f, Item.X, -Item.Y), FVector(92.0f), Color);
        if (PickupMesh != nullptr)
        {
            Pickup->SetStaticMesh(PickupMesh);
        }
        if (!LevelPiecePowerUpIndices.IsEmpty())
        {
            LevelPiecePowerUpIndices.Last() = Index;
        }
    }
    for (int32 Index = 0; Index < Stage.Magnets.Num(); ++Index)
    {
        const FRicocheyMagnetData& Item = Stage.Magnets[Index];
        const float Scale = FMath::Max(0.4f, Item.Size);
        const FLinearColor Red(1.0f, 0.08f, 0.05f);
        const FLinearColor WhiteTip(0.93f, 0.94f, 1.0f);
        const float AdaptedX = Item.X * (CurrentWorldHalfExtents().X / PortraitHalfWidth);
        // Godot local (x, y, z) maps to Unreal (depth X, horizontal Y,
        // vertical -Z). rz is therefore Unreal roll around the corridor.
        const FQuat Overall = FRotator(Item.RotationX, -Item.RotationY, Item.RotationZ).Quaternion();
        auto AddMagnetMesh = [this, Index, &Item, AdaptedX, Scale, &Overall](
            const TCHAR* Suffix,
            UStaticMesh* Mesh,
            const FLinearColor& Color,
            const float Metallic,
            const float Roughness,
            const float AmbientEmission)
        {
            UStaticMeshComponent* Piece = AddLevelBox(
                FString::Printf(TEXT("Magnet_%d_%s"), Index, Suffix),
                Item.Z,
                FVector(0.0f, AdaptedX, -Item.Y),
                FVector(100.0f),
                Color,
                false);
            Piece->SetStaticMesh(Mesh);
            Piece->SetRelativeScale3D(FVector(
                Scale,
                Scale,
                FMath::Max(10.0f, Item.Thickness) / 44.0f));
            Piece->SetRelativeRotation(Overall.Rotator());
            Piece->SetCastShadow(bUltraVisuals);
            if (UMaterialInstanceDynamic* Dynamic = Cast<UMaterialInstanceDynamic>(Piece->GetMaterial(0)))
            {
                Dynamic->SetVectorParameterValue(TEXT("Color"), Color);
                Dynamic->SetScalarParameterValue(TEXT("Metallic"), Metallic);
                Dynamic->SetScalarParameterValue(TEXT("Roughness"), Roughness);
                Dynamic->SetScalarParameterValue(TEXT("AmbientEmission"), AmbientEmission);
            }
            return Piece;
        };

        // Deux meshes partagent le meme pivot : un arc laque continu et deux
        // poles blancs. La courbe, les biseaux et l'epaisseur reagissent donc
        // vraiment a Lumen/RT au lieu de simuler un U avec des rectangles.
        AddMagnetMesh(TEXT("Body"), MagnetBodyArtMesh, Red, 0.52f, 0.15f, 0.48f);
        AddMagnetMesh(TEXT("Tips"), MagnetTipsArtMesh, WhiteTip, 0.78f, 0.08f, 0.30f);
    }
    // Portique d'arrivee du kit Blender (montants biseautes + linteau) a
    // l'echelle de la section ; l'« ultimate_finish » du stage 50 est en OR.
    auto AddFinishGantry = [this](const FString& Name, const float Z, const bool bUltimate)
    {
        const FLinearColor FinishColor = bUltimate
            ? FLinearColor(1.0f, 0.85f, 0.30f)
            : FLinearColor(0.42f, 1.0f, 0.72f);
        UStaticMeshComponent* Gantry = AddLevelBox(
            Name, Z, FVector::ZeroVector, FVector(100.0f), FinishColor, true);
        if (FinishArtMesh != nullptr)
        {
            // L'import FBX du portique garde X auteur = X Unreal : sans le
            // yaw de 90 degres, la largeur du portique partait dans la
            // PROFONDEUR (colonne pleine au milieu du couloir, vu en QA).
            const FVector2D WorldHalfExt = CurrentWorldHalfExtents();
            Gantry->SetStaticMesh(FinishArtMesh);
            Gantry->SetRelativeRotation(FRotator(0.0f, 90.0f, 0.0f));
            Gantry->SetRelativeScale3D(FVector(
                WorldHalfExt.X * 2.0f / 100.0f,
                1.0f,
                WorldHalfExt.Y * 2.0f / 100.0f));
        }
        // Habillage ligne d'arrivee (revue artistique Codex 17/07) : damier
        // au sol sous l'arche + balises d'approche laterales. Statique et
        // sobre — la lecture « arrivee » vient du motif, pas d'un clignotant.
        const FVector2D FinishHalf = CurrentWorldHalfExtents();
        const FLinearColor CheckerBright = bUltimate
            ? FLinearColor(1.0f, 0.86f, 0.42f)
            : FLinearColor(0.92f, 0.98f, 1.0f);
        const FLinearColor CheckerDark(0.045f, 0.045f, 0.065f);
        constexpr int32 CheckerCells = 12;
        const float CellWidth = FinishHalf.X * 2.0f / CheckerCells;
        for (int32 Row = 0; Row < 2; ++Row)
        {
            for (int32 Cell = 0; Cell < CheckerCells; ++Cell)
            {
                const bool bBright = (Cell + Row) % 2 == 0;
                // Posee AU-DESSUS des tuiles de sol (top ~6 uu) : a 2.6 le
                // damier etait englouti sous le sol (vu en capture QA).
                AddLevelBox(
                    FString::Printf(TEXT("%s_Damier_%d_%d"), *Name, Row, Cell),
                    Z - 34.0f + static_cast<float>(Row) * 28.0f,
                    FVector(
                        0.0f,
                        -FinishHalf.X + (static_cast<float>(Cell) + 0.5f) * CellWidth,
                        -FinishHalf.Y + 7.4f),
                    FVector(26.0f, CellWidth - 4.0f, 2.4f),
                    bBright ? CheckerBright : CheckerDark,
                    bBright);
            }
        }
        // Balises : 5 paires de plots bas dont l'emissif MONTE vers l'arche
        // (gradient fige = onde lisible sans animation par tick).
        const FLinearColor PlotBase = bUltimate
            ? FLinearColor(1.0f, 0.76f, 0.28f)
            : FLinearColor(0.55f, 1.0f, 0.94f);
        // Taille relevee (16x16x40) : a 10x10x18 les plots disparaissaient
        // dans un couloir de 1100+ de large (vu en capture QA).
        for (int32 Plot = 0; Plot < 5; ++Plot)
        {
            const float PlotZ = Z - 300.0f + static_cast<float>(Plot) * 72.0f;
            const FLinearColor PlotColor = PlotBase * (0.50f + 0.16f * static_cast<float>(Plot));
            AddLevelBox(
                FString::Printf(TEXT("%s_BaliseG_%d"), *Name, Plot),
                PlotZ,
                FVector(0.0f, -FinishHalf.X + 30.0f, -FinishHalf.Y + 22.0f),
                FVector(16.0f, 16.0f, 40.0f),
                PlotColor,
                true);
            AddLevelBox(
                FString::Printf(TEXT("%s_BaliseD_%d"), *Name, Plot),
                PlotZ,
                FVector(0.0f, FinishHalf.X - 30.0f, -FinishHalf.Y + 22.0f),
                FVector(16.0f, 16.0f, 40.0f),
                PlotColor,
                true);
        }
        return Gantry;
    };
    for (int32 Index = 0; Index < Stage.Finishes.Num(); ++Index)
    {
        AddFinishGantry(
            FString::Printf(TEXT("Finish_%d"), Index),
            Stage.Finishes[Index].Z,
            Stage.Finishes[Index].Id.Contains(TEXT("ultimate")));
    }
    if (Stage.Finishes.IsEmpty())
    {
        AddFinishGantry(TEXT("FinishAuto"), Stage.Span - 240.0f, false);
    }

    if (bEditorActive && SectionSlot == 0)
    {
        // Godot ne montre le plan 6x8 que pendant la pose. En sélection ou
        // avec l'outil Ouverture, la grille noire masquait inutilement le
        // niveau et donnait l'impression d'une cage devant le joueur.
        if (EditorTool != ERicocheyEditorTool::Select
            && EditorTool != ERicocheyEditorTool::Opening)
        {
            const FLinearColor GridColor(0.02f, 0.30f, 0.38f);
            const float GridDepth = EditorDepth - 6.0f;
            for (int32 Column = 1; Column < 6; ++Column)
            {
                const float X = -WorldHalf.X + Column * (WorldHalf.X * 2.0f / 6.0f);
                AddLevelBox(FString::Printf(TEXT("EditorGridV_%d"), Column), GridDepth,
                    FVector(0.0f, X, 0.0f), FVector(6.0f, 2.0f, WorldHalf.Y * 2.0f), GridColor, true);
            }
            for (int32 Row = 1; Row < 8; ++Row)
            {
                const float Y = -WorldHalf.Y + Row * (WorldHalf.Y * 2.0f / 8.0f);
                AddLevelBox(FString::Printf(TEXT("EditorGridH_%d"), Row), GridDepth,
                    FVector(0.0f, 0.0f, -Y), FVector(6.0f, WorldHalf.X * 2.0f, 2.0f), GridColor, true);
            }
        }

        auto AddSelectionFrame = [this](const FString& Prefix, const float Z, const float X, const float Y,
            const float Width, const float Height, const FLinearColor& Selection)
        {
            const float HalfWidth = FMath::Max(60.0f, Width * 0.5f);
            const float HalfHeight = FMath::Max(60.0f, Height * 0.5f);
            AddLevelBox(Prefix + TEXT("_T"), Z, FVector(0.0f, X, -Y + HalfHeight),
                FVector(8.0f, HalfWidth * 2.0f + 10.0f, 4.0f), Selection, true);
            AddLevelBox(Prefix + TEXT("_B"), Z, FVector(0.0f, X, -Y - HalfHeight),
                FVector(8.0f, HalfWidth * 2.0f + 10.0f, 4.0f), Selection, true);
            AddLevelBox(Prefix + TEXT("_L"), Z, FVector(0.0f, X - HalfWidth, -Y),
                FVector(8.0f, 4.0f, HalfHeight * 2.0f + 10.0f), Selection, true);
            AddLevelBox(Prefix + TEXT("_R"), Z, FVector(0.0f, X + HalfWidth, -Y),
                FVector(8.0f, 4.0f, HalfHeight * 2.0f + 10.0f), Selection, true);
        };

        if (SelectedEditorType == 0 && Stage.Gates.IsValidIndex(SelectedEditorIndex))
        {
            const FRicocheyGateData& Item = Stage.Gates[SelectedEditorIndex];
            const FRicocheyHoleData* Hole = Item.Holes.IsValidIndex(SelectedEditorSubIndex)
                ? &Item.Holes[SelectedEditorSubIndex] : nullptr;
            AddSelectionFrame(TEXT("EditorSelectedGate"), Item.Z - Item.Thickness * 0.58f,
                Hole != nullptr ? Hole->X : 0.0f, Hole != nullptr ? Hole->Y : 0.0f,
                Hole != nullptr ? Hole->Width : WorldHalf.X * 2.0f,
                Hole != nullptr ? Hole->Height : WorldHalf.Y * 2.0f,
                Hole != nullptr ? FLinearColor(0.20f, 1.0f, 0.70f) : FLinearColor(1.0f, 0.82f, 0.22f));
        }
        else if (SelectedEditorType == 1 && Stage.Obstacles.IsValidIndex(SelectedEditorIndex))
        {
            const FRicocheyObstacleData& Item = Stage.Obstacles[SelectedEditorIndex];
            const float GizmoDepth = Item.Z - 8.0f;
            AddSelectionFrame(TEXT("EditorSelectedObstacle"), GizmoDepth,
                Item.X, Item.Y, Item.Width, Item.Height, FLinearColor(0.10f, 1.0f, 1.0f));

            // Poignees exactes de l'atelier Godot : quatre carres jaunes de
            // redimensionnement et un carre cyan central de deplacement.
            constexpr float HandleSize = 136.0f;
            const float HalfItemWidth = Item.Width * 0.5f;
            const float HalfItemHeight = Item.Height * 0.5f;
            // L'exposition ACES d'Unreal desature davantage que le canvas
            // unshaded Godot. Ces primaires compensent ce passage et rendent
            // a l'ecran le jaune/cyan de la capture de reference.
            const FLinearColor HandleYellow(1.0f, 0.58f, 0.02f);
            const FLinearColor HandleCyan(0.10f, 0.78f, 0.78f);
            auto AddHandle = [this, GizmoDepth, HandleSize](
                const FString& Name,
                const float X,
                const float Y,
                const FLinearColor& Fill)
            {
                AddLevelBox(Name + TEXT("_Border"), GizmoDepth - 2.0f,
                    FVector(0.0f, X, -Y), FVector(5.0f, HandleSize + 8.0f, HandleSize + 8.0f),
                    FLinearColor::White, true);
                AddLevelBox(Name + TEXT("_Fill"), GizmoDepth - 4.0f,
                    FVector(0.0f, X, -Y), FVector(5.0f, HandleSize, HandleSize), Fill, true);
            };
            int32 HandleIndex = 0;
            for (const float XSign : {-1.0f, 1.0f})
            {
                for (const float YSign : {-1.0f, 1.0f})
                {
                    AddHandle(
                        FString::Printf(TEXT("EditorObstacleHandle_%d"), HandleIndex++),
                        Item.X + XSign * HalfItemWidth,
                        Item.Y + YSign * HalfItemHeight,
                        HandleYellow);
                }
            }
            AddHandle(TEXT("EditorObstacleHandle_Center"), Item.X, Item.Y, HandleCyan);
        }
        else if (SelectedEditorType == 2 && Stage.PowerUps.IsValidIndex(SelectedEditorIndex))
        {
            const FRicocheyPowerUpData& Item = Stage.PowerUps[SelectedEditorIndex];
            AddSelectionFrame(TEXT("EditorSelectedPower"), Item.Z - 55.0f, Item.X, Item.Y, 125.0f, 125.0f,
                FLinearColor(1.0f, 0.82f, 0.22f));
        }
        else if (SelectedEditorType == 3 && Stage.Magnets.IsValidIndex(SelectedEditorIndex))
        {
            const FRicocheyMagnetData& Item = Stage.Magnets[SelectedEditorIndex];
            AddSelectionFrame(TEXT("EditorSelectedMagnet"), Item.Z - 80.0f, Item.X, Item.Y, 240.0f, 220.0f,
                FLinearColor(1.0f, 0.18f, 0.14f));
        }
        else if (SelectedEditorType == 4 && Stage.Finishes.IsValidIndex(SelectedEditorIndex))
        {
            AddSelectionFrame(TEXT("EditorSelectedFinish"), Stage.Finishes[SelectedEditorIndex].Z - 28.0f,
                0.0f, 0.0f, 700.0f, 840.0f, FLinearColor(0.30f, 1.0f, 0.62f));
        }
    }

    ActiveBuildSlot = 0;
}

int32 ARicocheyTunnelPawn::NextStageIndexForWindow() const
{
    // Tranche lointaine = le stage qui sera VRAIMENT joue ensuite.
    // Episode/Daily : le suivant, et rien apres le dernier (stage 49 -> 50 :
    // pas de stage 51, le couloir se termine dans le fog). Infini : stride 7,
    // comme AdvanceStage ; la position visuelle reste base locale + span,
    // jamais un z cumule du pack. Menu et atelier : une seule tranche.
    if (!bRunActive || bEditorActive || LevelPack.Num() <= 0)
    {
        return INDEX_NONE;
    }
    if (CurrentMode == ERicocheyRunMode::Infinite)
    {
        return (CurrentStageIndex + 7) % LevelPack.Num();
    }
    return CurrentStageIndex + 1 < LevelPack.Num() ? CurrentStageIndex + 1 : INDEX_NONE;
}

FLinearColor ARicocheyTunnelPawn::SectionNeonAtDepth(const float CorridorDepth) const
{
    // La teinte appartient a la position : la frontiere (z == base) est dans
    // la tranche suivante ; au-dela de la fenetre, la derniere tranche
    // construite s'etend jusqu'au bout du draw.
    for (int32 Index = CorridorSections.Num() - 1; Index >= 0; --Index)
    {
        if (Index == 0 || CorridorDepth >= CorridorSections[Index].BaseDepth)
        {
            return CorridorSections[Index].Neon;
        }
    }
    return FLinearColor(0.3f, 0.2f, 0.9f);
}

void ARicocheyTunnelPawn::ResetGateTraversalState()
{
    if (!LevelPack.IsValidIndex(CurrentStageIndex))
    {
        GateTraversalStates.Reset();
        ObstacleTraversalStates.Reset();
        ObstacleHitPoints.Reset();
        ObstacleBrokenStates.Reset();
        GateImpactFlash.Reset();
        return;
    }
    const FRicocheyStageData& Stage = LevelPack.Stage(CurrentStageIndex);
    const FRicocheySimulationState& State = Simulation.GetState();
    const double AbsoluteDepth = State.Travel + State.BallDepth;
    const bool bMovingForward = State.Speed + State.BallDepthVelocity >= 0.0f;

    // Injection du contenu actif du stage dans la simulation : bonus
    // ramassables et aimants qui devient la balle (bases oracle, vague 1).
    TArray<FRicocheySimPowerUp> SimPowerUps;
    SimPowerUps.Reserve(Stage.PowerUps.Num());
    for (const FRicocheyPowerUpData& Item : Stage.PowerUps)
    {
        FRicocheySimPowerUp PowerUp;
        PowerUp.X = Item.X;
        PowerUp.Y = Item.Y;
        PowerUp.Z = Item.Z;
        PowerUp.Kind = Item.Kind.Equals(TEXT("life"), ESearchCase::IgnoreCase) ? ERicocheyPowerUpKind::Life
            : Item.Kind.Equals(TEXT("bigger"), ESearchCase::IgnoreCase) ? ERicocheyPowerUpKind::Bigger
            : Item.Kind.Equals(TEXT("smaller"), ESearchCase::IgnoreCase) ? ERicocheyPowerUpKind::Smaller
            : Item.Kind.Equals(TEXT("x2"), ESearchCase::IgnoreCase) ? ERicocheyPowerUpKind::X2
            : Item.Kind.Equals(TEXT("shield"), ESearchCase::IgnoreCase) ? ERicocheyPowerUpKind::Shield
            : Item.Kind.Equals(TEXT("fog"), ESearchCase::IgnoreCase) ? ERicocheyPowerUpKind::Fog
            : Item.Kind.Equals(TEXT("glue"), ESearchCase::IgnoreCase) ? ERicocheyPowerUpKind::Glue
            : Item.Kind.Equals(TEXT("slow"), ESearchCase::IgnoreCase) ? ERicocheyPowerUpKind::Slow
            : Item.Kind.Equals(TEXT("fast"), ESearchCase::IgnoreCase) ? ERicocheyPowerUpKind::Fast
            : Item.Kind.Equals(TEXT("pierce"), ESearchCase::IgnoreCase) ? ERicocheyPowerUpKind::Pierce
            : Item.Kind.Equals(TEXT("multi"), ESearchCase::IgnoreCase) ? ERicocheyPowerUpKind::Multi
            : Item.Kind.Equals(TEXT("twin"), ESearchCase::IgnoreCase) ? ERicocheyPowerUpKind::Twin
            : ERicocheyPowerUpKind::Other;
        SimPowerUps.Add(PowerUp);
    }
    TArray<FRicocheySimMagnet> SimMagnets;
    SimMagnets.Reserve(Stage.Magnets.Num());
    for (const FRicocheyMagnetData& Item : Stage.Magnets)
    {
        FRicocheySimMagnet Magnet;
        Magnet.X = Item.X;
        Magnet.Y = Item.Y;
        Magnet.Z = Item.Z;
        Magnet.Side = -1; // aimants d'atelier : attraction vers leur point
        Magnet.Reach = FMath::Max(40.0f, Item.Reach);
        Magnet.Strength = Item.Strength;
        SimMagnets.Add(Magnet);
    }
    Simulation.SetStagePayload(SimPowerUps, SimMagnets);

    GateImpactFlash.Init(0.0f, Stage.Gates.Num());
    GateTraversalStates.SetNumUninitialized(Stage.Gates.Num());
    for (int32 GateIndex = 0; GateIndex < Stage.Gates.Num(); ++GateIndex)
    {
        const FRicocheyGateData& Gate = Stage.Gates[GateIndex];
        const double FrontContact = Gate.Z - BallRadius;
        const double BackContact = Gate.Z + FMath::Clamp(Gate.Thickness, 40.0f, 700.0f) + BallRadius;
        if (AbsoluteDepth < FrontContact)
        {
            GateTraversalStates[GateIndex] = GateBefore;
        }
        else if (AbsoluteDepth > BackContact)
        {
            // A runtime/QA reset beyond a gate must neither collide with it nor
            // award its score retroactively.
            GateTraversalStates[GateIndex] = GateAfter | GateScoredMask;
        }
        else
        {
            GateTraversalStates[GateIndex] = bMovingForward ? GateInsideForward : GateInsideReverse;
        }
    }

    ObstacleTraversalStates.SetNumUninitialized(Stage.Obstacles.Num());
    ObstacleHitPoints.SetNumUninitialized(Stage.Obstacles.Num());
    ObstacleBrokenStates.Init(false, Stage.Obstacles.Num());
    for (int32 ObstacleIndex = 0; ObstacleIndex < Stage.Obstacles.Num(); ++ObstacleIndex)
    {
        const FRicocheyObstacleData& Obstacle = Stage.Obstacles[ObstacleIndex];
        const double FrontContact = Obstacle.Z - BallRadius;
        const double BackContact = Obstacle.Z
            + FMath::Clamp(Obstacle.Depth, 10.0f, 700.0f)
            + BallRadius;
        if (AbsoluteDepth < FrontContact)
        {
            ObstacleTraversalStates[ObstacleIndex] = GateBefore;
        }
        else if (AbsoluteDepth > BackContact)
        {
            ObstacleTraversalStates[ObstacleIndex] = GateAfter;
        }
        else
        {
            ObstacleTraversalStates[ObstacleIndex] = bMovingForward ? GateInsideForward : GateInsideReverse;
        }
        ObstacleHitPoints[ObstacleIndex] = Obstacle.bBreakable
            ? FMath::Max(1, Obstacle.HitPoints)
            : 0;
    }
}

void ARicocheyTunnelPawn::ProcessStageProgress(
    const FRicocheySimulationState& Previous,
    const FRicocheySimulationState& Current)
{
    if (!LevelPack.IsValidIndex(CurrentStageIndex))
    {
        return;
    }
    const FRicocheyStageData& Stage = LevelPack.Stage(CurrentStageIndex);
    if (GateTraversalStates.Num() != Stage.Gates.Num()
        || ObstacleTraversalStates.Num() != Stage.Obstacles.Num()
        || ObstacleHitPoints.Num() != Stage.Obstacles.Num()
        || ObstacleBrokenStates.Num() != Stage.Obstacles.Num())
    {
        ResetGateTraversalState();
    }
    // Balle COLLEE (glue) : elle vit sur la raquette, HORS des collisions —
    // sans cette garde, une balle collee en vol dans l'epaisseur d'une porte
    // declenchait un hit PAR TICK (95k bonks, joueur fige, run E1 casse).
    // Les etats de traversee sont recales aux transitions collage/relance.
    if (Current.bBallStuck != Previous.bBallStuck)
    {
        ResetGateTraversalState();
    }
    const bool bBallCollisions = !Current.bBallStuck && !Previous.bBallStuck;
    const double PreviousAbsoluteDepth = Previous.Travel + Previous.BallDepth;
    const double CurrentAbsoluteDepth = Current.Travel + Current.BallDepth;
    const double DepthDelta = CurrentAbsoluteDepth - PreviousAbsoluteDepth;
    const FVector2D WorldHalf = CurrentWorldHalfExtents();
    bool bResolvedHit = false;
    if (bBallCollisions && FMath::Abs(DepthDelta) > UE_DOUBLE_SMALL_NUMBER)
    {
        const bool bForward = DepthDelta > 0.0;
        auto Crosses = [PreviousAbsoluteDepth, CurrentAbsoluteDepth, bForward](const double Plane)
        {
            return bForward
                ? PreviousAbsoluteDepth < Plane && CurrentAbsoluteDepth >= Plane
                : PreviousAbsoluteDepth > Plane && CurrentAbsoluteDepth <= Plane;
        };
        for (int32 GateIndex = 0; GateIndex < Stage.Gates.Num() && !bResolvedHit; ++GateIndex)
        {
            uint8& Traversal = GateTraversalStates[GateIndex];
            const FRicocheyGateData& Gate = Stage.Gates[GateIndex];
            const double Front = Gate.Z;
            const double Back = Gate.Z + FMath::Clamp(Gate.Thickness, 40.0f, 700.0f);
            auto Location = [&Traversal]()
            {
                return Traversal & GateLocationMask;
            };
            auto SetLocation = [&Traversal](const uint8 NewLocation)
            {
                Traversal = (Traversal & GateScoredMask) | NewLocation;
            };
            auto RegisterPassOnce = [&Traversal, this]()
            {
                if ((Traversal & GateScoredMask) == 0)
                {
                    Simulation.RegisterGatePass();
                    Traversal |= GateScoredMask;
                }
            };

            // Restore a coherent location if a QA pose or a future teleport
            // starts while the sphere intersects the slab volume.
            // Une balle encore AU PLAN RAQUETTE (depth <= rayon) n'est pas
            // « dans la dalle » : quand le joueur colle un mur, la marge de
            // rayon recouvrait la raquette et la requalification + le check
            // interieur matraquaient un hit PAR TICK en ecrasant le renvoi
            // du catch (grind de 95k hits au stage 3, joueur fige).
            const bool bBallClearOfPaddle = Current.BallDepth > BallRadius;
            if (Location() == GateBefore
                && bBallClearOfPaddle
                && PreviousAbsoluteDepth >= Front - BallRadius
                && PreviousAbsoluteDepth <= Back + BallRadius)
            {
                SetLocation(bForward ? GateInsideForward : GateInsideReverse);
            }
            if (Location() == GateAfter && bForward)
            {
                continue;
            }
            if (Location() == GateBefore && !bForward)
            {
                continue;
            }
            FVector2D EvaluatedImpactPoint = FVector2D::ZeroVector;
            auto OpeningPassesAt = [&](const double Plane)
            {
                const double RawAlpha = (Plane - PreviousAbsoluteDepth) / DepthDelta;
                const double Alpha = FMath::Clamp(RawAlpha, 0.0, 1.0);
                const FVector2D BallAtPlane = FMath::Lerp(Previous.Ball, Current.Ball, static_cast<float>(Alpha));
                // Simulation Y is up, while authored level Y is down.
                EvaluatedImpactPoint = FVector2D(
                    BallAtPlane.X * FMath::Max(40.0f, WorldHalf.X - BallRadius),
                    -BallAtPlane.Y * FMath::Max(40.0f, WorldHalf.Y - BallRadius));
                const float ImpactTime = static_cast<float>(
                    (static_cast<double>(Previous.Tick) + Alpha) * FRicocheySimulation::FixedDeltaSeconds);
                return BallFitsOpening(Gate, EvaluatedImpactPoint, ImpactTime, WorldHalf);
            };
            auto ResolveHit = [&](const double ContactDepth, const bool bReflectForward)
            {
#if !UE_BUILD_SHIPPING
                if (bAutoPilot && (AutoPilotDeathsGate % 512) == 0)
                {
                    UE_LOG(LogTemp, Display,
                        TEXT("RICOCHEY_GATEHIT_DBG gate=%d frontZ=%.0f backZ=%.0f travel=%.0f prevDepth=%.1f curDepth=%.1f ballLat=(%.2f,%.2f) holes=%d fwd=%d tick=%lld"),
                        GateIndex, Gate.Z, Gate.Z + Gate.Thickness,
                        static_cast<float>(Current.Travel),
                        static_cast<float>(Previous.BallDepth), static_cast<float>(Current.BallDepth),
                        static_cast<float>(Current.Ball.X), static_cast<float>(Current.Ball.Y),
                        Gate.Holes.Num(), bForward ? 1 : 0, Current.Tick);
                }
#endif
                Simulation.ResolveGateLongitudinalHit(ContactDepth, bReflectForward);
                Simulation.RegisterGateHit(IsGodMode());
                const FName SurfaceToken = GateSurfaceTokens.IsValidIndex(GateIndex)
                    ? GateSurfaceTokens[GateIndex]
                    : FName(FRicocheySurfaceCatalog::EffectiveToken(
                        Gate.Cover,
                        Stage.Theme.Wall,
                        CurrentStageIndex,
                        GateIndex));
                PlaySurfaceImpact(ERicocheyImpactSound::Gate, SurfaceToken, 0.94f, &Gate);
                // FX au point de contact reel de la dalle (shake/vibration
                // arrivent par l'evenement GateHit, pas ici).
                if (GateImpactFlash.IsValidIndex(GateIndex))
                {
                    GateImpactFlash[GateIndex] = 1.0f;
                }
                TriggerImpactFx(
                    ContactDepth,
                    FVector2D(EvaluatedImpactPoint.X, -EvaluatedImpactPoint.Y),
                    GateFillBaseColors.IsValidIndex(GateIndex)
                        ? GateFillBaseColors[GateIndex]
                        : CurrentThemeColor(1.0f),
                    1.0f,
                    0.0f,
                    16);
                bResolvedHit = true;
            };

            if (bForward)
            {
                if (Location() == GateBefore && Crosses(Front - BallRadius))
                {
                    if (OpeningPassesAt(Front))
                    {
                        SetLocation(GateInsideForward);
                    }
                    else
                    {
                        ResolveHit(Front - BallRadius - 0.5, false);
                        continue;
                    }
                }
                if ((Location() == GateInsideForward || Location() == GateInsideReverse)
                    && Crosses(Back - BallRadius))
                {
                    if (!OpeningPassesAt(Back))
                    {
                        ResolveHit(Back - BallRadius - 0.5, false);
                    }
                }
                if ((Location() == GateInsideForward || Location() == GateInsideReverse)
                    && Crosses(Back + BallRadius))
                {
                    RegisterPassOnce();
                    SetLocation(GateAfter);
                }
            }
            else
            {
                if (Location() == GateAfter && Crosses(Back + BallRadius))
                {
                    if (OpeningPassesAt(Back))
                    {
                        SetLocation(GateInsideReverse);
                    }
                    else
                    {
                        ResolveHit(Back + BallRadius + 0.5, true);
                        continue;
                    }
                }
                if ((Location() == GateInsideForward || Location() == GateInsideReverse)
                    && Crosses(Front + BallRadius))
                {
                    if (!OpeningPassesAt(Front))
                    {
                        ResolveHit(Front + BallRadius + 0.5, true);
                    }
                }
                if ((Location() == GateInsideForward || Location() == GateInsideReverse)
                    && Crosses(Front - BallRadius))
                {
                    SetLocation(GateBefore);
                }
            }

            // Keep testing while the complete sphere is inside a thick slab.
            // Dynamic doors may close around it and shaped tunnels have real
            // lateral walls in the render geometry.
            if (!bResolvedHit
                && bBallClearOfPaddle
                && (Location() == GateInsideForward || Location() == GateInsideReverse)
                && CurrentAbsoluteDepth > Front - BallRadius
                && CurrentAbsoluteDepth < Back + BallRadius)
            {
                const FVector2D CurrentPoint(
                    Current.Ball.X * FMath::Max(40.0f, WorldHalf.X - BallRadius),
                    -Current.Ball.Y * FMath::Max(40.0f, WorldHalf.Y - BallRadius));
                const float CurrentTime = static_cast<float>(
                    Current.Tick * FRicocheySimulation::FixedDeltaSeconds);
                if (!BallFitsOpening(Gate, CurrentPoint, CurrentTime, WorldHalf))
                {
                    const bool bEnteredFromBack = Location() == GateInsideReverse;
                    ResolveHit(
                        bEnteredFromBack ? Back + BallRadius + 0.5 : Front - BallRadius - 0.5,
                        bEnteredFromBack);
                }
            }
        }

        for (int32 ObstacleIndex = 0;
            ObstacleIndex < Stage.Obstacles.Num() && !bResolvedHit;
            ++ObstacleIndex)
        {
            if (ObstacleBrokenStates[ObstacleIndex])
            {
                continue;
            }
            uint8& Traversal = ObstacleTraversalStates[ObstacleIndex];
            const FRicocheyObstacleData& Obstacle = Stage.Obstacles[ObstacleIndex];
            const double Front = Obstacle.Z;
            const double Back = Obstacle.Z + FMath::Clamp(Obstacle.Depth, 10.0f, 700.0f);
            auto Location = [&Traversal]()
            {
                return Traversal & GateLocationMask;
            };
            auto SetLocation = [&Traversal](const uint8 NewLocation)
            {
                Traversal = NewLocation;
            };
            // Meme garde que les portes (grind 95k, 16/07) : une balle encore
            // AU PLAN RAQUETTE n'est pas « dans la dalle ». Sans elle, un
            // obstacle au ras du joueur matraque un hit PAR TICK en ecrasant
            // le renvoi du catch (revu au stage 46 : catches par tick,
            // gate_hits=0, balle figee, mort au chrono en boucle).
            const bool bBallClearOfPaddle = Current.BallDepth > BallRadius;
            if (Location() == GateBefore
                && bBallClearOfPaddle
                && PreviousAbsoluteDepth >= Front - BallRadius
                && PreviousAbsoluteDepth <= Back + BallRadius)
            {
                SetLocation(bForward ? GateInsideForward : GateInsideReverse);
            }
            if ((Location() == GateAfter && bForward) || (Location() == GateBefore && !bForward))
            {
                continue;
            }

            auto ObstacleHitAt = [&](const double Plane)
            {
                const double RawAlpha = (Plane - PreviousAbsoluteDepth) / DepthDelta;
                const double Alpha = FMath::Clamp(RawAlpha, 0.0, 1.0);
                const FVector2D BallAtPlane = FMath::Lerp(
                    Previous.Ball,
                    Current.Ball,
                    static_cast<float>(Alpha));
                const FVector2D ImpactPoint(
                    BallAtPlane.X * FMath::Max(40.0f, WorldHalf.X - BallRadius),
                    -BallAtPlane.Y * FMath::Max(40.0f, WorldHalf.Y - BallRadius));
                const float ImpactTime = static_cast<float>(
                    (static_cast<double>(Previous.Tick) + Alpha)
                    * FRicocheySimulation::FixedDeltaSeconds);
                return BallHitsObstacle(Obstacle, ImpactPoint, ImpactTime, WorldHalf);
            };
            auto ResolveObstacleHit = [&](const double ContactDepth, const bool bReflectForward)
            {
                // PERCE (game.gd:1508-1510) : pendant pierceT la balle DETRUIT
                // les obstacles non-boss et CONTINUE sans rebondir.
                if (Simulation.GetState().PierceTime > 0.0f
                    && !Obstacle.Kind.Equals(TEXT("boss"), ESearchCase::IgnoreCase))
                {
                    ObstacleHitPoints[ObstacleIndex] = 0;
                    ObstacleBrokenStates[ObstacleIndex] = true;
                    Simulation.RegisterBrickDamage(true);
                    PlaySurfaceImpact(ERicocheyImpactSound::Break, ActiveStageSurfaceToken, 0.95f);
                    const FVector2D PierceContact(
                        Current.Ball.X * FMath::Max(40.0f, WorldHalf.X - BallRadius),
                        Current.Ball.Y * FMath::Max(40.0f, WorldHalf.Y - BallRadius));
                    TriggerImpactFx(ContactDepth, PierceContact, ActiveStageSurfaceTint, 1.0f, 0.40f, 26);
                    SetLocation(bForward ? GateAfter : GateBefore);
                    bResolvedHit = true;
                    return;
                }
                bool bJustBroken = false;
                if (Obstacle.bBreakable && ObstacleHitPoints[ObstacleIndex] > 0)
                {
                    --ObstacleHitPoints[ObstacleIndex];
                    ObstacleBrokenStates[ObstacleIndex] = ObstacleHitPoints[ObstacleIndex] <= 0;
                    bJustBroken = ObstacleBrokenStates[ObstacleIndex];
                    // Bareme de l'oracle : 75 pts l'impact, 100 pts la casse.
                    Simulation.RegisterBrickDamage(bJustBroken);
                }
                Simulation.ResolveObstacleLongitudinalHit(
                    ContactDepth,
                    bReflectForward,
                    Obstacle.Kind.Equals(TEXT("bumper"), ESearchCase::IgnoreCase));
                const ERicocheyImpactSound ImpactSound =
                    Obstacle.Kind.Equals(TEXT("electric"), ESearchCase::IgnoreCase)
                    ? ERicocheyImpactSound::Electric
                    : bJustBroken ? ERicocheyImpactSound::Break : ERicocheyImpactSound::Obstacle;
                PlaySurfaceImpact(
                    ImpactSound,
                    ActiveStageSurfaceToken,
                    Obstacle.Kind.Equals(TEXT("electric"), ESearchCase::IgnoreCase) ? 1.0f : 0.86f);
                const FVector2D ContactPoint(
                    Current.Ball.X * FMath::Max(40.0f, WorldHalf.X - BallRadius),
                    Current.Ball.Y * FMath::Max(40.0f, WorldHalf.Y - BallRadius));
                TriggerImpactFx(
                    ContactDepth,
                    ContactPoint,
                    ActiveStageSurfaceTint,
                    bJustBroken ? 1.0f : 0.75f,
                    bJustBroken ? 0.40f : 0.0f,
                    bJustBroken ? 26 : 10);
                SetLocation(bReflectForward ? GateAfter : GateBefore);
                bResolvedHit = true;
            };

            if (bForward)
            {
                if (Location() == GateBefore && Crosses(Front - BallRadius))
                {
                    if (ObstacleHitAt(Front))
                    {
                        ResolveObstacleHit(Front - BallRadius - 0.5, false);
                    }
                    else
                    {
                        SetLocation(GateInsideForward);
                    }
                }
                if ((Location() == GateInsideForward || Location() == GateInsideReverse)
                    && Crosses(Back + BallRadius))
                {
                    SetLocation(GateAfter);
                }
            }
            else
            {
                if (Location() == GateAfter && Crosses(Back + BallRadius))
                {
                    if (ObstacleHitAt(Back))
                    {
                        ResolveObstacleHit(Back + BallRadius + 0.5, true);
                    }
                    else
                    {
                        SetLocation(GateInsideReverse);
                    }
                }
                if ((Location() == GateInsideForward || Location() == GateInsideReverse)
                    && Crosses(Front - BallRadius))
                {
                    SetLocation(GateBefore);
                }
            }

            // A moving obstacle can sweep laterally over the ball after the
            // front face was avoided. Resolve conservatively toward the side
            // from which the ball entered; this prevents tunnelling without
            // inventing an invisible transverse wall.
            if (!bResolvedHit
                && bBallClearOfPaddle
                && (Location() == GateInsideForward || Location() == GateInsideReverse)
                && CurrentAbsoluteDepth > Front - BallRadius
                && CurrentAbsoluteDepth < Back + BallRadius)
            {
                const FVector2D CurrentPoint(
                    Current.Ball.X * FMath::Max(40.0f, WorldHalf.X - BallRadius),
                    -Current.Ball.Y * FMath::Max(40.0f, WorldHalf.Y - BallRadius));
                const float CurrentTime = static_cast<float>(
                    Current.Tick * FRicocheySimulation::FixedDeltaSeconds);
                if (BallHitsObstacle(Obstacle, CurrentPoint, CurrentTime, WorldHalf))
                {
                    const bool bEnteredFromBack = Location() == GateInsideReverse;
                    ResolveObstacleHit(
                        bEnteredFromBack ? Back + BallRadius + 0.5 : Front - BallRadius - 0.5,
                        bEnteredFromBack);
                }
            }
        }
    }
    // Vague 3 : collisions SIMPLIFIEES des balles extras (bonus Multi) —
    // crossing exact par plan, sans machine d'etats (elles sont ephemeres).
    // Elles rebondissent sur les portes fermees et les obstacles pleins,
    // cassent les briques au bareme oracle, profitent de la perce et des
    // bumpers ; JAMAIS de RegisterGateHit (pas de recul du joueur).
    if (!Current.ExtraBalls.IsEmpty()
        && Previous.ExtraBalls.Num() == Current.ExtraBalls.Num())
    {
        const float NowSeconds = static_cast<float>(
            Current.Tick * FRicocheySimulation::FixedDeltaSeconds);
        for (int32 ExtraIndex = 0; ExtraIndex < Current.ExtraBalls.Num(); ++ExtraIndex)
        {
            const FRicocheySimExtraBall& PrevExtra = Previous.ExtraBalls[ExtraIndex];
            const FRicocheySimExtraBall& CurExtra = Current.ExtraBalls[ExtraIndex];
            const double PrevAbs = Previous.Travel + PrevExtra.BallDepth;
            const double CurAbs = Current.Travel + CurExtra.BallDepth;
            const double Delta = CurAbs - PrevAbs;
            if (FMath::Abs(Delta) <= UE_DOUBLE_SMALL_NUMBER)
            {
                continue;
            }
            const bool bFwd = Delta > 0.0;
            auto ExtraCrosses = [&](const double Plane)
            {
                return bFwd
                    ? (PrevAbs < Plane && CurAbs >= Plane)
                    : (PrevAbs > Plane && CurAbs <= Plane);
            };
            auto ExtraPointAt = [&](const double Plane)
            {
                const double Alpha = FMath::Clamp((Plane - PrevAbs) / Delta, 0.0, 1.0);
                const FVector2D BallAt = FMath::Lerp(
                    PrevExtra.Ball, CurExtra.Ball, static_cast<float>(Alpha));
                return FVector2D(
                    BallAt.X * FMath::Max(40.0f, WorldHalf.X - BallRadius),
                    -BallAt.Y * FMath::Max(40.0f, WorldHalf.Y - BallRadius));
            };
            bool bResolvedExtra = false;
            for (int32 GateIndex = 0; GateIndex < Stage.Gates.Num() && !bResolvedExtra; ++GateIndex)
            {
                const FRicocheyGateData& Gate = Stage.Gates[GateIndex];
                const double Front = Gate.Z;
                const double Back = Gate.Z + FMath::Clamp(Gate.Thickness, 40.0f, 700.0f);
                const double Plane = bFwd ? Front - BallRadius : Back + BallRadius;
                if (!ExtraCrosses(Plane))
                {
                    continue;
                }
                if (!BallFitsOpening(Gate, ExtraPointAt(Plane), NowSeconds, WorldHalf))
                {
                    Simulation.ResolveExtraBallLongitudinalHit(
                        ExtraIndex,
                        bFwd ? Front - BallRadius - 0.5 : Back + BallRadius + 0.5,
                        !bFwd,
                        false);
                    PlaySurfaceImpact(ERicocheyImpactSound::Gate, ActiveStageSurfaceToken, 0.45f);
                    bResolvedExtra = true;
                }
            }
            for (int32 ObstacleIndex = 0;
                ObstacleIndex < Stage.Obstacles.Num() && !bResolvedExtra;
                ++ObstacleIndex)
            {
                if (ObstacleBrokenStates.IsValidIndex(ObstacleIndex)
                    && ObstacleBrokenStates[ObstacleIndex])
                {
                    continue;
                }
                const FRicocheyObstacleData& Obstacle = Stage.Obstacles[ObstacleIndex];
                const double Front = Obstacle.Z;
                const double Back = Obstacle.Z + FMath::Clamp(Obstacle.Depth, 10.0f, 700.0f);
                const double Plane = bFwd ? Front - BallRadius : Back + BallRadius;
                if (!ExtraCrosses(Plane))
                {
                    continue;
                }
                if (!BallHitsObstacle(Obstacle, ExtraPointAt(Plane), NowSeconds, WorldHalf))
                {
                    continue;
                }
                if (Simulation.GetState().PierceTime > 0.0f
                    && !Obstacle.Kind.Equals(TEXT("boss"), ESearchCase::IgnoreCase))
                {
                    ObstacleHitPoints[ObstacleIndex] = 0;
                    ObstacleBrokenStates[ObstacleIndex] = true;
                    Simulation.RegisterBrickDamage(true);
                    PlaySurfaceImpact(ERicocheyImpactSound::Break, ActiveStageSurfaceToken, 0.7f);
                    bResolvedExtra = true;
                    continue;
                }
                bool bJustBroken = false;
                if (Obstacle.bBreakable && ObstacleHitPoints.IsValidIndex(ObstacleIndex)
                    && ObstacleHitPoints[ObstacleIndex] > 0)
                {
                    --ObstacleHitPoints[ObstacleIndex];
                    ObstacleBrokenStates[ObstacleIndex] = ObstacleHitPoints[ObstacleIndex] <= 0;
                    bJustBroken = ObstacleBrokenStates[ObstacleIndex];
                    Simulation.RegisterBrickDamage(bJustBroken);
                }
                Simulation.ResolveExtraBallLongitudinalHit(
                    ExtraIndex,
                    bFwd ? Front - BallRadius - 0.5 : Back + BallRadius + 0.5,
                    !bFwd,
                    Obstacle.Kind.Equals(TEXT("bumper"), ESearchCase::IgnoreCase));
                PlaySurfaceImpact(
                    bJustBroken ? ERicocheyImpactSound::Break : ERicocheyImpactSound::Obstacle,
                    ActiveStageSurfaceToken, 0.6f);
                bResolvedExtra = true;
            }
        }
    }
    // VERROU une-fois : depuis que la mort ne remet plus le stage a neuf,
    // la condition « 0 vie » reste VRAIE a chaque tick. Sans ce latch, le
    // game over se republiait en boucle (mesure : 13004 evenements en 120 s
    // au harnais QA). Il est leve par RestartAfterGameOver().
    if (Simulation.GetState().Lives <= 0 && !bGameOverLatched)
    {
        bGameOverLatched = true;
#if !UE_BUILD_SHIPPING
        if (bAutoPilot)
        {
            ++AutoPilotGameOvers;
            UE_LOG(LogTemp, Display, TEXT("RICOCHEY_AUTOPILOT gameover stage=%d score=%d"),
                Simulation.GetState().Stage + 1, Simulation.GetState().Score);
        }
#endif
        // Score final, capture AVANT ResetStage (qui remet l'etat a neuf).
        const int32 FinalScore = Simulation.GetState().Score;
        const int32 FinalStage = Simulation.GetState().Stage;
        DangerFlashT = 1.0f;
        RequestShake(0.60f);
        RequestVibration(1.0f, 0.45f);
        // La derniere balle emet deja LOSE via PaddleMiss/Timeout dans ce
        // meme tick. Purger le pool retire ce doublon et garantit qu'aucun
        // ancien rebond en attente ne se libere sous le GAME OVER.
        StopImpactAudioPool();
        LastImpactAudioClock = -10.0f;
        ImpactAudioThisFrame = 0;
        PlayStingerInternal(ERicocheyStinger::GameOver);
        // SIMPLE (David 18/07 : « vire ce delire »). La choregraphie « boule
        // qui traverse la vitre vers la camera » est SUPPRIMEE : perte de la
        // derniere vie -> panneau GAME OVER, point. Pas d'animation, pas de
        // sequencage, pas de gel de simulation.
        // CORRECTIF 03/08 : on NE remet PLUS le stage a neuf ici. Le couloir
        // repartait sous les yeux du joueur avant meme l'annonce (« on perd
        // ca relance puis ca dit perdu »). La simulation reste GELEE sur
        // l'image du drame (le controleur met en pause dans le meme tick) ;
        // la remise a neuf a lieu dans RestartAfterGameOver(), au retry.
        PendingGameOverScore = FinalScore;
        PendingGameOverStage = FinalStage;
    }
    else if (Current.Travel >= Stage.Span)
    {
        AdvanceStage();
    }
}

bool ARicocheyTunnelPawn::BallFitsOpening(
    const FRicocheyGateData& Gate,
    const FVector2D& ImpactPoint,
    const float TimeSeconds,
    const FVector2D& WorldHalf) const
{
    if (IsGodMode())
    {
        return true;
    }
    if (Gate.Holes.IsEmpty())
    {
        return Gate.bBreakable;
    }
    for (const FRicocheyHoleData& Hole : Gate.Holes)
    {
        const FRicocheyHoleData Effective = FRicocheyLevelPack::EffectiveOpening(Hole, TimeSeconds, WorldHalf);
        if (FRicocheyLevelPack::OpeningAdmits(Effective, ImpactPoint, BallRadius))
        {
            return true;
        }
    }
    return false;
}

bool ARicocheyTunnelPawn::BallHitsObstacle(
    const FRicocheyObstacleData& Obstacle,
    const FVector2D& ImpactPoint,
    const float TimeSeconds,
    const FVector2D& WorldHalf) const
{
    return !IsGodMode() && FRicocheyLevelPack::ObstacleContainsBall(
        Obstacle,
        ImpactPoint,
        TimeSeconds,
        WorldHalf,
        BallRadius);
}

void ARicocheyTunnelPawn::AdvanceStage()
{
    if (LevelPack.Num() <= 0 || bVictoryReached)
    {
        return;
    }
    // ULTIMATE LIGHT : franchir le dernier stage d'un episode = victoire
    // (oracle game.gd:759). L'Infini, lui, ne se termine jamais.
    if (CurrentMode != ERicocheyRunMode::Infinite && CurrentStageIndex >= LevelPack.Num() - 1)
    {
        Simulation.RegisterRunWin();
        bVictoryReached = true;
        PendingVictoryScore = Simulation.GetState().Score;
        PendingVictoryStage = CurrentStageIndex;
        StageClearT = 1.0f;
        ImpactFlashT = 1.0f;
        RequestVibration(0.8f, 0.5f);
        PlayStingerInternal(ERicocheyStinger::StageClear);
        return;
    }
    CurrentStageIndex = CurrentMode == ERicocheyRunMode::Infinite
        ? (CurrentStageIndex + 7) % LevelPack.Num()
        : (CurrentStageIndex + 1) % LevelPack.Num();
#if !UE_BUILD_SHIPPING
    if (bAutoPilot)
    {
        ++AutoPilotStagesCleared;
        UE_LOG(LogTemp, Display, TEXT("RICOCHEY_AUTOPILOT cleared stage=%d score=%d lives=%d"),
            CurrentStageIndex, Simulation.GetState().Score, Simulation.GetState().Lives);
    }
#endif
    // Passage vivant : bonus de temps, report plafonne et recovery de
    // chapitre — la balle reste en vol, on ENCHAINE (pas de nouvelle scene).
    Simulation.AdvanceToStage(CurrentStageIndex);
    ResetGateTraversalState();
    RebuildStageVisuals();
    // Marquage discret de la frontiere : petit flash + stinger + vibration.
    // Le white-out StageClearT est reserve a la victoire (il lisait comme un
    // changement de scene — David 16/07).
    ImpactFlashT = FMath::Max(ImpactFlashT, 0.4f);
    RequestVibration(0.5f, 0.3f);
    PlayStingerInternal(ERicocheyStinger::StageClear);
}

FLinearColor ARicocheyTunnelPawn::CurrentThemeColor(const float Value) const
{
    const int32 StageIndex = bEditorActive ? EditorStageIndex : CurrentStageIndex;
    return LevelPack.IsValidIndex(StageIndex) ? LevelPack.Stage(StageIndex).Theme.MainColor(Value) : FLinearColor(0.3f, 0.2f, 0.9f);
}

bool ARicocheyTunnelPawn::IsPortraitViewport() const
{
    const FVector2D WorldHalf = CurrentWorldHalfExtents();
    return FMath::IsNearlyEqual(WorldHalf.Y, PortraitHalfHeight);
}

void ARicocheyTunnelPawn::ApplyVisualState(const float DeltaSeconds)
{
    const FVector2D WorldHalf = CurrentWorldHalfExtents();
    const float HalfWidth = WorldHalf.X;
    const float HalfHeight = WorldHalf.Y;
    if (!FMath::IsNearlyEqual(LastWorldHalfWidth, HalfWidth, 0.5f)
        || !FMath::IsNearlyEqual(LastWorldHalfHeight, HalfHeight, 0.5f))
    {
        LastWorldHalfWidth = HalfWidth;
        LastWorldHalfHeight = HalfHeight;
        RebuildStageVisuals();
    }
    const FRicocheySimulationState& State = Simulation.GetState();
    const float BaseFov = FMath::RadiansToDegrees(2.0f * FMath::Atan(HalfHeight / ProjectionFocal) * FovWiden);
    // Boost lisse (attaque douce, relache douce) + elargissement progressif
    // par la vitesse + punch de gel : le FOV respire au lieu de claquer.
    // Reglage David (16/07, deux passes) : 120 trop violent, 92 trop sage —
    // 106 garde un vrai coup de vitesse sans le fisheye qui tord les bords.
    const float BoostTarget = bRunActive && CurrentInput.bBoost ? 1.0f : 0.0f;
    SmoothedBoostAlpha = FMath::FInterpTo(
        SmoothedBoostAlpha, BoostTarget, DeltaSeconds, BoostTarget > SmoothedBoostAlpha ? 6.0f : 3.2f);
    const float BoostAlpha = SmoothedBoostAlpha;
    const float SpeedFovAdd = bRunActive
        ? 4.0f * FMath::Clamp(State.Speed / 1400.0f, 0.0f, 1.0f) * (1.0f - BoostAlpha)
        : 0.0f;
    // Punch de FOV d'impact RETIRE (David 16/07 : « vire ces tremblements
    // lors des impacts ») : le shake camera etait deja neutralise, c'etait ce
    // coup de grand angle du hit-stop qui secouait l'image. Le gel de ticks
    // reste (poids de l'impact), la camera ne bouge plus du tout.
    // Reglage David (5 passes) : 120 trop violent, 92 trop sage, 106 trop
    // prononce, 98, puis « moins de fov quand boost » (16/07 soir) -> 93.
    // La vitesse se vend par les stries, pas l'optique.
    const float ActiveVerticalFov = FMath::Clamp(
        FMath::Lerp(BaseFov, 93.0f, BoostAlpha) + SpeedFovAdd, 30.0f, 132.0f);
    const float ActiveHorizontalFov = FMath::RadiansToDegrees(2.0f * FMath::Atan(
        FMath::Tan(FMath::DegreesToRadians(ActiveVerticalFov) * 0.5f) * CurrentViewportAspect()));
    Camera->SetFieldOfView(FMath::Clamp(ActiveHorizontalFov, 5.0f, 168.0f));

    // Camera stable aux impacts : le feedback passe par le hit-stop, la
    // lumiere, les particules et la vibration, sans brouiller la visee.
    Camera->SetRelativeLocation(FVector::ZeroVector);
    Camera->SetRelativeRotation(FRotator::ZeroRotator);

    // Post-process reactif : vignette et frange montent au danger, le
    // white-out de stage passe par l'exposition pour exciter le bloom.
    const float DangerPulse = FMath::Clamp(DangerFlashT, 0.0f, 1.0f) * (bComfortFx ? 0.4f : 1.0f);
    PostProcess->Settings.VignetteIntensity =
        (bComfortFx ? 0.04f : 0.06f) + 0.20f * DangerPulse;
    PostProcess->Settings.SceneFringeIntensity = bComfortFx ? 0.0f : 2.4f * DangerPulse;
    // L'ancienne valeur etait ecrasee ici a zero des la premiere image. On
    // garde une base lumineuse permanente sans blanchir les reflets PBR.
    float BaseExposureBias = 0.10f;
    const int32 ExposureStageIndex = bEditorActive ? EditorStageIndex : CurrentStageIndex;
    if (LevelPack.IsValidIndex(ExposureStageIndex))
    {
        const FRicocheyStageData& ExposureStage = LevelPack.Stage(ExposureStageIndex);
        if (ExposureStageIndex == 0
            || ExposureStage.Theme.Light.Equals(TEXT("bright"), ESearchCase::IgnoreCase))
        {
            BaseExposureBias = 0.34f;
        }
        else if (ExposureStage.Theme.Light.Equals(TEXT("dark"), ESearchCase::IgnoreCase))
        {
            BaseExposureBias = -0.05f;
        }
    }
    PostProcess->Settings.AutoExposureBias =
        BaseExposureBias + 0.55f * StageClearT * StageClearT;
    // Motion blur calibre : plancher discret, montee avec la vitesse reelle
    // et le boost — la vitesse se sent dans les parois qui filent, jamais
    // sur la balle (bornage court MotionBlurMax). Coupe en mode confort.
    const float SpeedBlur = bRunActive ? FMath::Clamp(State.Speed / 2400.0f, 0.0f, 1.0f) : 0.0f;
    PostProcess->Settings.MotionBlurAmount = bComfortFx
        ? 0.0f
        : 0.12f + 0.24f * FMath::Max(SpeedBlur, BoostAlpha);
    Camera->PostProcessSettings = PostProcess->Settings;
    // Bonus fog de l'oracle : le couloir s'epaissit pendant 5 s (rendu pur).
    const float FogPenalty = FMath::Clamp(State.FogTime / 1.5f, 0.0f, 1.0f);
    const bool bBrightExposureStage = LevelPack.IsValidIndex(ExposureStageIndex)
        && (ExposureStageIndex == 0
            || LevelPack.Stage(ExposureStageIndex).Theme.Light.Equals(
                TEXT("bright"), ESearchCase::IgnoreCase));
    const float BaseFogDensity = bBrightExposureStage ? 0.00016f : 0.00022f;
    Fog->SetFogDensity(BaseFogDensity * (1.0f + 9.0f * FogPenalty));
    const float ViewOrigin = HalfHeight / FMath::Tan(FMath::DegreesToRadians(ActiveVerticalFov) * 0.5f);
    const float Travel = bEditorActive ? FMath::Max(0.0f, EditorDepth - EditorBuildAhead)
        : bRunActive ? static_cast<float>(State.Travel) : FMath::Fmod(MenuTravel, 4400.0f);
    const float OpeningTime = bRunActive
        ? static_cast<float>(State.Tick * FRicocheySimulation::FixedDeltaSeconds)
        : GetWorld() != nullptr ? GetWorld()->GetTimeSeconds() : 0.0f;
    UpdateDynamicGateVisuals(OpeningTime);
    const float LoopLength = RingSpacing * RingCount;
    const int32 VisualStageIndex = bEditorActive ? EditorStageIndex : CurrentStageIndex;
    const FSynthwavePalette Palette = ApplyColorAssist(SynthwavePaletteForMode(CurrentMode, VisualStageIndex), bColorAssist);
    const bool bReferenceWorld = bRunActive || bEditorActive;
    const FLinearColor StageNeon = LevelPack.IsValidIndex(VisualStageIndex)
        ? (bColorAssist
            ? FLinearColor(0.04f, 0.78f, 1.0f)
            : SaturatedThemeColor(LevelPack.Stage(VisualStageIndex).Theme, 1.0f, 0.82f))
        : Palette.Primary;
    UpdateJuiceFx(DeltaSeconds, ViewOrigin, StageNeon);
    UpdateGlassFx(DeltaSeconds, ViewOrigin, HalfWidth, HalfHeight);
    constexpr float RenderDepth = 7990.0f;
    for (int32 Ring = 0; Ring < RingCount; ++Ring)
    {
        float X = ViewOrigin + FMath::Fmod(Ring * RingSpacing - Travel, LoopLength);
        if (X < ViewOrigin)
        {
            X += LoopLength;
        }
        UStaticMeshComponent* Floor = TunnelPieces[Ring * PiecesPerRing + 0];
        UStaticMeshComponent* Ceiling = TunnelPieces[Ring * PiecesPerRing + 1];
        UStaticMeshComponent* Left = TunnelPieces[Ring * PiecesPerRing + 2];
        UStaticMeshComponent* Right = TunnelPieces[Ring * PiecesPerRing + 3];
        Floor->SetRelativeLocation(FVector(X, 0.0f, -HalfHeight));
        Floor->SetRelativeScale3D(FVector(0.025f, HalfWidth / 50.0f, 0.025f));
        Ceiling->SetRelativeLocation(FVector(X, 0.0f, HalfHeight));
        Ceiling->SetRelativeScale3D(FVector(0.025f, HalfWidth / 50.0f, 0.025f));
        Left->SetRelativeLocation(FVector(X, -HalfWidth, 0.0f));
        Left->SetRelativeScale3D(FVector(0.025f, 0.025f, HalfHeight / 50.0f));
        Right->SetRelativeLocation(FVector(X, HalfWidth, 0.0f));
        Right->SetRelativeScale3D(FVector(0.025f, 0.025f, HalfHeight / 50.0f));
        const float RelativeDepth = X - ViewOrigin;
        const float NearFade = FMath::Clamp((RelativeDepth - 260.0f) / 650.0f, 0.0f, 1.0f);
        const float FarFade = FMath::Clamp((RenderDepth - RelativeDepth) / (RenderDepth * 0.42f), 0.0f, 1.0f);
        const float RingFade = NearFade * FarFade * 0.90f;
        for (int32 Piece = 0; Piece < PiecesPerRing; ++Piece)
        {
            UStaticMeshComponent* RingPiece = TunnelPieces[Ring * PiecesPerRing + Piece];
            RingPiece->SetVisibility(RingFade > 0.01f, true);
            if (UMaterialInstanceDynamic* Dynamic = Cast<UMaterialInstanceDynamic>(RingPiece->GetMaterial(0)))
            {
                const int32 ColorBeat = (Ring / 2) % 6;
                // Theme par position : l'anneau prend le neon de la tranche
                // ou il se trouve, pas celui du stage courant.
                const FLinearColor RingColor = bReferenceWorld
                    ? SectionNeonAtDepth(Travel + RelativeDepth)
                    : ColorBeat == 1 || ColorBeat == 4
                        ? Palette.Secondary
                        : ColorBeat == 3 ? Palette.Accent : Palette.Primary;
                Dynamic->SetVectorParameterValue(TEXT("Color"), RingColor * RingFade * (bReferenceWorld ? 0.42f : 0.48f));
            }
        }
    }

    const float DecorOrigin = ViewOrigin - FMath::Fmod(Travel, LoopLength);
    // Les arches multicolores sont le decor de l'accueil. Les afficher aussi
    // en jeu doublait les anneaux Godot et noyait portes, balle et trajectoire.
    const bool bShowSynthwaveTunnel = !bRunActive && !bEditorActive;
    const float PulsePhase = (bRunActive ? static_cast<float>(State.Travel) : MenuTravel) * 0.010f;
    const float Pulse = bComfortFx
        ? 0.74f
        : 0.86f + FMath::Sin(PulsePhase) * 0.10f + BoostAlpha * 0.10f;
    auto UpdateDecor = [DecorOrigin, bShowSynthwaveTunnel](UInstancedStaticMeshComponent* Component,
        const FLinearColor& Color)
    {
        Component->SetRelativeLocation(FVector(DecorOrigin, 0.0f, 0.0f));
        Component->SetVisibility(bShowSynthwaveTunnel, true);
        if (UMaterialInstanceDynamic* Dynamic = Cast<UMaterialInstanceDynamic>(Component->GetMaterial(0)))
        {
            Dynamic->SetVectorParameterValue(TEXT("Color"), Color);
        }
    };
    UpdateDecor(SynthwavePrimaryBars, Palette.Primary * Pulse * 0.88f);
    UpdateDecor(SynthwaveSecondaryBars, Palette.Secondary * Pulse * 0.82f);
    UpdateDecor(SynthwaveAccentBars, Palette.Accent * Pulse * 0.68f);
    UpdateDecor(SynthwaveGridLines, Palette.Secondary * 0.18f);

    // Le soleil raye et les etoiles appartiennent au decor de menu. En course,
    // le point de fuite reste vide afin que portes, balle et obstacles dominent.
    const bool bShowMenuBackdrop = !bRunActive && !bEditorActive;
    constexpr float SunDistance = 7050.0f;
    const float SunDepth = ViewOrigin + SunDistance;
    SynthwaveSun->SetRelativeLocation(FVector(SunDepth, 0.0f, 42.0f));
    SynthwaveSun->SetRelativeScale3D(FVector(0.10f, 3.65f, 3.65f));
    SynthwaveSun->SetVisibility(bShowMenuBackdrop, true);
    if (UMaterialInstanceDynamic* Dynamic = Cast<UMaterialInstanceDynamic>(SynthwaveSun->GetMaterial(0)))
    {
        Dynamic->SetVectorParameterValue(TEXT("Color"), Palette.Sun * (0.90f + 0.08f * FMath::Sin(PulsePhase * 0.63f)));
    }
    constexpr float BandOffsets[] = {-112.0f, -72.0f, -30.0f, 16.0f, 66.0f};
    for (int32 BandIndex = 0; BandIndex < SynthwaveSunBands.Num(); ++BandIndex)
    {
        UStaticMeshComponent* Band = SynthwaveSunBands[BandIndex];
        Band->SetRelativeLocation(FVector(SunDepth - 8.0f, 0.0f, 42.0f + BandOffsets[BandIndex]));
        Band->SetRelativeScale3D(FVector(0.035f, 4.05f, (8.0f + BandIndex * 1.5f) / 100.0f));
        Band->SetVisibility(bShowMenuBackdrop, true);
    }
    SynthwaveStars->SetRelativeLocation(FVector(ViewOrigin, 0.0f, 0.0f));
    SynthwaveStars->SetVisibility(bShowMenuBackdrop, true);
    if (UMaterialInstanceDynamic* Dynamic = Cast<UMaterialInstanceDynamic>(SynthwaveStars->GetMaterial(0)))
    {
        const float Twinkle = 0.44f + 0.14f * FMath::Sin(PulsePhase * 1.7f);
        Dynamic->SetVectorParameterValue(TEXT("Color"),
            FMath::Lerp(Palette.Primary, Palette.Accent, 0.34f) * Twinkle);
    }

    const float EdgeStart = 0.0f;
    const float EdgeEnd = RenderDepth;
    const FVector2D EdgeCoordinates[] = {
        FVector2D(-HalfWidth, -HalfHeight), FVector2D(HalfWidth, -HalfHeight),
        FVector2D(-HalfWidth, HalfHeight), FVector2D(HalfWidth, HalfHeight)};
    // MODE NEON 80 (David 16/07 soir : « leger mais present ») : les quatre
    // aretes du couloir deviennent de vrais tubes neon Tron, avec une
    // respiration lente deterministe — visibles sans jamais noyer les portes.
    const float NeonPulse = bReferenceWorld
        ? 0.90f + 0.28f * FMath::Sin(OpeningTime * 2.1f)
        : 0.13f;
    // Theme par position : chaque arete est coupee a la frontiere de tranche.
    // Le troncon proche porte le neon du stage courant, le troncon lointain
    // celui du stage suivant (aretes 4..7). Une seule tranche : troncon
    // lointain masque, rendu identique a l'existant.
    const float SectionBoundary = CorridorSections.Num() > 1
        ? FMath::Clamp(CorridorSections[1].BaseDepth - Travel, EdgeStart, EdgeEnd)
        : EdgeEnd;
    const FLinearColor NearEdgeColor =
        (bReferenceWorld ? SectionNeonAtDepth(Travel + EdgeStart) : Palette.Primary) * NeonPulse;
    const FLinearColor FarEdgeColor =
        (bReferenceWorld ? SectionNeonAtDepth(Travel + EdgeEnd) : Palette.Primary) * NeonPulse;
    for (int32 Corner = 0; Corner < 4 && Corner < TunnelEdges.Num(); ++Corner)
    {
        UStaticMeshComponent* NearEdge = TunnelEdges[Corner];
        const float NearLength = SectionBoundary - EdgeStart;
        NearEdge->SetRelativeLocation(FVector(
            ViewOrigin + (EdgeStart + SectionBoundary) * 0.5f,
            EdgeCoordinates[Corner].X,
            EdgeCoordinates[Corner].Y));
        NearEdge->SetRelativeScale3D(FVector(FMath::Max(1.0f, NearLength) / 100.0f, 0.045f, 0.045f));
        NearEdge->SetVisibility(NearLength > 1.0f, true);
        if (UMaterialInstanceDynamic* Dynamic = Cast<UMaterialInstanceDynamic>(NearEdge->GetMaterial(0)))
        {
            Dynamic->SetVectorParameterValue(TEXT("Color"), NearEdgeColor);
        }
        if (!TunnelEdges.IsValidIndex(4 + Corner))
        {
            continue;
        }
        UStaticMeshComponent* FarEdge = TunnelEdges[4 + Corner];
        const float FarLength = EdgeEnd - SectionBoundary;
        FarEdge->SetRelativeLocation(FVector(
            ViewOrigin + (SectionBoundary + EdgeEnd) * 0.5f,
            EdgeCoordinates[Corner].X,
            EdgeCoordinates[Corner].Y));
        FarEdge->SetRelativeScale3D(FVector(FMath::Max(1.0f, FarLength) / 100.0f, 0.045f, 0.045f));
        FarEdge->SetVisibility(FarLength > 1.0f, true);
        if (UMaterialInstanceDynamic* Dynamic = Cast<UMaterialInstanceDynamic>(FarEdge->GetMaterial(0)))
        {
            Dynamic->SetVectorParameterValue(TEXT("Color"), FarEdgeColor);
        }
    }

    const int32 StageIndex = bEditorActive ? EditorStageIndex : CurrentStageIndex;
    // Coque et sols par tranche : chaque VisualSet porte la matiere de SA
    // tranche, frontiere exacte au span (aucun chevauchement de famille PBR).
    float FloorBaseA = 0.0f;
    float FloorBaseB = 0.0f;
    bool bShellSetUsed[2] = {false, false};
    for (int32 SectionIndex = 0; SectionIndex < CorridorSections.Num(); ++SectionIndex)
    {
        const FRicocheyCorridorSection& Section = CorridorSections[SectionIndex];
        (Section.VisualSet == 0 ? FloorBaseA : FloorBaseB) = Section.BaseDepth;
        const int32 ShellBase = Section.VisualSet * 3;
        if (!TunnelShell.IsValidIndex(ShellBase + 2))
        {
            continue;
        }
        bShellSetUsed[FMath::Clamp(Section.VisualSet, 0, 1)] = true;
        // La tranche courante deborde de 450 derriere la camera, la derniere
        // de 450 dans le fog ; entre deux tranches la coupe est nette au span.
        const float Front = Section.BaseDepth - (SectionIndex == 0 ? 450.0f : 0.0f);
        const float Back = Section.BaseDepth + Section.Span
            + (SectionIndex == CorridorSections.Num() - 1 ? 450.0f : 0.0f);
        const float CenterX = ViewOrigin + (Front + Back) * 0.5f - Travel;
        const float ScaleX = FMath::Max(1.0f, Back - Front) / 100.0f;
        TunnelShell[ShellBase + 0]->SetRelativeLocation(FVector(CenterX, -HalfWidth - 12.0f, 0.0f));
        TunnelShell[ShellBase + 0]->SetRelativeScale3D(FVector(ScaleX, 0.14f, HalfHeight / 50.0f));
        TunnelShell[ShellBase + 1]->SetRelativeLocation(FVector(CenterX, HalfWidth + 12.0f, 0.0f));
        TunnelShell[ShellBase + 1]->SetRelativeScale3D(FVector(ScaleX, 0.14f, HalfHeight / 50.0f));
        TunnelShell[ShellBase + 2]->SetRelativeLocation(FVector(CenterX, 0.0f, HalfHeight + 12.0f));
        TunnelShell[ShellBase + 2]->SetRelativeScale3D(FVector(ScaleX, HalfWidth / 50.0f, 0.14f));
        TunnelShell[ShellBase + 0]->SetVisibility(true, true);
        TunnelShell[ShellBase + 1]->SetVisibility(true, true);
        TunnelShell[ShellBase + 2]->SetVisibility(true, true);
    }
    // Trios de coque sans tranche (menu, atelier, fin d'episode) : masques.
    for (int32 SetIndex = 0; SetIndex < 2; ++SetIndex)
    {
        const int32 ShellBase = SetIndex * 3;
        if (bShellSetUsed[SetIndex] || !TunnelShell.IsValidIndex(ShellBase + 2))
        {
            continue;
        }
        TunnelShell[ShellBase + 0]->SetVisibility(false, true);
        TunnelShell[ShellBase + 1]->SetVisibility(false, true);
        TunnelShell[ShellBase + 2]->SetVisibility(false, true);
    }
    FloorDarkTiles->SetRelativeLocation(FVector(ViewOrigin - Travel + FloorBaseA, 0.0f, -HalfHeight + 3.0f));
    FloorLightTiles->SetRelativeLocation(FVector(ViewOrigin - Travel + FloorBaseA, 0.0f, -HalfHeight + 3.5f));
    FloorDarkTilesB->SetRelativeLocation(FVector(ViewOrigin - Travel + FloorBaseB, 0.0f, -HalfHeight + 3.0f));
    FloorLightTilesB->SetRelativeLocation(FVector(ViewOrigin - Travel + FloorBaseB, 0.0f, -HalfHeight + 3.5f));

    for (int32 Index = 0; Index < LevelPieces.Num(); ++Index)
    {
        // Base de la tranche d'appartenance : la profondeur stockee est
        // locale au stage de la piece.
        const int32 Slot = LevelPieceSlots.IsValidIndex(Index) ? LevelPieceSlots[Index] : 0;
        const FRicocheyCorridorSection* PieceSection = CorridorSections.IsValidIndex(Slot)
            ? &CorridorSections[Slot]
            : nullptr;
        const float SlotBase = PieceSection != nullptr ? PieceSection->BaseDepth : 0.0f;
        const int32 PieceStageIndex = PieceSection != nullptr ? PieceSection->StageIndex : StageIndex;
        const float X = ViewOrigin + SlotBase + LevelPieceDepths[Index] - Travel;
        FVector Location = LevelPieceOffsets[Index];
        const int32 ObstacleIndex = LevelPieceObstacleIndices.IsValidIndex(Index)
            ? LevelPieceObstacleIndices[Index]
            : INDEX_NONE;
        if (ObstacleIndex != INDEX_NONE
            && LevelPack.IsValidIndex(PieceStageIndex)
            && LevelPack.Stage(PieceStageIndex).Obstacles.IsValidIndex(ObstacleIndex))
        {
            const FVector2D Center = FRicocheyLevelPack::EffectiveObstacleCenter(
                LevelPack.Stage(PieceStageIndex).Obstacles[ObstacleIndex],
                OpeningTime,
                WorldHalf);
            Location.Y = Center.X;
            Location.Z = -Center.Y;
        }
        Location.X = X;
        LevelPieces[Index]->SetRelativeLocation(Location);
        // Etats casses/ramasses : la simulation ne connait que le stage
        // courant (tranche 0) ; les pieces lointaines restent intactes.
        const bool bBrokenObstacle = Slot == 0 && ObstacleIndex != INDEX_NONE
            && ObstacleBrokenStates.IsValidIndex(ObstacleIndex)
            && ObstacleBrokenStates[ObstacleIndex];
        const int32 PowerUpIndex = LevelPiecePowerUpIndices.IsValidIndex(Index)
            ? LevelPiecePowerUpIndices[Index]
            : INDEX_NONE;
        const bool bTakenPowerUp = Slot == 0 && PowerUpIndex != INDEX_NONE
            && Simulation.IsPowerUpTaken(PowerUpIndex);
        LevelPieces[Index]->SetVisibility(
            !bBrokenObstacle && !bTakenPowerUp && X > 250.0f && X < 9000.0f, true);
        if (LevelPieceBaseColors.IsValidIndex(Index) && LevelPieceDepthColorScales.IsValidIndex(Index))
        {
            const float RelativeDepth = SlotBase + LevelPieceDepths[Index] - Travel;
            const float Fade = FMath::Square(FMath::Clamp(1.0f - RelativeDepth / 3400.0f, 0.0f, 1.0f));
            const FVector2D Scales = LevelPieceDepthColorScales[Index];
            const float ColorScale = FMath::Lerp(Scales.X, Scales.Y, Fade);
            if (UMaterialInstanceDynamic* Dynamic = Cast<UMaterialInstanceDynamic>(LevelPieces[Index]->GetMaterial(0)))
            {
                Dynamic->SetVectorParameterValue(TEXT("Color"), LevelPieceBaseColors[Index] * ColorScale);
            }
        }
    }

    // Portes de TOUTES les tranches : index global = fenetre de la tranche
    // dans les tableaux partages, position = base de tranche + z local. Le
    // flash d'impact ne concerne que le stage courant (tetes des tableaux).
    for (const FRicocheyCorridorSection& GateSection : CorridorSections)
    {
        if (!LevelPack.IsValidIndex(GateSection.StageIndex))
        {
            continue;
        }
        const FRicocheyStageData& SectionStage = LevelPack.Stage(GateSection.StageIndex);
        const int32 GateCount = FMath::Min(SectionStage.Gates.Num(), GateSection.GateCount);
        for (int32 LocalIndex = 0; LocalIndex < GateCount; ++LocalIndex)
        {
            const int32 GateIndex = GateSection.FirstGate + LocalIndex;
            if (!GateWallMeshes.IsValidIndex(GateIndex))
            {
                continue;
            }
            const FRicocheyGateData& Gate = SectionStage.Gates[LocalIndex];
            const float GateDepth = GateSection.BaseDepth + Gate.Z;
            const float X = ViewOrigin + GateDepth - Travel;
            const bool bVisible = X > 250.0f && X < 9000.0f;
            UProceduralMeshComponent* Wall = GateWallMeshes[GateIndex];
            UInstancedStaticMeshComponent* Outline = GateOutlineInstances.IsValidIndex(GateIndex)
                ? GateOutlineInstances[GateIndex].Get() : nullptr;
            Wall->SetRelativeLocation(FVector(X, 0.0f, 0.0f));
            Wall->SetVisibility(bVisible, true);
            if (Outline != nullptr)
            {
                Outline->SetRelativeLocation(FVector(X, 0.0f, 0.0f));
                Outline->SetVisibility(bVisible, true);
            }

            const float Fade = FMath::Square(FMath::Clamp(1.0f - (GateDepth - Travel) / 3400.0f, 0.0f, 1.0f));
            if (GateFillBaseColors.IsValidIndex(GateIndex) && GateFillDepthColorScales.IsValidIndex(GateIndex))
            {
                const FVector2D Scales = GateFillDepthColorScales[GateIndex];
                const float ColorScale = FMath::Lerp(Scales.X, Scales.Y, Fade);
                if (UMaterialInstanceDynamic* Dynamic = Cast<UMaterialInstanceDynamic>(Wall->GetMaterial(0)))
                {
                    // La dalle percutee s'illumine brievement au point d'impact.
                    const float HitFlash = GateImpactFlash.IsValidIndex(GateIndex)
                        ? GateImpactFlash[GateIndex]
                        : 0.0f;
                    const FLinearColor DepthTint =
                        GateFillBaseColors[GateIndex] * ColorScale * (1.0f + 2.2f * HitFlash);
                    Dynamic->SetVectorParameterValue(TEXT("Color"), DepthTint);
                    Dynamic->SetVectorParameterValue(TEXT("Tint"), DepthTint);
                }
            }
            if (Outline != nullptr && GateOutlineBaseColors.IsValidIndex(GateIndex))
            {
                if (UMaterialInstanceDynamic* Dynamic = Cast<UMaterialInstanceDynamic>(Outline->GetMaterial(0)))
                {
                    Dynamic->SetVectorParameterValue(TEXT("Color"),
                        GateOutlineBaseColors[GateIndex] * FMath::Lerp(0.12f, 0.38f, Fade));
                }
            }
        }
    }

    const FVector2D Paddle = bRunActive ? State.Paddle : FVector2D::ZeroVector;
    const FVector2D Ball = bRunActive ? State.Ball : FVector2D(
        FMath::Sin(MenuTravel * 0.014f) * 0.28f,
        FMath::Cos(MenuTravel * 0.011f) * 0.20f);
    const float PaddleHalf = Simulation.GetEffectivePaddleHalf(WorldHalf);
    constexpr float PaddleStroke = FRicocheyOriginalArtSpec::PaddleStroke;
    constexpr float PaddleDepth = FRicocheyOriginalArtSpec::PaddleDepth;
    const FVector PaddleCenter(
        ViewOrigin + PaddleDepth,
        Paddle.X * FMath::Max(40.0f, HalfWidth - PaddleHalf),
        Paddle.Y * FMath::Max(40.0f, HalfHeight - PaddleHalf));
    // Cache monde pour la zone-cible tactile (les pièces sont sous le root de
    // l'acteur, donc monde = transform acteur x position relative).
    CachedPaddleWorldCenter = GetActorTransform().TransformPosition(PaddleCenter);
    CachedPaddleWorldHalf = PaddleHalf;
    const FVector PaddleOffsets[] = {
        FVector(0.0f, 0.0f, PaddleHalf - PaddleStroke * 0.5f),
        FVector(0.0f, 0.0f, -PaddleHalf + PaddleStroke * 0.5f),
        FVector(0.0f, -PaddleHalf + PaddleStroke * 0.5f, 0.0f),
        FVector(0.0f, PaddleHalf - PaddleStroke * 0.5f, 0.0f),
    };
    const FVector PaddleScales[] = {
        FVector(PaddleDepth / 100.0f, PaddleHalf * 2.0f / 100.0f, PaddleStroke / 100.0f),
        FVector(PaddleDepth / 100.0f, PaddleHalf * 2.0f / 100.0f, PaddleStroke / 100.0f),
        FVector(PaddleDepth / 100.0f, PaddleStroke / 100.0f, PaddleHalf * 2.0f / 100.0f),
        FVector(PaddleDepth / 100.0f, PaddleStroke / 100.0f, PaddleHalf * 2.0f / 100.0f),
    };
    FLinearColor PaddleColor = bReferenceWorld && LevelPack.IsValidIndex(StageIndex)
        ? FLinearColor::MakeFromHSV8(
            static_cast<uint8>(FMath::RoundToInt(
                FMath::Frac(LevelPack.Stage(StageIndex).Theme.Hue + 0.065f) * 255.0f)),
            252,
            220)
        : Palette.Primary;
    if (CosmeticPaddleStyle > 0)
    {
        static const FLinearColor PaddleTints[] = {
            FLinearColor(0.89f, 0.89f, 0.91f), FLinearColor(0.47f, 0.86f, 1.0f),
            FLinearColor(0.94f, 0.71f, 0.31f), FLinearColor(0.67f, 0.47f, 0.27f),
            FLinearColor(0.47f, 0.94f, 0.55f)};
        PaddleColor = FMath::Lerp(PaddleColor, PaddleTints[CosmeticPaddleStyle], 0.78f);
    }
    // Pulse d'attrape : blanc pur si PERFECT, menthe sur contact central,
    // couleur de stage sinon. La taille ne change jamais : rendu = hitbox.
    if (CatchPulseT > 0.0f)
    {
        const FLinearColor PulseTarget = bLastCatchClutch
            ? FLinearColor(1.0f, 1.0f, 1.0f)
            : bLastCatchClean
                ? FLinearColor(0.35f, 1.0f, 0.74f)
                : FMath::Lerp(PaddleColor, FLinearColor::White, 0.55f);
        const float PulseStrength = bLastCatchClutch
            ? 1.2f
            : bLastCatchClean ? 0.9f : 0.65f;
        PaddleColor = FMath::Lerp(PaddleColor, PulseTarget, CatchPulseT)
            * (1.0f + PulseStrength * CatchPulseT);
    }
    for (int32 PieceIndex = 0; PieceIndex < PaddlePieces.Num(); ++PieceIndex)
    {
        PaddlePieces[PieceIndex]->SetRelativeLocation(PaddleCenter + PaddleOffsets[PieceIndex]);
        PaddlePieces[PieceIndex]->SetRelativeScale3D(PaddleScales[PieceIndex]);
        if (UMaterialInstanceDynamic* Dynamic = Cast<UMaterialInstanceDynamic>(PaddlePieces[PieceIndex]->GetMaterial(0)))
        {
            Dynamic->SetVectorParameterValue(TEXT("Color"), PaddleColor);
        }
    }
    if (PaddleGlass != nullptr)
    {
        const float GlassHalf = PaddleHalf - PaddleStroke;
        PaddleGlass->SetRelativeLocation(PaddleCenter + FVector(PaddleDepth * 0.25f, 0.0f, 0.0f));
        PaddleGlass->SetRelativeScale3D(FVector(
            PaddleDepth * 0.25f / 100.0f,
            GlassHalf * 2.0f / 100.0f,
            GlassHalf * 2.0f / 100.0f));
    }
    // Raquette JUMELLE (bonus Twin) : le meme cadre, en orange, qui suit la
    // simulation — visible, contrairement a l'oracle 3D qui ne la dessinait
    // jamais (elle attrapait des balles a une position invisible).
    const bool bTwinVisible = bRunActive && !bEditorActive && State.bTwinActive;
    if (bTwinVisible)
    {
        const FVector TwinCenter(
            ViewOrigin + PaddleDepth,
            State.TwinPaddle.X * FMath::Max(40.0f, HalfWidth - PaddleHalf),
            State.TwinPaddle.Y * FMath::Max(40.0f, HalfHeight - PaddleHalf));
        for (int32 Piece = 0; Piece < TwinPieces.Num() && Piece < 4; ++Piece)
        {
            TwinPieces[Piece]->SetRelativeLocation(TwinCenter + PaddleOffsets[Piece]);
            TwinPieces[Piece]->SetRelativeScale3D(PaddleScales[Piece]);
        }
    }
    for (UStaticMeshComponent* TwinPiece : TwinPieces)
    {
        TwinPiece->SetVisibility(bTwinVisible, true);
    }
    // Balles Multi : memes conventions de projection que la primaire.
    for (int32 Extra = 0; Extra < ExtraBallMeshes.Num(); ++Extra)
    {
        UStaticMeshComponent* ExtraMesh = ExtraBallMeshes[Extra];
        const bool bAlive = bRunActive && !bEditorActive
            && State.ExtraBalls.IsValidIndex(Extra);
        ExtraMesh->SetVisibility(bAlive, true);
        if (bAlive)
        {
            const FRicocheySimExtraBall& ExtraBall = State.ExtraBalls[Extra];
            ExtraMesh->SetRelativeLocation(FVector(
                ViewOrigin + ExtraBall.BallDepth,
                ExtraBall.Ball.X * FMath::Max(40.0f, HalfWidth - BallRadius),
                ExtraBall.Ball.Y * FMath::Max(40.0f, HalfHeight - BallRadius)));
            ExtraMesh->SetRelativeScale3D(
                FVector(BallRadius / FRicocheyOriginalArtSpec::BallSourceRadius));
        }
    }
    if (PaddleGlowLight != nullptr)
    {
        // Reflet vivant du cadre neon sur les parois : teinte de la raquette,
        // pulse discret au renvoi (CatchPulse), eteint hors gameplay.
        const bool bGlow = bRunActive && !bEditorActive;
        PaddleGlowLight->SetRelativeLocation(PaddleCenter + FVector(60.0f, 0.0f, 0.0f));
        PaddleGlowLight->SetLightColor(PaddleColor);
        PaddleGlowLight->SetIntensity(bGlow
            ? (bUltraVisuals ? 340.0f : 130.0f) * (1.0f + 0.85f * CatchPulseT)
            : 0.0f);
        PaddleGlowLight->SetVisibility(bGlow, true);
    }
    const FVector BallLocation(
        ViewOrigin + State.BallDepth,
        Ball.X * FMath::Max(40.0f, HalfWidth - BallRadius),
        Ball.Y * FMath::Max(40.0f, HalfHeight - BallRadius));
    // Game over : la boule visuelle traverse la vitre et file derriere la
    // camera au lieu de reapparaitre sur la raquette du run remis a neuf.
    const FVector LitBallLocation = BallCrashT > 0.0f ? BallCrashPos : BallLocation;
    BallMesh->SetRelativeLocation(LitBallLocation);
    BallMesh->SetRelativeScale3D(FVector(BallRadius / FRicocheyOriginalArtSpec::BallSourceRadius));
    BallMesh->SetRelativeRotation(FRotator::ZeroRotator);
    UpdateAimReticle(
        DeltaSeconds, ViewOrigin, Travel, OpeningTime, HalfWidth, HalfHeight, BallRadius);

    const bool bShowBall = !bEditorActive;
    const bool bShowPaddle = bRunActive && !bEditorActive;
    // Trois grands reflets de studio glissent très légèrement sur le chrome.
    // La bille reste parfaitement stable : seules les sources spéculaires
    // respirent, ce qui donne un acier poli vivant sans tremblement caméra.
    const float GlintPhase = OpeningTime * 1.15f;
    BallKeyLight->SetRelativeLocation(LitBallLocation + FVector(
        -155.0f,
        -112.0f + FMath::Sin(GlintPhase) * 28.0f,
        126.0f + FMath::Cos(GlintPhase * 0.83f) * 20.0f));
    BallRimLight->SetRelativeLocation(LitBallLocation + FVector(
        122.0f,
        105.0f + FMath::Cos(GlintPhase * 0.91f) * 24.0f,
        -92.0f + FMath::Sin(GlintPhase * 1.07f) * 18.0f));
    BallFillLight->SetRelativeLocation(LitBallLocation + FVector(
        -28.0f,
        150.0f + FMath::Cos(GlintPhase * 0.72f) * 30.0f,
        -10.0f + FMath::Sin(GlintPhase * 0.76f) * 26.0f));
    BallKeyLight->SetVisibility(bShowBall, true);
    BallRimLight->SetVisibility(bShowBall, true);
    BallFillLight->SetVisibility(bShowBall, true);
    BallMesh->SetVisibility(bShowBall, true);
    UpdateBallReflection(DeltaSeconds, LitBallLocation, bShowBall);
    for (UStaticMeshComponent* Piece : PaddlePieces)
    {
        Piece->SetVisibility(bShowPaddle, true);
    }
    if (PaddleGlass != nullptr)
    {
        PaddleGlass->SetVisibility(bShowPaddle, true);
    }
}
