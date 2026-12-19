#include "RicocheyImpactAudio.h"

#include "RicocheySynthMusic.h"
#include "RicocheyUserSettings.h"

#include <cmath>
#include <initializer_list>

namespace
{
enum class ERicocheyWaveform : uint8
{
    Sine,
    Square,
    Triangle,
    Saw,
    Noise,
};

struct FRicocheyOriginalVoice
{
    float FrequencyHz = 0.0f;
    float DurationSeconds = 0.1f;
    ERicocheyWaveform Waveform = ERicocheyWaveform::Sine;
    float Volume = 0.1f;
    float SweepHz = -1.0f;
    float StartSeconds = 0.0f;
    float DetuneCents = 0.0f;
};

void AddVoice(
    TArray<FRicocheyOriginalVoice>& Voices,
    const float FrequencyHz,
    const float DurationSeconds,
    const ERicocheyWaveform Waveform,
    const float Volume,
    const float SweepHz = -1.0f,
    const float StartSeconds = 0.0f,
    const float DetuneCents = 0.0f)
{
    FRicocheyOriginalVoice& Voice = Voices.AddDefaulted_GetRef();
    Voice.FrequencyHz = FrequencyHz;
    Voice.DurationSeconds = DurationSeconds;
    Voice.Waveform = Waveform;
    Voice.Volume = Volume;
    Voice.SweepHz = SweepHz;
    Voice.StartSeconds = StartSeconds;
    Voice.DetuneCents = DetuneCents;
}

void AddModalBounce(
    TArray<FRicocheyOriginalVoice>& Voices,
    const float BaseHz,
    const float Volume)
{
    // Recette Godot finale : clic dur + modes inharmoniques d'une plaque
    // d'acier. Les materiaux visuels ne changent plus ce caractere sonore.
    AddVoice(Voices, BaseHz * 13.0f, 0.0012f, ERicocheyWaveform::Sine, Volume * 0.50f, BaseHz * 8.0f);
    AddVoice(Voices, BaseHz, 0.34f, ERicocheyWaveform::Sine, Volume, -1.0f, 0.0f, 3.0f);
    AddVoice(Voices, BaseHz * 2.756f, 0.20f, ERicocheyWaveform::Sine, Volume * 0.52f);
    AddVoice(Voices, BaseHz * 5.404f, 0.11f, ERicocheyWaveform::Sine, Volume * 0.28f);
}

void AddArpeggio(
    TArray<FRicocheyOriginalVoice>& Voices,
    const std::initializer_list<float> Frequencies,
    const float StepSeconds,
    const ERicocheyWaveform Waveform,
    const float Volume)
{
    int32 Index = 0;
    for (const float Frequency : Frequencies)
    {
        AddVoice(
            Voices,
            Frequency,
            StepSeconds * 0.95f,
            Waveform,
            Volume,
            -1.0f,
            static_cast<float>(Index++) * StepSeconds);
    }
}

// Frequence accordee : degre de l'accord courant du sequenceur, place dans
// le registre (l'ancre) de la recette Godot d'origine. Reserve aux jingles
// clairement tonals ; les bruits et bonks modaux gardent leurs Hz d'origine.
float TunedHz(const int32 Chord, const ERicocheyChordTone Tone, const float AnchorHz)
{
    return FRicocheySynthMusic::ChordToneHz(Chord, Tone, AnchorHz);
}

void AddOriginalVoices(
    TArray<FRicocheyOriginalVoice>& Voices,
    const ERicocheyImpactSound Sound,
    const float Strength,
    const int32 Chord)
{
    const float Energy = FMath::Clamp(Strength, 0.35f, 1.0f);
    switch (Sound)
    {
    case ERicocheyImpactSound::WallX:
        AddModalBounce(Voices, 112.0f, 0.32f * Energy);
        break;
    case ERicocheyImpactSound::WallY:
        AddModalBounce(Voices, 98.0f, 0.32f * Energy);
        break;
    case ERicocheyImpactSound::FarWall:
        AddVoice(Voices, 165.0f, 0.22f, ERicocheyWaveform::Triangle, 0.50f * Energy);
        break;
    case ERicocheyImpactSound::Paddle:
    {
        // "Ting" modal acier original, volontairement independant du skin et
        // du stage : c'est la signature de la raquette Godot validee.
        constexpr float PaddleGain = 1.0f;
        AddVoice(Voices, 4200.0f, 0.0012f, ERicocheyWaveform::Sine, 0.30f * PaddleGain, 2600.0f);
        AddVoice(Voices, 0.0f, 0.006f, ERicocheyWaveform::Noise, 0.40f * PaddleGain);
        AddVoice(Voices, 210.0f, 1.30f, ERicocheyWaveform::Sine, 0.54f * PaddleGain, -1.0f, 0.0f, 3.0f);
        AddVoice(Voices, 579.0f, 0.70f, ERicocheyWaveform::Sine, 0.30f * PaddleGain, -1.0f, 0.001f, 4.0f);
        AddVoice(Voices, 1135.0f, 0.42f, ERicocheyWaveform::Sine, 0.19f * PaddleGain, -1.0f, 0.001f, 6.0f);
        AddVoice(Voices, 1876.0f, 0.24f, ERicocheyWaveform::Sine, 0.12f * PaddleGain, -1.0f, 0.002f, 5.0f);
        AddVoice(Voices, 2801.0f, 0.14f, ERicocheyWaveform::Sine, 0.07f * PaddleGain, -1.0f, 0.002f, 4.0f);
        break;
    }
    case ERicocheyImpactSound::Gate:
        AddModalBounce(Voices, 84.0f, 0.44f * Energy);
        break;
    case ERicocheyImpactSound::Obstacle:
        AddModalBounce(Voices, 124.0f, 0.42f * Energy);
        break;
    case ERicocheyImpactSound::Break:
        AddVoice(Voices, 0.0f, 0.05f, ERicocheyWaveform::Noise, 0.38f * Energy);
        AddVoice(Voices, 0.0f, 0.16f, ERicocheyWaveform::Noise, 0.50f * Energy);
        AddVoice(Voices, 90.0f, 0.18f, ERicocheyWaveform::Triangle, 0.35f * Energy);
        AddVoice(Voices, 1135.0f, 0.14f, ERicocheyWaveform::Sine, 0.24f * Energy, -1.0f, 0.01f, 5.0f);
        AddVoice(Voices, 1876.0f, 0.10f, ERicocheyWaveform::Sine, 0.18f * Energy, -1.0f, 0.02f, 6.0f);
        break;
    case ERicocheyImpactSound::GlassCrack:
        // Fissure de la vitre Shufflepuck : claquement sec puis craquements
        // granulaires et harmoniques cristallines inharmoniques tres hautes.
        AddVoice(Voices, 0.0f, 0.008f, ERicocheyWaveform::Noise, 0.62f * Energy);
        AddVoice(Voices, 0.0f, 0.020f, ERicocheyWaveform::Noise, 0.34f * Energy, -1.0f, 0.030f);
        AddVoice(Voices, 0.0f, 0.014f, ERicocheyWaveform::Noise, 0.24f * Energy, -1.0f, 0.075f);
        AddVoice(Voices, 0.0f, 0.010f, ERicocheyWaveform::Noise, 0.16f * Energy, -1.0f, 0.130f);
        AddVoice(Voices, 2870.0f, 0.22f, ERicocheyWaveform::Sine, 0.26f * Energy, -1.0f, 0.0f, 7.0f);
        AddVoice(Voices, 4310.0f, 0.15f, ERicocheyWaveform::Sine, 0.20f * Energy, -1.0f, 0.004f, 9.0f);
        AddVoice(Voices, 6180.0f, 0.10f, ERicocheyWaveform::Sine, 0.13f * Energy, -1.0f, 0.008f, 11.0f);
        break;
    case ERicocheyImpactSound::GlassShatter:
        // GROSSE vitre qui explose : impact massif, grondement, eboulement,
        // puis pluie de tintements cristallins qui retombe pendant une seconde.
        AddVoice(Voices, 0.0f, 0.045f, ERicocheyWaveform::Noise, 0.85f * Energy);
        AddVoice(Voices, 0.0f, 0.260f, ERicocheyWaveform::Noise, 0.55f * Energy, -1.0f, 0.015f);
        AddVoice(Voices, 70.0f, 0.38f, ERicocheyWaveform::Triangle, 0.42f * Energy);
        AddVoice(Voices, 0.0f, 0.420f, ERicocheyWaveform::Noise, 0.30f * Energy, -1.0f, 0.150f);
        AddVoice(Voices, 1980.0f, 0.16f, ERicocheyWaveform::Sine, 0.22f * Energy, -1.0f, 0.060f, 8.0f);
        AddVoice(Voices, 3120.0f, 0.14f, ERicocheyWaveform::Sine, 0.20f * Energy, -1.0f, 0.130f, 12.0f);
        AddVoice(Voices, 2410.0f, 0.13f, ERicocheyWaveform::Sine, 0.17f * Energy, -1.0f, 0.230f, 6.0f);
        AddVoice(Voices, 4530.0f, 0.11f, ERicocheyWaveform::Sine, 0.15f * Energy, -1.0f, 0.320f, 10.0f);
        AddVoice(Voices, 3670.0f, 0.10f, ERicocheyWaveform::Sine, 0.13f * Energy, -1.0f, 0.430f, 9.0f);
        AddVoice(Voices, 5820.0f, 0.09f, ERicocheyWaveform::Sine, 0.11f * Energy, -1.0f, 0.560f, 13.0f);
        AddVoice(Voices, 2960.0f, 0.09f, ERicocheyWaveform::Sine, 0.09f * Energy, -1.0f, 0.700f, 7.0f);
        AddVoice(Voices, 4210.0f, 0.08f, ERicocheyWaveform::Sine, 0.07f * Energy, -1.0f, 0.860f, 11.0f);
        break;
    case ERicocheyImpactSound::Electric:
        AddVoice(Voices, 0.0f, 0.12f, ERicocheyWaveform::Noise, 0.42f * Energy);
        AddVoice(Voices, 2400.0f, 0.10f, ERicocheyWaveform::Saw, 0.16f * Energy, 300.0f);
        AddVoice(Voices, 96.0f, 0.10f, ERicocheyWaveform::Square, 0.20f * Energy);
        break;
    case ERicocheyImpactSound::Cleared:
        // Carillon de porte accorde : quinte courante et son octave (les
        // parametres de sweep d'origine etaient negatifs, donc inertes).
        AddVoice(Voices, 0.0f, 0.12f, ERicocheyWaveform::Noise, 0.20f * Energy);
        AddVoice(Voices, TunedHz(Chord, ERicocheyChordTone::Fifth, 620.0f), 0.16f,
            ERicocheyWaveform::Sine, 0.16f * Energy);
        AddVoice(Voices, TunedHz(Chord, ERicocheyChordTone::Fifth, 620.0f) * 2.0f, 0.10f,
            ERicocheyWaveform::Sine, 0.08f * Energy, -1.0f, 0.02f);
        break;
    case ERicocheyImpactSound::Launch:
        AddVoice(Voices, 0.0f, 0.05f, ERicocheyWaveform::Noise, 0.22f * Energy);
        AddVoice(Voices, 140.0f, 0.09f, ERicocheyWaveform::Triangle, 0.40f * Energy, 60.0f);
        AddVoice(Voices, 579.0f, 0.16f, ERicocheyWaveform::Sine, 0.30f * Energy, -1.0f, 0.01f, 4.0f);
        AddVoice(Voices, 1135.0f, 0.10f, ERicocheyWaveform::Sine, 0.15f * Energy, -1.0f, 0.015f, 5.0f);
        break;
    case ERicocheyImpactSound::Perfect:
        // Arpege accorde quinte-fondamentale-tierce sur l'accord courant,
        // registre de l'arpege sol-do-mi d'origine.
        AddArpeggio(Voices, {
            TunedHz(Chord, ERicocheyChordTone::Fifth, 784.0f),
            TunedHz(Chord, ERicocheyChordTone::Root, 1047.0f),
            TunedHz(Chord, ERicocheyChordTone::Third, 1319.0f)},
            0.06f, ERicocheyWaveform::Sine, 0.42f * Energy);
        break;
    case ERicocheyImpactSound::PowerUp:
        // Triade montante de l'accord courant (do-mi-sol d'origine).
        AddArpeggio(Voices, {
            TunedHz(Chord, ERicocheyChordTone::Root, 523.0f),
            TunedHz(Chord, ERicocheyChordTone::Third, 659.0f),
            TunedHz(Chord, ERicocheyChordTone::Fifth, 784.0f)},
            0.07f, ERicocheyWaveform::Triangle, 0.40f * Energy);
        break;
    case ERicocheyImpactSound::LevelUp:
        // Fondamentale, quinte, octave de l'accord courant (do-sol-do).
        AddArpeggio(Voices, {
            TunedHz(Chord, ERicocheyChordTone::Root, 523.0f),
            TunedHz(Chord, ERicocheyChordTone::Fifth, 784.0f),
            TunedHz(Chord, ERicocheyChordTone::Root, 1047.0f)},
            0.08f, ERicocheyWaveform::Square, 0.40f * Energy);
        break;
    case ERicocheyImpactSound::Lose:
    {
        // Glissade de defaite accordee : fondamentale et quinte de l'accord
        // courant, la voix haute retombe sur la fondamentale grave.
        const float RootHz = TunedHz(Chord, ERicocheyChordTone::Root, 220.0f);
        AddVoice(Voices, 0.0f, 0.10f, ERicocheyWaveform::Noise, 0.26f * Energy);
        AddVoice(Voices, RootHz, 0.30f, ERicocheyWaveform::Triangle, 0.50f * Energy, RootHz * 0.318f);
        AddVoice(Voices, TunedHz(Chord, ERicocheyChordTone::Fifth, 330.0f), 0.22f,
            ERicocheyWaveform::Sine, 0.26f * Energy,
            TunedHz(Chord, ERicocheyChordTone::Root, 110.0f), 0.03f);
        break;
    }
    case ERicocheyImpactSound::GameOver:
        // Descente quinte-neuvieme-quinte-fondamentale de l'accord courant
        // (mi-si-mi-la d'origine sur Am), toujours diatonique.
        AddArpeggio(Voices, {
            TunedHz(Chord, ERicocheyChordTone::Fifth, 330.0f),
            TunedHz(Chord, ERicocheyChordTone::Ninth, 247.0f),
            TunedHz(Chord, ERicocheyChordTone::Fifth, 165.0f),
            TunedHz(Chord, ERicocheyChordTone::Root, 110.0f)},
            0.18f, ERicocheyWaveform::Saw, 0.42f * Energy);
        break;
    case ERicocheyImpactSound::Win:
        // Fanfare quinte-fondamentale-tierce-quinte-octave sur l'accord
        // courant (sol-do-mi-sol-do d'origine).
        AddArpeggio(Voices, {
            TunedHz(Chord, ERicocheyChordTone::Fifth, 392.0f),
            TunedHz(Chord, ERicocheyChordTone::Root, 523.0f),
            TunedHz(Chord, ERicocheyChordTone::Third, 659.0f),
            TunedHz(Chord, ERicocheyChordTone::Fifth, 784.0f),
            TunedHz(Chord, ERicocheyChordTone::Root, 1047.0f)},
            0.12f, ERicocheyWaveform::Square, 0.42f * Energy);
        break;
    }
}

float NextNoise(uint32& State)
{
    State = State == 0u ? 1u : State;
    State ^= State << 13;
    State ^= State >> 17;
    State ^= State << 5;
    return static_cast<float>(State & 0x00ffffffu) / 8388607.5f - 1.0f;
}

float OscillatorSample(
    const ERicocheyWaveform Waveform,
    const float Phase,
    float& NoiseLowPass,
    uint32& NoiseState)
{
    switch (Waveform)
    {
    case ERicocheyWaveform::Square:
        return Phase < 0.5f ? 1.0f : -1.0f;
    case ERicocheyWaveform::Triangle:
        return 4.0f * FMath::Abs(Phase - 0.5f) - 1.0f;
    case ERicocheyWaveform::Saw:
        return 2.0f * Phase - 1.0f;
    case ERicocheyWaveform::Noise:
        NoiseLowPass += 0.25f * (NextNoise(NoiseState) - NoiseLowPass);
        return NoiseLowPass;
    case ERicocheyWaveform::Sine:
    default:
        return FMath::Sin(2.0f * PI * Phase);
    }
}

void MixVoice(
    TArray<float>& Mix,
    const FRicocheyOriginalVoice& Voice,
    const int32 SampleRate,
    uint32 Seed)
{
    const int32 Start = FMath::Max(0, FMath::RoundToInt(Voice.StartSeconds * SampleRate));
    const int32 Count = FMath::Max(1, FMath::RoundToInt(Voice.DurationSeconds * SampleRate));
    const int32 Attack = FMath::Max(1, FMath::RoundToInt(0.005f * SampleRate));
    const float DetuneRatio = FMath::Pow(2.0f, Voice.DetuneCents / 1200.0f);
    const bool bTwin = Voice.DetuneCents > 0.0f && Voice.Waveform != ERicocheyWaveform::Noise;
    float Phase = 0.0f;
    float TwinPhase = 0.0f;
    float NoiseLowPass = 0.0f;

    for (int32 Index = 0; Index < Count && Start + Index < Mix.Num(); ++Index)
    {
        const float Envelope = (Index < Attack
            ? static_cast<float>(Index) / static_cast<float>(Attack)
            : FMath::Exp(-5.0f * static_cast<float>(Index - Attack)
                / static_cast<float>(FMath::Max(1, Count - Attack)))) * Voice.Volume;
        const float Progress = static_cast<float>(Index) / static_cast<float>(Count);
        float Frequency = Voice.FrequencyHz;
        if (Voice.SweepHz > 0.0f && Voice.FrequencyHz > 0.0f)
        {
            Frequency = Voice.FrequencyHz * FMath::Pow(Voice.SweepHz / Voice.FrequencyHz, Progress);
        }
        float Sample = OscillatorSample(Voice.Waveform, Phase, NoiseLowPass, Seed);
        Phase = FMath::Fmod(Phase + Frequency / static_cast<float>(SampleRate), 1.0f);
        if (bTwin)
        {
            Sample += OscillatorSample(Voice.Waveform, TwinPhase, NoiseLowPass, Seed);
            TwinPhase = FMath::Fmod(
                TwinPhase + Frequency * DetuneRatio / static_cast<float>(SampleRate), 1.0f);
        }
        Mix[Start + Index] += Sample * Envelope;
    }
}
}

