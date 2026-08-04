#include "RicocheyPerformanceProfile.h"

#include "GameFramework/GameUserSettings.h"
#include "GenericPlatform/GenericApplication.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "RHI.h"

namespace
{
bool SetIntIfAvailable(
    const TCHAR* Name,
    const int32 Value,
    const EConsoleVariableFlags Priority = ECVF_SetByGameOverride)
{
    if (IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(Name))
    {
        Variable->Set(Value, Priority);
        const int32 ResolvedValue = Variable->GetInt();
        if (ResolvedValue != Value)
        {
            UE_LOG(
                LogTemp,
                Warning,
                TEXT("Ricochey profile rejected CVar %s=%d (resolved=%d)"),
                Name,
                Value,
                ResolvedValue);
            return false;
        }
        return true;
    }
    return false;
}

bool SetFloatIfAvailable(
    const TCHAR* Name,
    const float Value,
    const EConsoleVariableFlags Priority = ECVF_SetByGameOverride)
{
    if (IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(Name))
    {
        Variable->Set(Value, Priority);
        const float ResolvedValue = Variable->GetFloat();
        if (!FMath::IsNearlyEqual(ResolvedValue, Value, 0.01f))
        {
            UE_LOG(
                LogTemp,
                Warning,
                TEXT("Ricochey profile rejected CVar %s=%.3f (resolved=%.3f)"),
                Name,
                Value,
                ResolvedValue);
            return false;
        }
        return true;
    }
    return false;
}

void ApplyIntegerSettings(const TArray<TPair<const TCHAR*, int32>>& Settings)
{
    for (const TPair<const TCHAR*, int32>& Setting : Settings)
    {
        SetIntIfAvailable(Setting.Key, Setting.Value);
    }
}

FIntPoint RequestedOutputResolution()
{
    FIntPoint Resolution(1920, 1080);
    if (UGameUserSettings* Settings = UGameUserSettings::GetGameUserSettings())
    {
        const FIntPoint SavedResolution = Settings->GetScreenResolution();
        if (SavedResolution.X > 0 && SavedResolution.Y > 0)
        {
            Resolution = SavedResolution;
        }
    }

    int32 CommandLineX = Resolution.X;
    int32 CommandLineY = Resolution.Y;
    FParse::Value(FCommandLine::Get(), TEXT("ResX="), CommandLineX);
    FParse::Value(FCommandLine::Get(), TEXT("ResY="), CommandLineY);
    if (CommandLineX > 0 && CommandLineY > 0)
    {
        Resolution = FIntPoint(CommandLineX, CommandLineY);
    }

    // Dimensionner sur le PIRE CAS ATTEIGNABLE : l'ecran natif. Un passage
    // en plein ecran (WM ou alt+entree) agrandit la surface AVANT que toute
    // re-application de profil fasse effet cote rendu — en Shipping cette
    // course perdait a tous les coups et l'allocation transitoire Vulkan du
    // TSR 200 % explosait (> 4 Gio, SIGSEGV symbolise le 16/07). En calant
    // TSR/brouillard sur la resolution native des le depart, aucune fenetre
    // ne peut grandir vers un etat dangereux.
    FDisplayMetrics Metrics;
    FDisplayMetrics::RebuildDisplayMetrics(Metrics);
    if (Metrics.PrimaryDisplayWidth > 0 && Metrics.PrimaryDisplayHeight > 0)
    {
        Resolution.X = FMath::Max(Resolution.X, Metrics.PrimaryDisplayWidth);
        Resolution.Y = FMath::Max(Resolution.Y, Metrics.PrimaryDisplayHeight);
    }
    return Resolution;
}
}

FString FRicocheyPerformanceProfile::AdapterName()
{
    return GRHIAdapterName;
}

bool FRicocheyPerformanceProfile::IsUltraHardware()
{
    const FString Adapter = AdapterName();
    return FParse::Param(FCommandLine::Get(), TEXT("RicocheyUltra"))
        || Adapter.Contains(TEXT("RTX 5090"), ESearchCase::IgnoreCase)
        || Adapter.Contains(TEXT("RTX 5080"), ESearchCase::IgnoreCase);
}

