#include "RicocheySurfaceCatalog.h"

namespace
{
FRicocheySurfacePreset Surface(
    const TCHAR* Token,
    const FLinearColor& Tint,
    const float ThemeInfluence,
    const float PatternScale,
    const float RoughnessScale,
    const float MetallicScale,
    const float EmissiveStrength,
    const float Reflectivity,
    const float Fundamental,
    const float Overtone,
    const float Noise,
    const float Decay,
    const float PitchDrop = 0.0f)
{
    FRicocheySurfacePreset Result;
    Result.Token = FName(Token);
    Result.BaseTint = Tint;
    Result.ThemeInfluence = ThemeInfluence;
    Result.PatternScale = PatternScale;
    Result.RoughnessScale = RoughnessScale;
    Result.MetallicScale = MetallicScale;
    Result.EmissiveStrength = EmissiveStrength;
    Result.AcousticReflectivity = Reflectivity;
    Result.ImpactFundamentalHz = Fundamental;
    Result.ImpactOvertoneRatio = Overtone;
    Result.ImpactNoiseMix = Noise;
    Result.ImpactDecaySeconds = Decay;
    Result.ImpactPitchDrop = PitchDrop;
    return Result;
}

const TArray<FRicocheySurfacePreset>& Presets()
{
    static const TArray<FRicocheySurfacePreset> Values = {
        Surface(TEXT("riveted_steel"), FLinearColor(0.78f, 0.82f, 0.88f), 0.12f, 0.82f, 1.00f, 1.00f, 0.00f, 0.92f, 760.0f, 2.73f, 0.10f, 0.62f),
        Surface(TEXT("brushed_steel"), FLinearColor(0.72f, 0.78f, 0.86f), 0.18f, 0.70f, 0.82f, 1.00f, 0.00f, 0.90f, 980.0f, 2.06f, 0.07f, 0.54f),
        Surface(TEXT("rusted_steel"), FLinearColor(0.88f, 0.58f, 0.34f), 0.08f, 0.92f, 1.08f, 0.82f, 0.00f, 0.62f, 410.0f, 2.21f, 0.34f, 0.31f),
        Surface(TEXT("oak_planks"), FLinearColor(0.92f, 0.72f, 0.46f), 0.08f, 0.78f, 1.00f, 0.00f, 0.00f, 0.34f, 176.0f, 2.02f, 0.48f, 0.19f),
        Surface(TEXT("walnut_planks"), FLinearColor(0.58f, 0.32f, 0.18f), 0.10f, 0.82f, 1.08f, 0.00f, 0.00f, 0.30f, 142.0f, 2.18f, 0.42f, 0.23f),
        Surface(TEXT("bamboo_slats"), FLinearColor(0.96f, 0.82f, 0.54f), 0.12f, 0.90f, 0.92f, 0.00f, 0.00f, 0.37f, 224.0f, 1.84f, 0.38f, 0.16f),
        Surface(TEXT("stained_glass"), FLinearColor(1.00f, 0.88f, 1.00f), 0.42f, 0.72f, 0.76f, 0.00f, 0.48f, 0.88f, 1680.0f, 1.51f, 0.04f, 0.72f),
        Surface(TEXT("mosaic_glass"), FLinearColor(0.88f, 0.96f, 1.00f), 0.55f, 0.86f, 0.88f, 0.00f, 0.28f, 0.78f, 1320.0f, 1.73f, 0.08f, 0.51f),
        Surface(TEXT("neon_liquid"), FLinearColor(0.68f, 0.88f, 1.00f), 0.68f, 0.62f, 0.70f, 0.24f, 2.80f, 0.66f, 126.0f, 3.10f, 0.18f, 0.42f, 0.72f),
        Surface(TEXT("glazed_brick"), FLinearColor(1.00f, 0.72f, 0.22f), 0.20f, 0.88f, 0.80f, 0.00f, 0.00f, 0.58f, 820.0f, 1.79f, 0.15f, 0.29f),
        Surface(TEXT("led_tiles"), FLinearColor(0.64f, 0.86f, 1.00f), 0.78f, 0.62f, 0.74f, 0.28f, 4.20f, 0.72f, 740.0f, 2.00f, 0.06f, 0.37f),
        Surface(TEXT("gold_foil"), FLinearColor(1.00f, 0.77f, 0.34f), 0.08f, 0.90f, 0.82f, 1.00f, 0.00f, 0.95f, 560.0f, 2.41f, 0.13f, 0.74f),
        Surface(TEXT("molten_gold"), FLinearColor(1.00f, 0.68f, 0.22f), 0.16f, 0.66f, 0.66f, 1.00f, 0.35f, 0.94f, 392.0f, 2.62f, 0.10f, 0.83f, 0.28f),
        Surface(TEXT("gold_plaster"), FLinearColor(1.00f, 0.76f, 0.28f), 0.10f, 0.84f, 1.02f, 0.22f, 0.00f, 0.48f, 286.0f, 2.12f, 0.39f, 0.25f),
        Surface(TEXT("chrome_panels"), FLinearColor(0.92f, 0.96f, 1.00f), 0.24f, 0.74f, 0.66f, 1.00f, 0.00f, 0.98f, 1180.0f, 2.49f, 0.04f, 0.81f),
        Surface(TEXT("ceramic_pearl"), FLinearColor(1.00f, 0.86f, 0.96f), 0.44f, 0.82f, 0.78f, 0.00f, 0.08f, 0.62f, 1040.0f, 1.64f, 0.11f, 0.34f),
        Surface(TEXT("wet_concrete"), FLinearColor(0.38f, 0.44f, 0.52f), 0.18f, 0.76f, 1.04f, 0.00f, 0.00f, 0.46f, 238.0f, 2.34f, 0.62f, 0.18f),
        Surface(TEXT("copper_patina"), FLinearColor(0.68f, 0.78f, 0.66f), 0.12f, 0.82f, 0.94f, 0.90f, 0.00f, 0.82f, 470.0f, 2.54f, 0.22f, 0.47f),
        Surface(TEXT("carbon_fiber"), FLinearColor(0.22f, 0.26f, 0.34f), 0.28f, 1.12f, 0.76f, 0.32f, 0.00f, 0.55f, 318.0f, 2.86f, 0.19f, 0.22f),
        Surface(TEXT("obsidian_mirror"), FLinearColor(0.12f, 0.08f, 0.18f), 0.38f, 0.72f, 0.58f, 0.00f, 0.04f, 0.96f, 920.0f, 1.91f, 0.03f, 0.68f),
    };
    return Values;
}

FString Normalize(FString Token)
{
    Token = Token.TrimStartAndEnd().ToLower();
    Token.ReplaceInline(TEXT("-"), TEXT("_"));
    Token.ReplaceInline(TEXT(" "), TEXT("_"));
    static const TMap<FString, FString> Aliases = {
        {TEXT("fer"), TEXT("riveted_steel")},
        {TEXT("acier"), TEXT("brushed_steel")},
        {TEXT("metal"), TEXT("brushed_steel")},
        {TEXT("rouille"), TEXT("rusted_steel")},
        {TEXT("bois"), TEXT("oak_planks")},
        {TEXT("verre"), TEXT("stained_glass")},
        {TEXT("mosaique"), TEXT("mosaic_glass")},
        {TEXT("brique"), TEXT("glazed_brick")},
        {TEXT("or"), TEXT("gold_foil")},
        {TEXT("chrome"), TEXT("chrome_panels")},
        {TEXT("beton"), TEXT("wet_concrete")},
        {TEXT("cuivre"), TEXT("copper_patina")},
        {TEXT("carbone"), TEXT("carbon_fiber")},
    };
    if (const FString* Alias = Aliases.Find(Token))
    {
        return *Alias;
    }
    return Token;
}

FString AutomaticToken(const int32 StageIndex)
{
    if (StageIndex == 49)
    {
        return TEXT("molten_gold");
    }
    const TArray<FRicocheySurfacePreset>& Values = Presets();
    return Values[FMath::Abs(StageIndex) % Values.Num()].Token.ToString();
}
}