FRicocheyAcousticSpace FRicocheyImpactAudio::ComputeAcousticSpace(
    const FRicocheySurfacePreset& Surface,
    const FVector2D& CorridorHalfSizeCm,
    const float ChamberDepthCm,
    const float OpenAreaRatio,
    const bool bHighQuality)
{
    constexpr float SpeedOfSoundMetresPerSecond = 343.0f;
    const float ShortestWallMetres = FMath::Max(
        0.8f,
        FMath::Min(CorridorHalfSizeCm.X, CorridorHalfSizeCm.Y) * 0.01f);
    const float DepthMetres = FMath::Clamp(ChamberDepthCm * 0.01f, 2.0f, 80.0f);
    const float Closure = 1.0f - FMath::Clamp(OpenAreaRatio, 0.0f, 0.92f);
    const float Reflection = FMath::Clamp(Surface.AcousticReflectivity, 0.0f, 1.0f);

    FRicocheyAcousticSpace Result;
    Result.EarlyDelaySeconds = FMath::Clamp(
        2.0f * ShortestWallMetres / SpeedOfSoundMetresPerSecond,
        0.008f,
        0.065f);
    Result.LateDelaySeconds = FMath::Clamp(
        2.0f * DepthMetres / SpeedOfSoundMetresPerSecond,
        0.035f,
        bHighQuality ? 0.26f : 0.17f);
    // La Godot de reference avait 10 % de reverb : l'acoustique reste
    // calculee par lieu, mais le son sec original demeure toujours dominant.
    Result.WetLevel = FMath::Clamp(
        0.035f + Reflection * Closure * (bHighQuality ? 0.14f : 0.09f),
        0.025f,
        bHighQuality ? 0.18f : 0.12f);
    Result.TailSeconds = FMath::Clamp(
        0.12f + Reflection * Closure * 0.34f + DepthMetres * 0.004f,
        0.14f,
        bHighQuality ? 0.68f : 0.46f);
    return Result;
}