float FRicocheyPerformanceProfile::RecommendedTsrHistoryPercentage(const FIntPoint& OutputResolution)
{
    // UE 5.8 Vulkan stores transient allocation sizes in 32 bits.  A fixed
    // 200 % TSR history at 1440p can request a single heap larger than 4 GiB.
    // Keep roughly one 4K history buffer worth of pixels: 200 % at 1080p,
    // 150 % at 1440p and 100 % at 4K.  This preserves maximum useful detail
    // while avoiding a renderer assertion before the first frame.
    constexpr double TargetHistoryPixels = 3840.0 * 2160.0;
    const double OutputPixels = static_cast<double>(FMath::Max(1, OutputResolution.X))
        * static_cast<double>(FMath::Max(1, OutputResolution.Y));
    const float RawPercentage = static_cast<float>(FMath::Sqrt(TargetHistoryPixels / OutputPixels) * 100.0);
    return FMath::Clamp(FMath::GridSnap(RawPercentage, 5.0f), 100.0f, 200.0f);
}

int32 FRicocheyPerformanceProfile::RecommendedFogGridPixelSize(const FIntPoint& OutputResolution)
{
    const int64 OutputPixels = static_cast<int64>(FMath::Max(1, OutputResolution.X))
        * static_cast<int64>(FMath::Max(1, OutputResolution.Y));
    if (OutputPixels <= 1600000)
    {
        return 2;
    }
    if (OutputPixels <= 4000000)
    {
        return 3;
    }
    return 5;
}

int32 FRicocheyPerformanceProfile::RecommendedFogGridSizeZ(const FIntPoint& OutputResolution)
{
    const int64 OutputPixels = static_cast<int64>(FMath::Max(1, OutputResolution.X))
        * static_cast<int64>(FMath::Max(1, OutputResolution.Y));
    if (OutputPixels <= 1600000)
    {
        return 384;
    }
    if (OutputPixels <= 4000000)
    {
        return 320;
    }
    return 256;
}

bool FRicocheyPerformanceProfile::ApplyHighProfile()
{
    if (IsUltraHardware())
    {
        return ApplyForCurrentHardware();
    }

    ApplyIntegerSettings({
        {TEXT("sg.ViewDistanceQuality"), 3},
        {TEXT("sg.AntiAliasingQuality"), 3},
        {TEXT("sg.ShadowQuality"), 3},
        {TEXT("sg.GlobalIlluminationQuality"), 3},
        {TEXT("sg.ReflectionQuality"), 3},
        {TEXT("sg.PostProcessQuality"), 3},
        {TEXT("sg.TextureQuality"), 3},
        {TEXT("sg.EffectsQuality"), 3},
        {TEXT("sg.FoliageQuality"), 3},
        {TEXT("sg.ShadingQuality"), 3},
        {TEXT("r.AntiAliasingMethod"), 4},
        {TEXT("r.DynamicGlobalIlluminationMethod"), 1},
        {TEXT("r.ReflectionMethod"), 1},
        {TEXT("r.Lumen.DiffuseIndirect.Allow"), 1},
        {TEXT("r.Lumen.Reflections.Allow"), 1},
        {TEXT("r.Lumen.HardwareRayTracing"), 0},
        {TEXT("r.Lumen.ScreenProbeGather.HardwareRayTracing"), 0},
        {TEXT("r.Lumen.Reflections.HardwareRayTracing"), 0},
        {TEXT("r.RayTracing.Shadows"), 0},
        {TEXT("r.Shadow.Virtual.Enable"), 1},
        {TEXT("r.VolumetricFog.GridPixelSize"), 4},
        {TEXT("r.VolumetricFog.GridSizeZ"), 128},
        {TEXT("r.BloomQuality"), 5},
        {TEXT("r.LensFlareQuality"), 2},
        {TEXT("r.MotionBlurQuality"), 2},
        {TEXT("r.DepthOfFieldQuality"), 2},
        {TEXT("r.Tonemapper.Quality"), 5},
        {TEXT("r.TranslucencyLightingVolume.Dim"), 64},
        {TEXT("r.AmbientOcclusionLevels"), 2},
        {TEXT("r.MaxAnisotropy"), 16},
        {TEXT("r.Streaming.PoolSize"), 8192},
        {TEXT("r.Streaming.LimitPoolSizeToVRAM"), 1},
        {TEXT("r.NGX.DLSS.Enable"), 0},
        {TEXT("r.Streamline.DLSSG.Enable"), 0},
    });
    SetFloatIfAvailable(TEXT("r.ViewDistanceScale"), 1.5f);
    SetFloatIfAvailable(TEXT("r.Nanite.MaxPixelsPerEdge"), 0.5f);
    SetFloatIfAvailable(TEXT("r.Shadow.Virtual.ResolutionLodBiasDirectional"), -1.0f);
    SetFloatIfAvailable(TEXT("r.Shadow.Virtual.ResolutionLodBiasLocal"), -1.0f);
    SetFloatIfAvailable(TEXT("r.TSR.History.ScreenPercentage"), 150.0f);
    SetFloatIfAvailable(TEXT("r.TSR.History.SampleCount"), 16.0f);
    SetFloatIfAvailable(TEXT("r.ScreenPercentage"), 100.0f);

    UE_LOG(LogTemp, Display, TEXT("Ricochey profile: qualite haute (%s), Lumen logiciel"), *AdapterName());
    return true;
}

