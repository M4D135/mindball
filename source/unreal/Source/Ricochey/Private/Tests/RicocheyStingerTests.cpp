#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "RicocheyImpactAudio.h"
#include "RicocheySurfaceCatalog.h"
#include "RicocheySynthMusic.h"
#include "RicocheyUserSettings.h"

namespace RicocheyStingerTestPrivate
{

// Miroirs des tables du sequenceur : figent le contrat d'accordage. Gamme
// La eolien et triades de la progression Am - F - C - G (pitch classes
// depuis La), memes valeurs que RicocheySynthMusic.cpp.
constexpr int32 ScalePitchClasses[7] = { 0, 2, 3, 5, 7, 8, 10 };
constexpr int32 ChordTriadPc[4][3] =
{
    {  0,  3,  7 },
    {  8,  0,  3 },
    {  3,  7, 10 },
    { 10,  2,  5 },
};
constexpr int32 GameOverFallSemitones[4][4] =
{
    {  7,  5,  3,  0 },
    {  3,  0, -2, -4 },
    { 10,  8,  7,  3 },
    {  5,  3,  0, -2 },
};
constexpr int32 ComboStabLowSemitones[4][3] =
{
    { 12, 15, 19 },
    {  8, 12, 15 },
    { 15, 19, 22 },
    { 10, 14, 17 },
};
constexpr int32 ComboStabHighSemitones[4][3] =
{
    { 17, 20, 24 },
    { 12, 15, 19 },
    { 20, 24, 27 },
    { 15, 19, 22 },
};

float NoteHz(const float SemitonesFromA110)
{
    return 110.0f * FMath::Pow(2.0f, SemitonesFromA110 / 12.0f);
}

int32 PitchClassNearSemitone(const int32 PitchClass, const int32 AnchorSemitones)
{
    int32 Note = PitchClass;
    while (Note < AnchorSemitones - 6)
    {
        Note += 12;
    }
    while (Note > AnchorSemitones + 6)
    {
        Note -= 12;
    }
    return Note;
}

void BuildTriadArpeggio(const int32 Chord, const int32 RootSemitone, int32* Out, const int32 Count)
{
    int32 Previous = RootSemitone - 1;
    for (int32 Note = 0; Note < Count; ++Note)
    {
        int32 Value = ChordTriadPc[Chord][Note % 3] - 48;
        while (Value <= Previous)
        {
            Value += 12;
        }
        Out[Note] = Value;
        Previous = Value;
    }
}

// Ecart en cents entre une frequence et la note de la gamme la plus proche
// (grille La 110 repliee a l'octave). ExtraPitchClass autorise une alteration
// documentee (tierce picarde de l'impact StageClear), INDEX_NONE sinon.
double CentsToScale(const float FrequencyHz, const int32 ExtraPitchClass)
{
    const double Semitones = 12.0 * FMath::Log2(static_cast<double>(FrequencyHz) / 110.0);
    double Best = 1200.0;
    for (int32 Index = 0; Index < 8; ++Index)
    {
        if (Index == 7 && ExtraPitchClass == INDEX_NONE)
        {
            continue;
        }
        const int32 PitchClass = Index == 7 ? ExtraPitchClass : ScalePitchClasses[Index];
        double Delta = Semitones - static_cast<double>(PitchClass);
        Delta -= 12.0 * FMath::RoundToDouble(Delta / 12.0);
        Best = FMath::Min(Best, FMath::Abs(Delta) * 100.0);
    }
    return Best;
}

TArray<float> MonoFromBar(const FRicocheyMusicBar& Bar)
{
    const int32 FrameCount = Bar.Pcm.Num() / FMath::Max(1, Bar.NumChannels);
    TArray<float> Mono;
    Mono.SetNumUninitialized(FrameCount);
    for (int32 Index = 0; Index < FrameCount; ++Index)
    {
        Mono[Index] = 0.5f * (static_cast<float>(Bar.Pcm[Index * 2])
            + static_cast<float>(Bar.Pcm[Index * 2 + 1])) / 32768.0f;
    }
    return Mono;
}

TArray<float> MonoFromImpact(const FRicocheyImpactWave& Wave)
{
    TArray<float> Mono;
    Mono.SetNumUninitialized(Wave.Pcm.Num());
    for (int32 Index = 0; Index < Wave.Pcm.Num(); ++Index)
    {
        Mono[Index] = static_cast<float>(Wave.Pcm[Index]) / 32768.0f;
    }
    return Mono;
}

// Puissance de Goertzel en fenetre rectangulaire : les signaux testes ont
// deja des enveloppes d'attaque/decroissance et des fondus de bord, donc pas
// de discontinuite ; une fenetre de Hann ecraserait au contraire les
// premieres notes des arpeges (verifie par simulation hors ligne).
double GoertzelPower(const TArray<float>& Mono, const int32 SampleRate, const float FrequencyHz)
{
    const int32 Count = Mono.Num();
    if (Count < 8)
    {
        return 0.0;
    }
    const double Omega = 2.0 * PI * static_cast<double>(FrequencyHz) / static_cast<double>(SampleRate);
    const double Coefficient = 2.0 * FMath::Cos(Omega);
    double S1 = 0.0;
    double S2 = 0.0;
    for (int32 Index = 0; Index < Count; ++Index)
    {
        const double S0 = static_cast<double>(Mono[Index]) + Coefficient * S1 - S2;
        S2 = S1;
        S1 = S0;
    }
    return S1 * S1 + S2 * S2 - Coefficient * S1 * S2;
}

// Le ton attendu doit dominer ses voisins a un quart de ton (+/- 50 cents) :
// prouve que le PCM contient bien la note accordee, pas une note voisine.
// MinRatio depend de la largeur de raie : les stingers du synthe ont des
// decroissances longues (raies fines, marge > 3x), les voix d'impact sont
// breves (raies larges), donc un seuil plus prudent.
bool ToneDominatesNeighbours(
    const TArray<float>& Mono,
    const int32 SampleRate,
    const float FrequencyHz,
    const double MinRatio)
{
    const double OnPeak = GoertzelPower(Mono, SampleRate, FrequencyHz);
    const double Above = GoertzelPower(Mono, SampleRate, FrequencyHz * FMath::Pow(2.0f, 50.0f / 1200.0f));
    const double Below = GoertzelPower(Mono, SampleRate, FrequencyHz * FMath::Pow(2.0f, -50.0f / 1200.0f));
    return OnPeak > MinRatio * Above && OnPeak > MinRatio * Below;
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

bool SamePcm(const TArray<int16>& A, const TArray<int16>& B)
{
    return A.Num() == B.Num()
        && FMemory::Memcmp(A.GetData(), B.GetData(), A.Num() * sizeof(int16)) == 0;
}

}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRicocheyStingerChordToneScaleTest,
    "Ricochey.Audio.Stingers.ChordToneScale",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheyStingerChordToneScaleTest::RunTest(const FString& Parameters)
{
    using namespace RicocheyStingerTestPrivate;
    // Le point d'accordage unique doit rester diatonique La eolien et garder
    // le registre demande (octave la plus proche de l'ancre).
    const ERicocheyChordTone Tones[4] =
    {
        ERicocheyChordTone::Root,
        ERicocheyChordTone::Third,
        ERicocheyChordTone::Fifth,
        ERicocheyChordTone::Ninth,
    };
    const float Anchors[11] = {
        110.0f, 220.0f, 330.0f, 470.0f, 523.0f, 660.0f, 784.0f, 880.0f, 990.0f, 1047.0f, 1319.0f };
    for (int32 Chord = 0; Chord < FRicocheySynthMusic::BarsPerProgression; ++Chord)
    {
        for (const ERicocheyChordTone Tone : Tones)
        {
            for (const float Anchor : Anchors)
            {
                const float Frequency = FRicocheySynthMusic::ChordToneHz(Chord, Tone, Anchor);
                TestTrue(
                    FString::Printf(TEXT("Chord %d tone %d anchor %.0f stays in the aeolian scale"),
                        Chord, static_cast<int32>(Tone), Anchor),
                    CentsToScale(Frequency, INDEX_NONE) < 1.0);
                TestTrue(
                    FString::Printf(TEXT("Chord %d tone %d anchor %.0f keeps the anchor register"),
                        Chord, static_cast<int32>(Tone), Anchor),
                    FMath::Abs(FMath::Log2(Frequency / Anchor)) <= 0.501f);
            }
        }
    }

    // Points fixes : la mesure Am reproduit les recettes d'origine.
    TestTrue(TEXT("Am root near 880 is the original A5"),
        FMath::IsNearlyEqual(FRicocheySynthMusic::ChordToneHz(0, ERicocheyChordTone::Root, 880.0f), 880.0f, 0.5f));
    TestTrue(TEXT("Am fifth near 660 is the original E5"),
        FMath::IsNearlyEqual(FRicocheySynthMusic::ChordToneHz(0, ERicocheyChordTone::Fifth, 660.0f), 659.26f, 0.5f));
    TestTrue(TEXT("C root near 523 is C5"),
        FMath::IsNearlyEqual(FRicocheySynthMusic::ChordToneHz(2, ERicocheyChordTone::Root, 523.0f), 523.25f, 0.5f));
    TestTrue(TEXT("F root near 110 drops to F2"),
        FMath::IsNearlyEqual(FRicocheySynthMusic::ChordToneHz(1, ERicocheyChordTone::Root, 110.0f), 87.31f, 0.5f));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRicocheyStingerTuningTest,
    "Ricochey.Audio.Stingers.TunedToSequencer",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheyStingerTuningTest::RunTest(const FString& Parameters)
{
    using namespace RicocheyStingerTestPrivate;
    // Pour chaque accord de la progression, les notes attendues de chaque
    // stinger accordable doivent etre dans la gamme courante (cents) et
    // dominer leurs voisines a un quart de ton dans le PCM rendu. Les subs
    // glissants et le bruit de LifeLost ne sont pas des notes tenues : ils ne
    // font pas partie du contrat verifie ici.
    for (int32 Chord = 0; Chord < FRicocheySynthMusic::BarsPerProgression; ++Chord)
    {
        struct FExpectedTone
        {
            float FrequencyHz;
            int32 PicardyPc; // INDEX_NONE sauf tierce majeure de StageClear
        };
        struct FTunedStingerCase
        {
            ERicocheyStinger Kind;
            TArray<FExpectedTone> Tones;
        };
        TArray<FTunedStingerCase> Cases;

        // UiClick : fondamentale, registre 880.
        {
            FTunedStingerCase Item;
            Item.Kind = ERicocheyStinger::UiClick;
            Item.Tones.Add({ FRicocheySynthMusic::ChordToneHz(Chord, ERicocheyChordTone::Root, 880.0f), INDEX_NONE });
            Cases.Add(Item);
        }
        // UiConfirm : quinte puis neuvieme.
        {
            FTunedStingerCase Item;
            Item.Kind = ERicocheyStinger::UiConfirm;
            Item.Tones.Add({ FRicocheySynthMusic::ChordToneHz(Chord, ERicocheyChordTone::Fifth, 660.0f), INDEX_NONE });
            Item.Tones.Add({ FRicocheySynthMusic::ChordToneHz(Chord, ERicocheyChordTone::Ninth, 990.0f), INDEX_NONE });
            Cases.Add(Item);
        }
        // ComboMilestone : les deux stabs diatoniques.
        {
            FTunedStingerCase Item;
            Item.Kind = ERicocheyStinger::ComboMilestone;
            for (int32 Voice = 0; Voice < 3; ++Voice)
            {
                Item.Tones.Add({ NoteHz(static_cast<float>(ComboStabLowSemitones[Chord][Voice])), INDEX_NONE });
                Item.Tones.Add({ NoteHz(static_cast<float>(ComboStabHighSemitones[Chord][Voice])), INDEX_NONE });
            }
            Cases.Add(Item);
        }
        // StageClear : montee en triade puis resolution majeure (la tierce
        // picarde est l'alteration documentee de l'accord mineur Am).
        {
            FTunedStingerCase Item;
            Item.Kind = ERicocheyStinger::StageClear;
            const int32 RiseRoot = PitchClassNearSemitone(ChordTriadPc[Chord][0], 0);
            int32 Rise[6];
            BuildTriadArpeggio(Chord, RiseRoot, Rise, 6);
            for (int32 Note = 0; Note < 6; ++Note)
            {
                Item.Tones.Add({ NoteHz(static_cast<float>(Rise[Note])), INDEX_NONE });
            }
            const int32 ImpactRoot = PitchClassNearSemitone(ChordTriadPc[Chord][0], 12);
            const int32 PicardyPc = ((ImpactRoot + 4) % 12 + 12) % 12;
            Item.Tones.Add({ NoteHz(static_cast<float>(ImpactRoot)), INDEX_NONE });
            Item.Tones.Add({ NoteHz(static_cast<float>(ImpactRoot + 4)), PicardyPc });
            Item.Tones.Add({ NoteHz(static_cast<float>(ImpactRoot + 7)), INDEX_NONE });
            Cases.Add(Item);
        }
        // GameOver : descente diatonique vers la fondamentale.
        {
            FTunedStingerCase Item;
            Item.Kind = ERicocheyStinger::GameOver;
            for (int32 Note = 0; Note < 4; ++Note)
            {
                Item.Tones.Add({ NoteHz(static_cast<float>(GameOverFallSemitones[Chord][Note])), INDEX_NONE });
            }
            Cases.Add(Item);
        }

        for (const FTunedStingerCase& Item : Cases)
        {
            const FRicocheyMusicBar Stinger =
                FRicocheySynthMusic::BuildStinger(Item.Kind, 0x7157A11Cu, true, Chord);
            const TArray<float> Mono = MonoFromBar(Stinger);
            for (const FExpectedTone& Tone : Item.Tones)
            {
                TestTrue(
                    FString::Printf(TEXT("Stinger %d chord %d note %.1f Hz belongs to the current scale"),
                        static_cast<int32>(Item.Kind), Chord, Tone.FrequencyHz),
                    CentsToScale(Tone.FrequencyHz, Tone.PicardyPc) < 2.0);
                TestTrue(
                    FString::Printf(TEXT("Stinger %d chord %d note %.1f Hz dominates its quarter-tone neighbours"),
                        static_cast<int32>(Item.Kind), Chord, Tone.FrequencyHz),
                    ToneDominatesNeighbours(Mono, Stinger.SampleRate, Tone.FrequencyHz, 2.0));
            }
        }
    }

    // Determinisme et dependance a l'accord : meme entree = meme PCM, accord
    // different = stinger different (sinon l'accordage est factice).
    const FRicocheyMusicBar ClickA = FRicocheySynthMusic::BuildStinger(ERicocheyStinger::UiClick, 0x600DF00Du, true, 0);
    const FRicocheyMusicBar ClickB = FRicocheySynthMusic::BuildStinger(ERicocheyStinger::UiClick, 0x600DF00Du, true, 0);
    const FRicocheyMusicBar ClickC = FRicocheySynthMusic::BuildStinger(ERicocheyStinger::UiClick, 0x600DF00Du, true, 2);
    TestTrue(TEXT("Tuned stingers stay deterministic"), SamePcm(ClickA.Pcm, ClickB.Pcm));
    TestFalse(TEXT("A different chord retunes the stinger"), SamePcm(ClickA.Pcm, ClickC.Pcm));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRicocheyStingerSequencerStateTest,
    "Ricochey.Audio.Stingers.SequencerState",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheyStingerSequencerStateTest::RunTest(const FString& Parameters)
{
    using namespace RicocheyStingerTestPrivate;
    // L'accord audible suit la derniere mesure construite moins l'avance de
    // file du pawn, et le stinger par defaut s'accorde dessus.
    FRicocheySynthMusic::BuildBar(0x52C07E1Fu, 6, 1, true);
    TestEqual(TEXT("Audible chord lags the built bar by the queue lead"),
        FRicocheySynthMusic::CurrentChord(),
        FRicocheySynthMusic::ChordForBar(6 - FRicocheySynthMusic::QueueLeadBars));

    FRicocheySynthMusic::BuildBar(0x52C07E1Fu, 7, 1, true);
    const FRicocheyMusicBar Default =
        FRicocheySynthMusic::BuildStinger(ERicocheyStinger::UiConfirm, 0x0BADB0B1u, true);
    const FRicocheyMusicBar Explicit =
        FRicocheySynthMusic::BuildStinger(ERicocheyStinger::UiConfirm, 0x0BADB0B1u, true,
            7 - FRicocheySynthMusic::QueueLeadBars);
    TestTrue(TEXT("Default stinger follows the audible sequencer chord"),
        SamePcm(Default.Pcm, Explicit.Pcm));

    // Avant que la file soit remplie, l'accord reste le premier (pas d'index
    // negatif) : mesure 1 construite -> mesure audible 0.
    FRicocheySynthMusic::BuildBar(0x52C07E1Fu, 1, 1, true);
    TestEqual(TEXT("Chord clamps to the first bar during warmup"),
        FRicocheySynthMusic::CurrentChord(), FRicocheySynthMusic::ChordForBar(0));

    // Les jingles d'impact suivent le meme etat par defaut.
    const FRicocheySurfacePreset& Steel = FRicocheySurfaceCatalog::Resolve(TEXT("riveted_steel"));
    const FRicocheyAcousticSpace Space = FRicocheyImpactAudio::ComputeAcousticSpace(
        Steel, FVector2D(360.0f, 480.0f), 6200.0f, 0.08f, true);
    const FRicocheyImpactWave DefaultWave = FRicocheyImpactAudio::BuildImpactWave(
        Steel, Space, ERicocheyImpactSound::Perfect, 0x12345678u, 0.8f, true);
    const FRicocheyImpactWave ExplicitWave = FRicocheyImpactAudio::BuildImpactWave(
        Steel, Space, ERicocheyImpactSound::Perfect, 0x12345678u, 0.8f, true,
        FRicocheySynthMusic::CurrentChord());
    TestTrue(TEXT("Default impact jingle follows the audible sequencer chord"),
        SamePcm(DefaultWave.Pcm, ExplicitWave.Pcm));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRicocheyStingerImpactJinglesTest,
    "Ricochey.Audio.Stingers.ImpactJingles",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheyStingerImpactJinglesTest::RunTest(const FString& Parameters)
{
    using namespace RicocheyStingerTestPrivate;
    // Les jingles tonals de RicocheyImpactAudio (arpeges et carillons) sont
    // accordes sur l'accord demande ; les balayages de Lose et les bruits
    // purs ne portent pas de note tenue et ne sont pas testes ici. Espace
    // ouvert (echo minimal) : le peigne de la reverb ne module pas la mesure.
    const FRicocheySurfacePreset& Steel = FRicocheySurfaceCatalog::Resolve(TEXT("riveted_steel"));
    const FRicocheyAcousticSpace Space = FRicocheyImpactAudio::ComputeAcousticSpace(
        Steel, FVector2D(360.0f, 480.0f), 1800.0f, 0.80f, true);

    struct FAnchorTone
    {
        ERicocheyChordTone Tone;
        float AnchorHz;
    };
    struct FJingleCase
    {
        ERicocheyImpactSound Sound;
        // Plancher du test de dominance : sous cette frequence la largeur de
        // raie de la voix (decroissance = duree/5) approche le quart de ton
        // et la mesure n'est plus discriminante. Les notes sous le plancher
        // restent couvertes par le test de cents et la difference de PCM.
        float MinDominanceHz;
        TArray<FAnchorTone> Tones;
    };
    TArray<FJingleCase> Cases;
    {
        FJingleCase Item;
        Item.Sound = ERicocheyImpactSound::Perfect;
        Item.MinDominanceHz = 420.0f;
        Item.Tones = {
            { ERicocheyChordTone::Fifth, 784.0f },
            { ERicocheyChordTone::Root, 1047.0f },
            { ERicocheyChordTone::Third, 1319.0f } };
        Cases.Add(Item);
    }
    {
        FJingleCase Item;
        Item.Sound = ERicocheyImpactSound::PowerUp;
        Item.MinDominanceHz = 420.0f;
        Item.Tones = {
            { ERicocheyChordTone::Root, 523.0f },
            { ERicocheyChordTone::Third, 659.0f },
            { ERicocheyChordTone::Fifth, 784.0f } };
        Cases.Add(Item);
    }
    {
        FJingleCase Item;
        Item.Sound = ERicocheyImpactSound::LevelUp;
        Item.MinDominanceHz = 420.0f;
        Item.Tones = {
            { ERicocheyChordTone::Root, 523.0f },
            { ERicocheyChordTone::Fifth, 784.0f },
            { ERicocheyChordTone::Root, 1047.0f } };
        Cases.Add(Item);
    }
    {
        FJingleCase Item;
        Item.Sound = ERicocheyImpactSound::Win;
        Item.MinDominanceHz = 420.0f;
        Item.Tones = {
            { ERicocheyChordTone::Fifth, 392.0f },
            { ERicocheyChordTone::Root, 523.0f },
            { ERicocheyChordTone::Third, 659.0f },
            { ERicocheyChordTone::Fifth, 784.0f },
            { ERicocheyChordTone::Root, 1047.0f } };
        Cases.Add(Item);
    }
    {
        // Voix plus longues (0,17 s) : raies plus fines, plancher plus bas.
        FJingleCase Item;
        Item.Sound = ERicocheyImpactSound::GameOver;
        Item.MinDominanceHz = 190.0f;
        Item.Tones = {
            { ERicocheyChordTone::Fifth, 330.0f },
            { ERicocheyChordTone::Ninth, 247.0f },
            { ERicocheyChordTone::Fifth, 165.0f },
            { ERicocheyChordTone::Root, 110.0f } };
        Cases.Add(Item);
    }
    {
        FJingleCase Item;
        Item.Sound = ERicocheyImpactSound::Cleared;
        Item.MinDominanceHz = 420.0f;
        Item.Tones = { { ERicocheyChordTone::Fifth, 620.0f } };
        Cases.Add(Item);
    }

    for (int32 Chord = 0; Chord < FRicocheySynthMusic::BarsPerProgression; ++Chord)
    {
        for (const FJingleCase& Item : Cases)
        {
            const FRicocheyImpactWave Wave = FRicocheyImpactAudio::BuildImpactWave(
                Steel, Space, Item.Sound, 0x12345678u, 0.8f, true, Chord);
            const TArray<float> Mono = MonoFromImpact(Wave);
            for (const FAnchorTone& Tone : Item.Tones)
            {
                const float Frequency = FRicocheySynthMusic::ChordToneHz(Chord, Tone.Tone, Tone.AnchorHz);
                TestTrue(
                    FString::Printf(TEXT("Jingle %d chord %d note %.1f Hz belongs to the scale"),
                        static_cast<int32>(Item.Sound), Chord, Frequency),
                    CentsToScale(Frequency, INDEX_NONE) < 2.0);
                if (Frequency >= Item.MinDominanceHz)
                {
                    TestTrue(
                        FString::Printf(TEXT("Jingle %d chord %d note %.1f Hz dominates its quarter-tone neighbours"),
                            static_cast<int32>(Item.Sound), Chord, Frequency),
                        ToneDominatesNeighbours(Mono, Wave.SampleRate, Frequency, 1.3));
                }
            }
        }
    }

    const FRicocheyImpactWave PerfectAm = FRicocheyImpactAudio::BuildImpactWave(
        Steel, Space, ERicocheyImpactSound::Perfect, 0x12345678u, 0.8f, true, 0);
    const FRicocheyImpactWave PerfectC = FRicocheyImpactAudio::BuildImpactWave(
        Steel, Space, ERicocheyImpactSound::Perfect, 0x12345678u, 0.8f, true, 2);
    TestFalse(TEXT("A different chord retunes the jingle"), SamePcm(PerfectAm.Pcm, PerfectC.Pcm));

    // Les bruits non musicaux restent identiques quel que soit l'accord.
    const FRicocheyImpactWave BonkAm = FRicocheyImpactAudio::BuildImpactWave(
        Steel, Space, ERicocheyImpactSound::WallX, 0x12345678u, 0.8f, true, 0);
    const FRicocheyImpactWave BonkC = FRicocheyImpactAudio::BuildImpactWave(
        Steel, Space, ERicocheyImpactSound::WallX, 0x12345678u, 0.8f, true, 2);
    TestTrue(TEXT("Non musical bonks ignore the chord"), SamePcm(BonkAm.Pcm, BonkC.Pcm));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRicocheyStingerUserVolumesTest,
    "Ricochey.Audio.Stingers.UserVolumes",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheyStingerUserVolumesTest::RunTest(const FString& Parameters)
{
    using namespace RicocheyStingerTestPrivate;
    const float SavedMusicVolume = FRicocheyUserSettings::MusicVolume;
    const float SavedSfxVolume = FRicocheyUserSettings::SfxVolume;

    // Musique : le multiplicateur agit au mixage final, donc lineairement.
    // Comparaison 0,5 contre 0,25 : aucun des deux ne peut toucher l'ecretage
    // de crete, le rapport RMS doit valoir exactement 2 (a l'arrondi pres).
    FRicocheyUserSettings::MusicVolume = 1.0f;
    const FRicocheyMusicBar BarFull = FRicocheySynthMusic::BuildBar(0xA5F00D11u, 5, 0, true);
    FRicocheyUserSettings::MusicVolume = 0.5f;
    const FRicocheyMusicBar BarHalf = FRicocheySynthMusic::BuildBar(0xA5F00D11u, 5, 0, true);
    FRicocheyUserSettings::MusicVolume = 0.25f;
    const FRicocheyMusicBar BarQuarter = FRicocheySynthMusic::BuildBar(0xA5F00D11u, 5, 0, true);
    const double HalfRms = RmsAmplitude(BarHalf.Pcm);
    const double QuarterRms = RmsAmplitude(BarQuarter.Pcm);
    TestTrue(TEXT("Music volume scales the final mix linearly"),
        QuarterRms > 0.0 && FMath::Abs(HalfRms / QuarterRms - 2.0) < 0.04);
    TestTrue(TEXT("Music volume 1.0 is the loudest"),
        RmsAmplitude(BarFull.Pcm) > HalfRms);

    // Les stingers rendus par le module musique suivent MusicVolume.
    FRicocheyUserSettings::MusicVolume = 0.5f;
    const FRicocheyMusicBar StingerHalf =
        FRicocheySynthMusic::BuildStinger(ERicocheyStinger::UiConfirm, 0x600DF00Du, true, 0);
    FRicocheyUserSettings::MusicVolume = 0.25f;
    const FRicocheyMusicBar StingerQuarter =
        FRicocheySynthMusic::BuildStinger(ERicocheyStinger::UiConfirm, 0x600DF00Du, true, 0);
    const double StingerRatio = RmsAmplitude(StingerHalf.Pcm) / FMath::Max(1e-9, RmsAmplitude(StingerQuarter.Pcm));
    TestTrue(TEXT("Music volume also scales stingers"), FMath::Abs(StingerRatio - 2.0) < 0.04);

    FRicocheyUserSettings::MusicVolume = 0.0f;
    const FRicocheyMusicBar BarMute = FRicocheySynthMusic::BuildBar(0xA5F00D11u, 5, 0, true);
    TestEqual(TEXT("Music volume zero silences the bar"), PeakAmplitude(BarMute.Pcm), 0);

    // SFX : meme regle au mastering de RicocheyImpactAudio (jamais d'ecretage
    // avant le clamp final : le limiteur tanh borne le pic sous 1,0).
    const FRicocheySurfacePreset& Steel = FRicocheySurfaceCatalog::Resolve(TEXT("riveted_steel"));
    const FRicocheyAcousticSpace Space = FRicocheyImpactAudio::ComputeAcousticSpace(
        Steel, FVector2D(360.0f, 480.0f), 6200.0f, 0.08f, true);
    FRicocheyUserSettings::SfxVolume = 1.0f;
    const FRicocheyImpactWave WaveFull = FRicocheyImpactAudio::BuildImpactWave(
        Steel, Space, ERicocheyImpactSound::Perfect, 0x12345678u, 0.8f, true, 0);
    FRicocheyUserSettings::SfxVolume = 0.25f;
    const FRicocheyImpactWave WaveQuarter = FRicocheyImpactAudio::BuildImpactWave(
        Steel, Space, ERicocheyImpactSound::Perfect, 0x12345678u, 0.8f, true, 0);
    const double SfxRatio = RmsAmplitude(WaveFull.Pcm) / FMath::Max(1e-9, RmsAmplitude(WaveQuarter.Pcm));
    TestTrue(TEXT("Sfx volume scales the final mix linearly"), FMath::Abs(SfxRatio - 4.0) < 0.08);

    FRicocheyUserSettings::SfxVolume = 0.0f;
    const FRicocheyImpactWave WaveMute = FRicocheyImpactAudio::BuildImpactWave(
        Steel, Space, ERicocheyImpactSound::Perfect, 0x12345678u, 0.8f, true, 0);
    TestEqual(TEXT("Sfx volume zero silences the impact"), PeakAmplitude(WaveMute.Pcm), 0);

    FRicocheyUserSettings::MusicVolume = SavedMusicVolume;
    FRicocheyUserSettings::SfxVolume = SavedSfxVolume;
    return true;
}

#endif