FRicocheyImpactWave FRicocheyImpactAudio::BuildImpactWave(
    const FRicocheySurfacePreset& Surface,
    const FRicocheyAcousticSpace& Space,
    const ERicocheyImpactSound Sound,
    uint32 Seed,
    const float Strength,
    const bool bHighQuality,
    const int32 ChordOverride)
{
    // Surface est conservee dans l'API pour documenter l'acoustique appelee en
    // amont. Le timbre sec, lui, est volontairement celui de Godot partout.
    static_cast<void>(Surface);
    static_cast<void>(bHighQuality);

    // Accord courant du sequenceur (ou slot force par les tests) : seuls les
    // jingles clairement tonals s'en servent, les bruits restent bruts.
    const int32 Chord = ChordOverride == INDEX_NONE
        ? FRicocheySynthMusic::CurrentChord()
        : FRicocheySynthMusic::ChordForBar(ChordOverride);

    TArray<FRicocheyOriginalVoice> Voices;
    AddOriginalVoices(Voices, Sound, Strength, Chord);

    FRicocheyImpactWave Result;
    Result.SampleRate = 22050;
    float DryDuration = 0.14f;
    for (const FRicocheyOriginalVoice& Voice : Voices)
    {
        DryDuration = FMath::Max(DryDuration, Voice.StartSeconds + Voice.DurationSeconds);
    }
    const float Duration = FMath::Clamp(
        FMath::Max(DryDuration + Space.LateDelaySeconds, Space.TailSeconds),
        0.14f,
        1.50f);
    const int32 SampleCount = FMath::Max(64, FMath::CeilToInt(Duration * Result.SampleRate));
    TArray<float> Dry;
    Dry.SetNumZeroed(SampleCount);
    for (int32 VoiceIndex = 0; VoiceIndex < Voices.Num(); ++VoiceIndex)
    {
        MixVoice(Dry, Voices[VoiceIndex], Result.SampleRate,
            HashCombineFast(Seed, static_cast<uint32>(VoiceIndex + 1)));
    }

    // Limiteur doux et fondu de fin identiques dans l'esprit au renderer
    // AudioStreamWAV Godot (pas de saturation dure ni de pop de coupure).
    for (float& Sample : Dry)
    {
        Sample = static_cast<float>(std::tanh(Sample * 1.10f)) * 0.85f;
    }
    const int32 FadeSamples = FMath::Min(
        Dry.Num(), FMath::Max(1, FMath::RoundToInt(0.004f * Result.SampleRate)));
    for (int32 FadeIndex = 0; FadeIndex < FadeSamples; ++FadeIndex)
    {
        Dry[Dry.Num() - FadeSamples + FadeIndex] *=
            1.0f - static_cast<float>(FadeIndex) / static_cast<float>(FadeSamples);
    }

    const int32 DelayA = FMath::Max(1, FMath::RoundToInt(Space.EarlyDelaySeconds * Result.SampleRate));
    const int32 DelayB = FMath::Max(DelayA + 1, FMath::RoundToInt(Space.LateDelaySeconds * Result.SampleRate));
    const int32 DelayC = DelayA + DelayB;
    // Volume SFX utilisateur : multiplicateur unique au point de mixage
    // final, jamais recette par recette.
    const float UserVolume = FMath::Clamp(FRicocheyUserSettings::SfxVolume, 0.0f, 1.0f);
    Result.Pcm.SetNumUninitialized(SampleCount);
    for (int32 Index = 0; Index < SampleCount; ++Index)
    {
        float Sample = Dry[Index];
        if (Index >= DelayA)
        {
            Sample += Dry[Index - DelayA] * Space.WetLevel * 0.62f;
        }
        if (Index >= DelayB)
        {
            Sample += Dry[Index - DelayB] * Space.WetLevel * 0.36f;
        }
        if (Index >= DelayC)
        {
            Sample += Dry[Index - DelayC] * Space.WetLevel * 0.18f;
        }
        // CORRECTIF 18/07 (David : « le son crepite / sature au bout d'un
        // moment »). On ECRETAIT EN DUR ici : un impact fort auquel s'ajoutent
        // ses trois echos depasse facilement 1.0, et le Clamp coupait la crete
        // net — de la distorsion franche, donc le crepitement, a la SOURCE.
        // Limiteur doux : transparent sous le seuil, puis approche 1.0 en
        // exponentielle sans jamais couper. Le timbre est preserve (les tests
        // audio comparent des relations entre matieres, pas un CRC fige).
        const float Pre = Sample * 0.60f * UserVolume;
        const float Magnitude = FMath::Abs(Pre);
        constexpr float Knee = 0.72f;
        float Mastered = Pre;
        if (Magnitude > Knee)
        {
            constexpr float Headroom = 1.0f - Knee;
            const float Over = Magnitude - Knee;
            const float Shaped = Knee + Headroom * (1.0f - FMath::Exp(-Over / Headroom));
            Mastered = (Pre < 0.0f ? -Shaped : Shaped);
        }
        Result.Pcm[Index] = static_cast<int16>(FMath::RoundToInt(
            FMath::Clamp(Mastered, -1.0f, 1.0f) * 32767.0f));
    }
    return Result;
}