void FRicocheyPerformanceProfile::ApplyFluidProfile()
{
    ApplyIntegerSettings({
        {TEXT("sg.ViewDistanceQuality"), 1},
        {TEXT("sg.AntiAliasingQuality"), 2},
        {TEXT("sg.ShadowQuality"), 1},
        {TEXT("sg.GlobalIlluminationQuality"), 0},
        {TEXT("sg.ReflectionQuality"), 0},
        {TEXT("sg.PostProcessQuality"), 1},
        {TEXT("sg.TextureQuality"), 2},
        {TEXT("sg.EffectsQuality"), 1},
        {TEXT("sg.FoliageQuality"), 1},
        {TEXT("sg.ShadingQuality"), 1},
        {TEXT("r.AntiAliasingMethod"), 2},
        {TEXT("r.DynamicGlobalIlluminationMethod"), 0},
        {TEXT("r.ReflectionMethod"), 0},
        {TEXT("r.Lumen.DiffuseIndirect.Allow"), 0},
        {TEXT("r.Lumen.Reflections.Allow"), 0},
        {TEXT("r.Lumen.HardwareRayTracing"), 0},
        {TEXT("r.Lumen.ScreenProbeGather.HardwareRayTracing"), 0},
        {TEXT("r.Lumen.Reflections.HardwareRayTracing"), 0},
        {TEXT("r.RayTracing.Shadows"), 0},
        {TEXT("r.Shadow.Virtual.Enable"), 0},
        {TEXT("r.VolumetricFog.GridPixelSize"), 8},
        {TEXT("r.VolumetricFog.GridSizeZ"), 64},
        {TEXT("r.BloomQuality"), 3},
        {TEXT("r.LensFlareQuality"), 0},
        {TEXT("r.MotionBlurQuality"), 0},
        {TEXT("r.DepthOfFieldQuality"), 0},
        {TEXT("r.Tonemapper.Quality"), 3},
        {TEXT("r.TranslucencyLightingVolume.Dim"), 32},
        {TEXT("r.AmbientOcclusionLevels"), 1},
        {TEXT("r.MaxAnisotropy"), 8},
        {TEXT("r.Streaming.PoolSize"), 4096},
        {TEXT("r.Streaming.LimitPoolSizeToVRAM"), 1},
        {TEXT("r.NGX.DLSS.Enable"), 0},
        {TEXT("r.Streamline.DLSSG.Enable"), 0},
    });
    SetFloatIfAvailable(TEXT("r.ViewDistanceScale"), 0.8f);
    SetFloatIfAvailable(TEXT("r.Nanite.MaxPixelsPerEdge"), 2.0f);
    SetFloatIfAvailable(TEXT("r.Shadow.Virtual.ResolutionLodBiasDirectional"), 1.5f);
    SetFloatIfAvailable(TEXT("r.Shadow.Virtual.ResolutionLodBiasLocal"), 1.5f);
    SetFloatIfAvailable(TEXT("r.TSR.History.ScreenPercentage"), 100.0f);
    SetFloatIfAvailable(TEXT("r.TSR.History.SampleCount"), 8.0f);
    SetFloatIfAvailable(TEXT("r.ScreenPercentage"), 85.0f);

    UE_LOG(LogTemp, Display, TEXT("Ricochey profile: FLUIDE (%s), Lumen/HWRT/RT shadows off"), *AdapterName());
}

