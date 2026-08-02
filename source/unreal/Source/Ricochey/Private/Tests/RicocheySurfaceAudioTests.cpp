#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Misc/Crc.h"
#include "RicocheyImpactAudio.h"
#include "RicocheySurfaceCatalog.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRicocheySurfaceCatalogTest,
    "Ricochey.Data.SurfaceCatalog",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheySurfaceCatalogTest::RunTest(const FString& Parameters)
{
    const TArray<FName> Tokens = FRicocheySurfaceCatalog::Tokens();
    TestEqual(TEXT("Twenty original surface families are registered"), Tokens.Num(), 20);
    for (const FName Token : Tokens)
    {
        const FRicocheySurfacePreset& Surface = FRicocheySurfaceCatalog::Resolve(Token.ToString());
        TestEqual(FString::Printf(TEXT("Token resolves exactly: %s"), *Token.ToString()), Surface.Token, Token);
        TestTrue(TEXT("Roughness scale is sane"), Surface.RoughnessScale >= 0.0f && Surface.RoughnessScale <= 1.25f);
        TestTrue(TEXT("Metallic scale is sane"), Surface.MetallicScale >= 0.0f && Surface.MetallicScale <= 1.0f);
        TestTrue(TEXT("Acoustic reflectivity is normalized"),
            Surface.AcousticReflectivity >= 0.0f && Surface.AcousticReflectivity <= 1.0f);
    }
    TestEqual(TEXT("Unknown surfaces fall back to brushed steel"),
        FRicocheySurfaceCatalog::Resolve(TEXT("unknown")).Token,
        FName(TEXT("brushed_steel")));
    TestEqual(TEXT("The Episode 1 finale inherits molten gold"),
        FRicocheySurfaceCatalog::EffectiveToken(TEXT("plein"), TEXT("auto"), 49, 0),
        FString(TEXT("molten_gold")));
    TestEqual(TEXT("Every gate in one stage keeps the same material"),
        FRicocheySurfaceCatalog::EffectiveToken(TEXT("chrome"), TEXT("auto"), 49, 9),
        FString(TEXT("molten_gold")));
    TestEqual(TEXT("French aliases are accepted for hand editing"),
        FRicocheySurfaceCatalog::Resolve(TEXT("bois")).Token,
        FName(TEXT("oak_planks")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRicocheySurfaceImpactAudioTest,
    "Ricochey.Audio.SurfaceImpacts",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheySurfaceImpactAudioTest::RunTest(const FString& Parameters)
{
    const FRicocheySurfacePreset& Steel = FRicocheySurfaceCatalog::Resolve(TEXT("riveted_steel"));
    const FRicocheySurfacePreset& Wood = FRicocheySurfaceCatalog::Resolve(TEXT("oak_planks"));
    const FRicocheyAcousticSpace Closed = FRicocheyImpactAudio::ComputeAcousticSpace(
        Steel, FVector2D(360.0f, 480.0f), 6200.0f, 0.08f, true);
    const FRicocheyAcousticSpace Open = FRicocheyImpactAudio::ComputeAcousticSpace(
        Steel, FVector2D(360.0f, 480.0f), 1800.0f, 0.80f, true);
    TestTrue(TEXT("A closed reflective chamber has more wet signal"), Closed.WetLevel > Open.WetLevel);
    TestTrue(TEXT("A deeper closed chamber has a longer tail"), Closed.TailSeconds > Open.TailSeconds);
    TestTrue(TEXT("Calculated echo stays subtle like the Godot reference"), Closed.WetLevel <= 0.18f);

    const FRicocheyImpactWave SteelA = FRicocheyImpactAudio::BuildImpactWave(
        Steel, Closed, ERicocheyImpactSound::WallX, 0x12345678u, 0.8f, true);
    const FRicocheyImpactWave SteelB = FRicocheyImpactAudio::BuildImpactWave(
        Steel, Closed, ERicocheyImpactSound::WallX, 0x12345678u, 0.8f, true);
    const FRicocheyImpactWave WoodWall = FRicocheyImpactAudio::BuildImpactWave(
        Wood, Closed, ERicocheyImpactSound::WallX, 0x12345678u, 0.8f, true);
    const FRicocheyImpactWave Paddle = FRicocheyImpactAudio::BuildImpactWave(
        Steel, Closed, ERicocheyImpactSound::Paddle, 0x12345678u, 0.8f, true);
    const TArray<ERicocheyImpactSound> OriginalGodotSounds = {
        ERicocheyImpactSound::WallX,
        ERicocheyImpactSound::WallY,
        ERicocheyImpactSound::FarWall,
        ERicocheyImpactSound::Paddle,
        ERicocheyImpactSound::Gate,
        ERicocheyImpactSound::Obstacle,
        ERicocheyImpactSound::Break,
        ERicocheyImpactSound::Electric,
        ERicocheyImpactSound::Cleared,
        ERicocheyImpactSound::Launch,
        ERicocheyImpactSound::Perfect,
        ERicocheyImpactSound::PowerUp,
        ERicocheyImpactSound::LevelUp,
        ERicocheyImpactSound::Lose,
        ERicocheyImpactSound::GameOver,
        ERicocheyImpactSound::Win,
    };
    for (const ERicocheyImpactSound Sound : OriginalGodotSounds)
    {
        const FRicocheyImpactWave Wave = FRicocheyImpactAudio::BuildImpactWave(
            Steel, Closed, Sound, 0x12345678u, 0.8f, true);
        TestTrue(
            FString::Printf(TEXT("Original Godot recipe %d produces PCM"), static_cast<int32>(Sound)),
            !Wave.Pcm.IsEmpty());
    }
    TestTrue(TEXT("Impact synthesis produces PCM"), !SteelA.Pcm.IsEmpty());
    TestTrue(TEXT("Impact duration remains bounded"),
        SteelA.DurationSeconds() >= 0.14f && SteelA.DurationSeconds() <= 1.50f);
    TestEqual(TEXT("Original Godot effects keep the 22.05 kHz character"), SteelA.SampleRate, 22050);
    TestTrue(TEXT("Impact synthesis is deterministic"), SteelA.Pcm == SteelB.Pcm);
    const uint32 SteelCrc = FCrc::MemCrc32(SteelA.Pcm.GetData(), SteelA.Pcm.Num() * sizeof(int16));
    const uint32 WoodWallCrc = FCrc::MemCrc32(WoodWall.Pcm.GetData(), WoodWall.Pcm.Num() * sizeof(int16));
    const uint32 PaddleCrc = FCrc::MemCrc32(Paddle.Pcm.GetData(), Paddle.Pcm.Num() * sizeof(int16));
    TestEqual(TEXT("Stage materials no longer replace the original wall timbre"), SteelCrc, WoodWallCrc);
    TestNotEqual(TEXT("Paddle keeps its longer original modal signature"), SteelCrc, PaddleCrc);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRicocheyImpactAudioNoHardClipTest,
    "Ricochey.Audio.ImpactSoftLimiterHasNoHardClipping",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheyImpactAudioNoHardClipTest::RunTest(const FString& Parameters)
{
    static_cast<void>(Parameters);
    // REGRESSION 18/07 (David : « le son crepite / sature au bout d'un
    // moment »). Le mastering ecretait EN DUR : les impacts forts partaient
    // deja distordus. Le limiteur doux ne doit jamais produire de plateau a
    // pleine echelle — un plateau = ecretage = crepitement.
    const FRicocheySurfacePreset& Steel = FRicocheySurfaceCatalog::Resolve(TEXT("riveted_steel"));
    // Espace le plus resonant : couloir ferme et profond, matiere reflechissante.
    const FRicocheyAcousticSpace Loudest = FRicocheyImpactAudio::ComputeAcousticSpace(
        Steel, FVector2D(360.0f, 480.0f), 3400.0f, 0.05f, true);

    // On balaie les recettes ET les forces : l'ecretage n'apparaissait que sur
    // les frappes fortes, ou la somme dry + 3 echos depasse le plein echelle.
    const TArray<ERicocheyImpactSound> Sounds = {
        ERicocheyImpactSound::WallX,
        ERicocheyImpactSound::Paddle,
        ERicocheyImpactSound::Gate,
        ERicocheyImpactSound::Obstacle,
        ERicocheyImpactSound::Break,
        ERicocheyImpactSound::GameOver,
    };
    int32 WorstRun = 0;
    for (const ERicocheyImpactSound Sound : Sounds)
    {
        for (const float Strength : {0.85f, 1.0f})
        {
            const FRicocheyImpactWave Wave = FRicocheyImpactAudio::BuildImpactWave(
                Steel, Loudest, Sound, 0x12345678u, Strength, true);
            if (Wave.Pcm.IsEmpty())
            {
                continue;
            }
            int32 Run = 0;
            for (const int16 Sample : Wave.Pcm)
            {
                // >= 32700 : la zone ou un ecretage dur colle les echantillons
                // au rail. Un limiteur doux peut l'effleurer, jamais s'y coller.
                if (FMath::Abs(static_cast<int32>(Sample)) >= 32700)
                {
                    WorstRun = FMath::Max(WorstRun, ++Run);
                }
                else
                {
                    Run = 0;
                }
            }
        }
    }
    TestTrue(
        FString::Printf(TEXT("No hard-clipped plateau on loud impacts (longest run = %d samples)"), WorstRun),
        WorstRun <= 3);
    return true;
}

#endif
