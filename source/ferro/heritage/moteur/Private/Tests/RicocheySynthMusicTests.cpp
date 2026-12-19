#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "RicocheySynthMusic.h"

namespace RicocheySynthMusicTestPrivate
{

constexpr int32 PeakCeiling = 27852; // 0,85 * 32767 arrondi au-dessus

int32 ExpectedFramesPerBar(const int32 SampleRate)
{
    return FMath::RoundToInt(
        SampleRate * FRicocheySynthMusic::BeatsPerBar * 60.0f / FRicocheySynthMusic::BeatsPerMinute);
}

int32 PeakAmplitude(const TArray<int16>& Pcm)
{
    int32 Peak = 0;
    for (const int16 Sample : Pcm)
    {
        Peak = FMath::Max(Peak, FMath::Abs(static_cast<int32>(Sample)));
    }
    return Peak;
}

double RmsAmplitude(const TArray<int16>& Pcm)
{
    if (Pcm.IsEmpty())
    {
        return 0.0;
    }
    double Sum = 0.0;
    for (const int16 Sample : Pcm)
    {
        Sum += static_cast<double>(Sample) * static_cast<double>(Sample);
    }
    return FMath::Sqrt(Sum / static_cast<double>(Pcm.Num()));
}

bool SamePcm(const FRicocheyMusicBar& A, const FRicocheyMusicBar& B)
{
    return A.Pcm.Num() == B.Pcm.Num()
        && FMemory::Memcmp(A.Pcm.GetData(), B.Pcm.GetData(), A.Pcm.Num() * sizeof(int16)) == 0;
}

// Ratio RMS(infra)/RMS(total) du signal mono (L+R)/2, DC retire, lowpass
// un-pole a ~90 Hz (alpha = 1 - exp(-2*pi*90/SampleRate)).
double InfraRatioMono(const FRicocheyMusicBar& Bar)
{
    const int32 FrameCount = Bar.Pcm.Num() / Bar.NumChannels;
    if (FrameCount <= 0)
    {
        return 0.0;
    }
    double Mean = 0.0;
    for (int32 Index = 0; Index < FrameCount; ++Index)
    {
        Mean += 0.5 * (static_cast<double>(Bar.Pcm[Index * 2]) + static_cast<double>(Bar.Pcm[Index * 2 + 1]));
    }
    Mean /= static_cast<double>(FrameCount);

    const double Alpha = 1.0 - FMath::Exp(-2.0 * PI * 90.0 / static_cast<double>(Bar.SampleRate));
    double Lowpass = 0.0;
    double SumLow = 0.0;
    double SumTotal = 0.0;
    for (int32 Index = 0; Index < FrameCount; ++Index)
    {
        const double Mono = 0.5 * (static_cast<double>(Bar.Pcm[Index * 2])
            + static_cast<double>(Bar.Pcm[Index * 2 + 1])) - Mean;
        Lowpass += Alpha * (Mono - Lowpass);
        SumLow += Lowpass * Lowpass;
        SumTotal += Mono * Mono;
    }
    return SumTotal > 0.0 ? FMath::Sqrt(SumLow / SumTotal) : 0.0;
}

// Residu stereo sous ~90 Hz : RMS(LP90(L-R)) / RMS(LP90(L+R)), avec deux
// un-poles en cascade a 90 Hz de part et d'autre (un seul pole laisserait fuir
// hats et nappe a -6 dB/octave et le critere ne mesurerait plus la zone sub).
double LowBandStereoLeakRatio(const FRicocheyMusicBar& Bar)
{
    const int32 FrameCount = Bar.Pcm.Num() / Bar.NumChannels;
    if (FrameCount <= 0)
    {
        return 0.0;
    }
    const double Alpha = 1.0 - FMath::Exp(-2.0 * PI * 90.0 / static_cast<double>(Bar.SampleRate));
    double DiffLp1 = 0.0;
    double DiffLp2 = 0.0;
    double SumLp1 = 0.0;
    double SumLp2 = 0.0;
    double DiffEnergy = 0.0;
    double SumEnergy = 0.0;
    for (int32 Index = 0; Index < FrameCount; ++Index)
    {
        const double LeftSample = static_cast<double>(Bar.Pcm[Index * 2]);
        const double RightSample = static_cast<double>(Bar.Pcm[Index * 2 + 1]);
        const double Diff = LeftSample - RightSample;
        const double Sum = LeftSample + RightSample;
        DiffLp1 += Alpha * (Diff - DiffLp1);
        DiffLp2 += Alpha * (DiffLp1 - DiffLp2);
        SumLp1 += Alpha * (Sum - SumLp1);
        SumLp2 += Alpha * (SumLp1 - SumLp2);
        DiffEnergy += DiffLp2 * DiffLp2;
        SumEnergy += SumLp2 * SumLp2;
    }
    return SumEnergy > 0.0 ? FMath::Sqrt(DiffEnergy / SumEnergy) : 1.0;
}

}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRicocheySynthMusicBarLengthTest,
    "Ricochey.Audio.SynthMusic.BarLength",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheySynthMusicBarLengthTest::RunTest(const FString& Parameters)
{
    using namespace RicocheySynthMusicTestPrivate;
    const bool QualityModes[2] = { true, false };
    for (const bool bHighQuality : QualityModes)
    {
        for (int32 Intensity = 0; Intensity <= 3; ++Intensity)
        {
            const FRicocheyMusicBar Bar = FRicocheySynthMusic::BuildBar(0xA5F00D11u, 7, Intensity, bHighQuality);
            TestEqual(TEXT("Bars are stereo interleaved"), Bar.NumChannels, 2);
            TestEqual(TEXT("Sample rate follows the quality switch"),
                Bar.SampleRate, bHighQuality ? 48000 : 24000);
            TestEqual(
                FString::Printf(TEXT("Bar length is exact (hq=%d intensity=%d)"),
                    bHighQuality ? 1 : 0, Intensity),
                Bar.Pcm.Num(),
                ExpectedFramesPerBar(Bar.SampleRate) * 2);
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRicocheySynthMusicDeterminismTest,
    "Ricochey.Audio.SynthMusic.Determinism",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheySynthMusicDeterminismTest::RunTest(const FString& Parameters)
{
    using namespace RicocheySynthMusicTestPrivate;
    const FRicocheyMusicBar BarA = FRicocheySynthMusic::BuildBar(0xDEADBEEFu, 3, 2, true);
    const FRicocheyMusicBar BarB = FRicocheySynthMusic::BuildBar(0xDEADBEEFu, 3, 2, true);
    TestTrue(TEXT("Identical inputs give identical PCM (hq)"), SamePcm(BarA, BarB));

    const FRicocheyMusicBar LowA = FRicocheySynthMusic::BuildBar(0x0DDBA11u, 5, 3, false);
    const FRicocheyMusicBar LowB = FRicocheySynthMusic::BuildBar(0x0DDBA11u, 5, 3, false);
    TestTrue(TEXT("Identical inputs give identical PCM (lq)"), SamePcm(LowA, LowB));

    const FRicocheyMusicBar OtherSeed = FRicocheySynthMusic::BuildBar(0xDEADBEF0u, 3, 2, true);
    TestFalse(TEXT("A different seed changes the groove"), SamePcm(BarA, OtherSeed));

    const FRicocheyMusicBar StingerA = FRicocheySynthMusic::BuildStinger(ERicocheyStinger::StageClear, 0x600DF00Du, true);
    const FRicocheyMusicBar StingerB = FRicocheySynthMusic::BuildStinger(ERicocheyStinger::StageClear, 0x600DF00Du, true);
    TestTrue(TEXT("Stingers are deterministic"), SamePcm(StingerA, StingerB));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRicocheySynthMusicLevelsTest,
    "Ricochey.Audio.SynthMusic.Levels",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheySynthMusicLevelsTest::RunTest(const FString& Parameters)
{
    using namespace RicocheySynthMusicTestPrivate;
    const FRicocheyMusicBar Boost = FRicocheySynthMusic::BuildBar(0x12345678u, 1, 2, true);
    TestTrue(TEXT("An intensity 2 bar stays above -40 dBFS"),
        RmsAmplitude(Boost.Pcm) > 32767.0 * 0.01);

    const bool QualityModes[2] = { true, false };
    for (const bool bHighQuality : QualityModes)
    {
        for (int32 Intensity = 0; Intensity <= 3; ++Intensity)
        {
            const FRicocheyMusicBar Bar = FRicocheySynthMusic::BuildBar(0x12345678u, 1, Intensity, bHighQuality);
            TestTrue(
                FString::Printf(TEXT("Peak stays under 0.85 FS (hq=%d intensity=%d)"),
                    bHighQuality ? 1 : 0, Intensity),
                PeakAmplitude(Bar.Pcm) <= PeakCeiling);
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRicocheySynthMusicProgressionTest,
    "Ricochey.Audio.SynthMusic.Progression",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheySynthMusicProgressionTest::RunTest(const FString& Parameters)
{
    using namespace RicocheySynthMusicTestPrivate;
    FRicocheyMusicBar Bars[FRicocheySynthMusic::BarsPerProgression];
    for (int32 BarIndex = 0; BarIndex < FRicocheySynthMusic::BarsPerProgression; ++BarIndex)
    {
        Bars[BarIndex] = FRicocheySynthMusic::BuildBar(0x0BADF00Du, BarIndex, 1, true);
        TestEqual(
            FString::Printf(TEXT("Bar %d keeps the exact bar length"), BarIndex),
            Bars[BarIndex].Pcm.Num(),
            ExpectedFramesPerBar(Bars[BarIndex].SampleRate) * 2);
    }
    for (int32 First = 0; First < FRicocheySynthMusic::BarsPerProgression; ++First)
    {
        for (int32 Second = First + 1; Second < FRicocheySynthMusic::BarsPerProgression; ++Second)
        {
            TestFalse(
                FString::Printf(TEXT("Bars %d and %d carry different chords"), First, Second),
                SamePcm(Bars[First], Bars[Second]));
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRicocheySynthMusicStingersTest,
    "Ricochey.Audio.SynthMusic.Stingers",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheySynthMusicStingersTest::RunTest(const FString& Parameters)
{
    using namespace RicocheySynthMusicTestPrivate;
    struct FStingerCase
    {
        ERicocheyStinger Kind;
        float MinSeconds;
        float MaxSeconds;
    };
    const FStingerCase Cases[] =
    {
        { ERicocheyStinger::StageClear,     1.00f,  1.40f },
        { ERicocheyStinger::GameOver,       1.70f,  2.30f },
        { ERicocheyStinger::LifeLost,       0.45f,  0.75f },
        { ERicocheyStinger::ComboMilestone, 0.30f,  0.50f },
        { ERicocheyStinger::UiClick,        0.055f, 0.09f },
        { ERicocheyStinger::UiConfirm,      0.12f,  0.19f },
        { ERicocheyStinger::UiBack,         0.09f,  0.15f },
    };
    const bool QualityModes[2] = { true, false };
    for (const bool bHighQuality : QualityModes)
    {
        for (const FStingerCase& Item : Cases)
        {
            const FRicocheyMusicBar Stinger =
                FRicocheySynthMusic::BuildStinger(Item.Kind, 0x7157A11Cu, bHighQuality);
            const int32 KindIndex = static_cast<int32>(Item.Kind);
            TestEqual(
                FString::Printf(TEXT("Stinger %d is stereo interleaved"), KindIndex),
                Stinger.NumChannels, 2);
            const float Duration = Stinger.DurationSeconds();
            TestTrue(
                FString::Printf(TEXT("Stinger %d duration is in range (hq=%d)"),
                    KindIndex, bHighQuality ? 1 : 0),
                Duration >= Item.MinSeconds && Duration <= Item.MaxSeconds);
            const int32 Peak = PeakAmplitude(Stinger.Pcm);
            TestTrue(
                FString::Printf(TEXT("Stinger %d is not silent"), KindIndex),
                Peak > 1500);
            TestTrue(
                FString::Printf(TEXT("Stinger %d peak stays under 0.85 FS"), KindIndex),
                Peak <= PeakCeiling);
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRicocheySynthMusicInfrabassTest,
    "Ricochey.Audio.SynthMusic.Infrabass",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheySynthMusicInfrabassTest::RunTest(const FString& Parameters)
{
    using namespace RicocheySynthMusicTestPrivate;
    // Seuil 0,30 : mesure sur ce mix, le ratio vaut 0,75-0,83 selon l'accord
    // (sub gain 0,72 pre-clip, fondamentales 43,65-65,41 Hz passees a 0,72-0,90
    // par le un-pole 90 Hz ; le corps 45-60 Hz du kick 4/4 compte aussi).
    // Le seuil garde une marge 2,5x et attrape les regressions franches
    // (sub oublie ou filtre, sidechain cassee qui ecrase l'infra au softclip,
    // remix aigu) ; il ne pretend pas isoler le stem sub du kick, les deux
    // partagent legitimement la bande.
    for (int32 BarIndex = 0; BarIndex < FRicocheySynthMusic::BarsPerProgression; ++BarIndex)
    {
        const FRicocheyMusicBar Drop = FRicocheySynthMusic::BuildBar(0xF00DBA55u, BarIndex, 2, true);
        TestTrue(
            FString::Printf(TEXT("Bar %d at intensity 2 is not silent"), BarIndex),
            RmsAmplitude(Drop.Pcm) > 32767.0 * 0.01);
        const double Ratio = InfraRatioMono(Drop);
        TestTrue(
            FString::Printf(TEXT("Bar %d keeps at least 30%% of its RMS below ~90 Hz (ratio=%.3f)"),
                BarIndex, Ratio),
            Ratio >= 0.30);
    }

    // Menu : le drone sub est present des l'intensite 0. Seuil 0,45,
    // discriminant : mesure 0,833 avec le drone, 0,295 avec la nappe seule
    // (174-520 Hz, fuite -6 dB/octave du un-pole) — marge ~50 % de chaque cote.
    const FRicocheyMusicBar Menu = FRicocheySynthMusic::BuildBar(0xF00DBA55u, 0, 0, true);
    const double MenuRatio = InfraRatioMono(Menu);
    TestTrue(
        FString::Printf(TEXT("Menu drone keeps sub weight below ~90 Hz (ratio=%.3f)"), MenuRatio),
        MenuRatio > 0.45);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRicocheySynthMusicMonoSubTest,
    "Ricochey.Audio.SynthMusic.MonoSub",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheySynthMusicMonoSubTest::RunTest(const FString& Parameters)
{
    using namespace RicocheySynthMusicTestPrivate;
    // Sous ~90 Hz le residu stereo doit rester >= 30 dB sous le contenu mono
    // (ratio <= 0,0316). Sub, kick, snare et stabs sont mono par construction
    // et le softclip final travaille en mid/side (side lineaire), donc il ne
    // subsiste que la fuite -12 dB/octave de la nappe desaccordee (voix
    // >= 261,6 Hz) et de la couche Haas du wobble (passe-haut 3 poles 1 kHz),
    // bornee analytiquement vers -37 dB : marge > 2x sur le seuil.
    // BarIndex 2 = accord C, wobble le plus grave (130,8 Hz) : pire cas.
    for (int32 Intensity = 0; Intensity <= 3; ++Intensity)
    {
        const FRicocheyMusicBar Bar = FRicocheySynthMusic::BuildBar(0xD07EBA55u, 2, Intensity, true);
        const double Leak = LowBandStereoLeakRatio(Bar);
        TestTrue(
            FString::Printf(TEXT("Sub band is mono at intensity %d (leak=%.4f)"), Intensity, Leak),
            Leak <= 0.0316);
    }
    const FRicocheyMusicBar LowQuality = FRicocheySynthMusic::BuildBar(0xD07EBA55u, 2, 2, false);
    const double LowQualityLeak = LowBandStereoLeakRatio(LowQuality);
    TestTrue(
        FString::Printf(TEXT("Sub band stays mono in low quality (leak=%.4f)"), LowQualityLeak),
        LowQualityLeak <= 0.0316);
    return true;
}

#endif