bool FRicocheyPerformanceProfile::ApplyForCurrentHardware()
{
    if (!IsUltraHardware())
    {
        UE_LOG(LogTemp, Display, TEXT("Ricochey profile: standard (%s)"), *AdapterName());
        return false;
    }

    const FIntPoint OutputResolution = RequestedOutputResolution();
    const float TsrHistoryPercentage = RecommendedTsrHistoryPercentage(OutputResolution);
    const int32 FogGridPixelSize = RecommendedFogGridPixelSize(OutputResolution);
    const int32 FogGridSizeZ = RecommendedFogGridSizeZ(OutputResolution);
    const TPair<const TCHAR*, int32> IntegerSettings[] = {
        {TEXT("sg.ViewDistanceQuality"), 4},
        {TEXT("sg.AntiAliasingQuality"), 4},
        {TEXT("sg.ShadowQuality"), 4},
        {TEXT("sg.GlobalIlluminationQuality"), 4},
        {TEXT("sg.ReflectionQuality"), 4},
        {TEXT("sg.PostProcessQuality"), 4},
        {TEXT("sg.TextureQuality"), 4},
        {TEXT("sg.EffectsQuality"), 4},
        {TEXT("sg.FoliageQuality"), 4},
        {TEXT("sg.ShadingQuality"), 4},
        {TEXT("r.AntiAliasingMethod"), 4},
        {TEXT("r.DynamicGlobalIlluminationMethod"), 1},
        {TEXT("r.ReflectionMethod"), 1},
        {TEXT("r.Lumen.DiffuseIndirect.Allow"), 1},
        {TEXT("r.Lumen.Reflections.Allow"), 1},
        {TEXT("r.RayTracing"), 1},
        {TEXT("r.Lumen.HardwareRayTracing"), 1},
        {TEXT("r.Lumen.HardwareRayTracing.LightingMode"), 1},
        {TEXT("r.Lumen.HardwareRayTracing.HitLighting.Allowed"), 1},
        {TEXT("r.Lumen.HardwareRayTracing.HitLighting.DirectLighting"), 1},
        {TEXT("r.Lumen.HardwareRayTracing.HitLighting.ShadowMode"), 2},
        {TEXT("r.Lumen.ScreenProbeGather.HardwareRayTracing"), 1},
        {TEXT("r.Lumen.ScreenProbeGather.ShortRangeAO.HardwareRayTracing"), 1},
        {TEXT("r.Lumen.Reflections.HardwareRayTracing"), 1},
        {TEXT("r.Lumen.Reflections.HardwareRayTracing.HitLighting"), 1},
        {TEXT("r.Lumen.Reflections.MaxBounces"), 6},
        {TEXT("r.Lumen.Reflections.ScreenTraces"), 1},
        {TEXT("r.Lumen.Reflections.Temporal"), 1},
        {TEXT("r.Lumen.Reflections.BilateralFilter"), 1},
        {TEXT("r.Lumen.Reflections.HardwareRayTracing.Translucent.MaxRefractionBounces"), 4},
        {TEXT("r.Lumen.TranslucencyReflections.FrontLayer.Enable"), 1},
        {TEXT("r.RayTracing.Shadows"), 1},
        {TEXT("r.RayTracing.Shadows.SamplesPerPixel"), 4},
        {TEXT("r.RayTracing.Shadows.EnableMaterials"), 1},
        {TEXT("r.Shadow.Denoiser"), 2},
        {TEXT("r.Shadow.Virtual.Enable"), 1},
        {TEXT("r.Shadow.MaxResolution"), 8192},
        {TEXT("r.Shadow.Virtual.SMRT.RayCountLocal"), 16},
        {TEXT("r.Shadow.Virtual.SMRT.SamplesPerRayLocal"), 8},
        {TEXT("r.Shadow.Virtual.SMRT.RayCountDirectional"), 16},
        {TEXT("r.Shadow.Virtual.SMRT.SamplesPerRayDirectional"), 8},
        {TEXT("r.VolumetricFog.GridPixelSize"), FogGridPixelSize},
        {TEXT("r.VolumetricFog.GridSizeZ"), FogGridSizeZ},
        {TEXT("r.VolumetricFog.HistoryMissSupersampleCount"), 16},
        {TEXT("r.TSR.History.R11G11B10"), 0},
        {TEXT("r.TSR.History.UpdateQuality"), 3},
        {TEXT("r.TSR.RejectionAntiAliasingQuality"), 2},
        {TEXT("r.TSR.Resurrection"), 1},
        {TEXT("r.BloomQuality"), 5},
        {TEXT("r.LensFlareQuality"), 3},
        {TEXT("r.MotionBlurQuality"), 4},
        {TEXT("r.DepthOfFieldQuality"), 4},
        {TEXT("r.Tonemapper.Quality"), 5},
        {TEXT("r.TranslucencyLightingVolume.Dim"), 128},
        {TEXT("r.AmbientOcclusionLevels"), 3},
        {TEXT("r.MaxAnisotropy"), 16},
        {TEXT("r.Streaming.PoolSize"), 12288},
        {TEXT("r.Streaming.LimitPoolSizeToVRAM"), 1},
    };
    for (const TPair<const TCHAR*, int32>& Setting : IntegerSettings)
    {
        SetIntIfAvailable(Setting.Key, Setting.Value);
    }

    // REFLETS METALLIQUES (David 03/08 : « je voulais plus du metallique avec
    // joli reflets »). Lumen ne lance de VRAIS rayons de reflexion que sous
    // r.Lumen.Reflections.MaxRoughnessToTrace, dont le defaut vaut 0.4 ;
    // au-dessus il retombe sur le screen probe gather, tres basse resolution
    // (aspect laiteux). Or les familles metalliques du jeu ont une rugosite
    // effective de 0.45 a 0.86 : l'acier rivete, l'acier rouille, la feuille
    // d'or et le cuivre patine ne recevaient donc AUCUN rayon malgre un
    // metallic de 0.82 a 1.0. C'est LA raison du « metal terne ».
    SetFloatIfAvailable(TEXT("r.Lumen.Reflections.MaxRoughnessToTrace"), 0.85f);
    SetFloatIfAvailable(TEXT("r.Lumen.Reflections.MaxRoughnessToTraceForFoliage"), 0.85f);
    SetFloatIfAvailable(TEXT("r.ViewDistanceScale"), 3.0f);
    SetFloatIfAvailable(TEXT("r.Nanite.MaxPixelsPerEdge"), 0.25f);
    SetFloatIfAvailable(TEXT("r.Shadow.Virtual.ResolutionLodBiasDirectional"), -2.5f);
    SetFloatIfAvailable(TEXT("r.Shadow.Virtual.ResolutionLodBiasLocal"), -2.5f);
    SetFloatIfAvailable(TEXT("r.TSR.History.ScreenPercentage"), TsrHistoryPercentage);
    SetFloatIfAvailable(TEXT("r.TSR.History.SampleCount"), 32.0f);
    SetFloatIfAvailable(TEXT("r.AmbientOcclusionMaxQuality"), 100.0f);

    const bool bDlssSuperResolution = SetIntIfAvailable(TEXT("r.NGX.DLSS.Enable"), 1);
    if (bDlssSuperResolution)
    {
        SetFloatIfAvailable(TEXT("r.ScreenPercentage"), 66.7f);
        SetIntIfAvailable(TEXT("r.NGX.DLSS.DenoiserMode"), 1);
    }
    else
    {
        // Sous Linux le paquet NVIDIA UE est Win64 : rendu natif + historique
        // TSR 200 %, sans faux indicateur DLSS.
        SetFloatIfAvailable(TEXT("r.ScreenPercentage"), 100.0f);
    }
    const bool bFrameGeneration = SetIntIfAvailable(TEXT("r.Streamline.DLSSG.Enable"), 3);
    const bool bReflex = SetIntIfAvailable(TEXT("t.Streamline.Reflex.Enable"), 1);
    if (bReflex)
    {
        SetIntIfAvailable(TEXT("t.Streamline.Reflex.Mode"), 2);
    }
    const bool bRayReconstruction = bDlssSuperResolution
        && SetIntIfAvailable(TEXT("r.NGX.DLSS.DenoiserMode"), 1);

    const auto ResolvedInt = [](const TCHAR* Name) -> int32
    {
        if (const IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(Name))
        {
            return Variable->GetInt();
        }
        return INDEX_NONE;
    };
    const auto ResolvedFloat = [](const TCHAR* Name) -> float
    {
        if (const IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(Name))
        {
            return Variable->GetFloat();
        }
        return -1.0f;
    };

    const int32 ResolvedAa = ResolvedInt(TEXT("r.AntiAliasingMethod"));
    const int32 ResolvedGi = ResolvedInt(TEXT("r.DynamicGlobalIlluminationMethod"));
    const int32 ResolvedReflections = ResolvedInt(TEXT("r.ReflectionMethod"));
    const int32 ResolvedHwrt = ResolvedInt(TEXT("r.Lumen.HardwareRayTracing"));
    const int32 ResolvedReflectionHwrt = ResolvedInt(
        TEXT("r.Lumen.Reflections.HardwareRayTracing"));
    const int32 ResolvedReflectionHitLighting = ResolvedInt(
        TEXT("r.Lumen.Reflections.HardwareRayTracing.HitLighting"));
    const int32 ResolvedRtShadows = ResolvedInt(TEXT("r.RayTracing.Shadows"));
    const int32 ResolvedVsm = ResolvedInt(TEXT("r.Shadow.Virtual.Enable"));
    const float ResolvedScreenPercentage = ResolvedFloat(TEXT("r.ScreenPercentage"));
    const bool bUltraProfileResolved = ResolvedAa == 4
        && ResolvedGi == 1
        && ResolvedReflections == 1
        && ResolvedHwrt == 1
        && ResolvedReflectionHwrt == 1
        && ResolvedReflectionHitLighting == 1
        && ResolvedRtShadows == 1
        && ResolvedVsm == 1
        && ResolvedScreenPercentage >= 50.0f;

    const FString UltraProfileStatus = FString::Printf(
        TEXT("RICOCHEY_ULTRA_PROFILE_STATUS status=%s adapter=%s AA=%d GI=%d reflections=%d HWRT=%d reflectionHWRT=%d hitLighting=%d RTshadows=%d VSM=%d screen=%.1f%% TSRhistory=%.0f%% output=%dx%d fog=%dx%d DLSS=%s FG=%s Reflex=%s RR=%s"),
        bUltraProfileResolved ? TEXT("OK") : TEXT("ERROR"),
        *AdapterName(),
        ResolvedAa,
        ResolvedGi,
        ResolvedReflections,
        ResolvedHwrt,
        ResolvedReflectionHwrt,
        ResolvedReflectionHitLighting,
        ResolvedRtShadows,
        ResolvedVsm,
        ResolvedScreenPercentage,
        TsrHistoryPercentage,
        OutputResolution.X,
        OutputResolution.Y,
        FogGridPixelSize,
        FogGridSizeZ,
        bDlssSuperResolution ? TEXT("on") : TEXT("plugin absent"),
        bFrameGeneration ? TEXT("on") : TEXT("plugin absent"),
        bReflex ? TEXT("on") : TEXT("plugin absent"),
        bRayReconstruction ? TEXT("on") : TEXT("plugin absent"));
    UE_LOG(LogTemp, Display, TEXT("%s"), *UltraProfileStatus);
#if UE_BUILD_SHIPPING
    // Les logs UE sont desactives dans le binaire joueur. Exposer uniquement
    // ce readback machine permet au smoke de prouver le profil reel sans
    // activer la journalisation Shipping generale.
    FPlatformMisc::LowLevelOutputDebugStringf(TEXT("%s\n"), *UltraProfileStatus);
#endif
    if (!bUltraProfileResolved)
    {
        UE_LOG(LogTemp, Error, TEXT("Ricochey Ultra profile did not resolve to its required renderer state"));
    }
    return bUltraProfileResolved;
}