const FRicocheySurfacePreset& FRicocheySurfaceCatalog::Resolve(const FString& Token)
{
    const FString Normalized = Normalize(Token);
    const TArray<FRicocheySurfacePreset>& Values = Presets();
    if (const FRicocheySurfacePreset* Match = Values.FindByPredicate(
        [&Normalized](const FRicocheySurfacePreset& Preset)
        {
            return Preset.Token.ToString().Equals(Normalized, ESearchCase::IgnoreCase);
        }))
    {
        return *Match;
    }
    return Values[1];
}

FString FRicocheySurfaceCatalog::EffectiveToken(
    const FString& GateCover,
    const FString& ThemeWall,
    const int32 StageIndex,
    const int32 GateIndex)
{
    // Material identity belongs to the stage, never to an individual gate.
    // These arguments remain for level-data API compatibility, but cannot
    // introduce a second visual family halfway through a stage.
    (void)GateCover;
    (void)GateIndex;
    FString Candidate = Normalize(ThemeWall);
    if (Candidate.IsEmpty() || Candidate == TEXT("plein") || Candidate == TEXT("auto"))
    {
        Candidate = AutomaticToken(StageIndex);
    }
    return Resolve(Candidate).Token.ToString();
}

TArray<FName> FRicocheySurfaceCatalog::Tokens()
{
    TArray<FName> Result;
    Result.Reserve(Presets().Num());
    for (const FRicocheySurfacePreset& Preset : Presets())
    {
        Result.Add(Preset.Token);
    }
    return Result;
}

FString FRicocheySurfaceCatalog::TextureObjectPath(const FName Token, const TCHAR* Suffix)
{
    const FString Name = Resolve(Token.ToString()).Token.ToString();
    const FString Asset = FString::Printf(TEXT("T_%s_%s"), *Name, Suffix);
    return FString::Printf(
        TEXT("/Game/Ricochey/Art/Surfaces/%s/%s.%s"),
        *Name,
        *Asset,
        *Asset);
}
