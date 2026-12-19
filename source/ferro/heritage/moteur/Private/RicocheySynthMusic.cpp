#include "RicocheySynthMusic.h"

#include "RicocheyUserSettings.h"

namespace RicocheySynthMusicPrivate
{

constexpr int32 ChordCount = FRicocheySynthMusic::BarsPerProgression;

// Progression Am - F - C - G, demi-tons relatifs au La 110 Hz.
// Fondamentales infra du sub : A1 55 Hz, F1 43,65 Hz, C2 65,41 Hz, G1 49 Hz.
constexpr int32 SubRootSemitones[ChordCount] = { -12, -16, -9, -14 };

// Nappe sombre : voix 0-1 strictement mono (bas du spectre), voix 2-3
// desaccordees gauche/droite (largeur, toutes >= 261,6 Hz).
constexpr int32 PadChordSemitones[ChordCount][4] =
{
    { 12, 15, 19, 24 },
    {  8, 12, 15, 20 },
    { 15, 19, 22, 27 },
    { 10, 14, 17, 22 },
};

// Triades diatoniques de la progression (pitch classes depuis La) : memes
// accords que la nappe, base de l'accordage des stingers et des jingles.
constexpr int32 ChordTriadPc[ChordCount][3] =
{
    {  0,  3,  7 },   // Am : la do mi
    {  8,  0,  3 },   // F  : fa la do
    {  3,  7, 10 },   // C  : do mi sol
    { 10,  2,  5 },   // G  : sol si re
};

// Descente de game over par accord : quinte vers fondamentale, entierement
// diatonique, meme registre que la descente d'origine (mi re do la sur Am).
constexpr int32 GameOverFallSemitones[ChordCount][4] =
{
    {  7,  5,  3,  0 },   // Am : mi re do la
    {  3,  0, -2, -4 },   // F  : do la sol fa
    { 10,  8,  7,  3 },   // C  : sol fa mi do
    {  5,  3,  0, -2 },   // G  : re do la sol
};

// Double stab du jalon de combo : triade courante puis triade une quarte
// au-dessus ramenee diatonique (Am -> Dm, geste d'origine ; F -> Am car le
// Si bemol n'existe pas dans la gamme ; C -> F ; G -> C).
constexpr int32 ComboStabLowSemitones[ChordCount][3] =
{
    { 12, 15, 19 },
    {  8, 12, 15 },
    { 15, 19, 22 },
    { 10, 14, 17 },
};
constexpr int32 ComboStabHighSemitones[ChordCount][3] =
{
    { 17, 20, 24 },
    { 12, 15, 19 },
    { 20, 24, 27 },
    { 15, 19, 22 },
};

// Derniere mesure rendue par BuildBar : etat du sequenceur que consultent
// stingers et jingles pour connaitre l'accord audible. Ecrit et lu sur le
// thread de jeu uniquement (UpdateMusic et PlayStinger du pawn).
int32 GLastBuiltBarIndex = 0;

uint32 NextRandom(uint32& State)
{
    State ^= State << 13;
    State ^= State >> 17;
    State ^= State << 5;
    return State;
}

float RandomBipolar(uint32& State)
{
    return static_cast<float>(NextRandom(State) & 0x00ffffffu) / 8388607.5f - 1.0f;
}

uint32 MakeStream(const uint32 Seed, const uint32 Salt)
{
    uint32 State = ((Seed * 0x9E3779B9u) ^ (Salt * 0x85EBCA6Bu)) | 0x1u;
    NextRandom(State);
    NextRandom(State);
    NextRandom(State);
    return State;
}

float NoteHz(const float SemitonesFromA110)
{
    return 110.0f * FMath::Pow(2.0f, SemitonesFromA110 / 12.0f);
}

// Occurrence d'une pitch class la plus proche d'une ancre en demi-tons
// (depuis La 110) : preserve le registre des recettes d'origine.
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

// Arpege ascendant de la triade de l'accord : chaque note est la plus petite
// occurrence de sa pitch class strictement au-dessus de la precedente.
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

float SoftClip(const float Sample)
{
    return Sample / (1.0f + FMath::Abs(Sample));
}

// Phase initiale calee sur le temps absolu pour enchainer les mesures.
float StartPhase(const float FrequencyHz, const double BarStartSeconds)
{
    const double Cycles = static_cast<double>(FrequencyHz) * BarStartSeconds;
    return static_cast<float>(Cycles - FMath::FloorToDouble(Cycles));
}

float OnePoleCoefficient(const float CutoffHz, const int32 SampleRate)
{
    return 1.0f - FMath::Exp(-2.0f * PI * CutoffHz / static_cast<float>(SampleRate));
}

// Correction polyBLEP a deux branches autour des discontinuites (anti-aliasing
// des saw/square du wobble ; le sub sinus n'en a pas besoin).
float PolyBlep(const float Phase, const float Step)
{
    if (Phase < Step)
    {
        const float X = Phase / Step;
        return X + X - X * X - 1.0f;
    }
    if (Phase > 1.0f - Step)
    {
        const float X = (Phase - 1.0f) / Step;
        return X * X + X + X + 1.0f;
    }
    return 0.0f;
}

// Somme mid/side : le soft-clip s'applique au canal central seulement, le side
// reste lineaire. Un clip par canal creerait des produits d'intermodulation
// basse frequence differents a gauche et a droite ; ici le bas du spectre reste
// rigoureusement mono. Fades de bord reserves au tout premier demarrage et aux
// stingers : la continuite entre mesures vient des phases au temps absolu.
void FinalizeInterleaved(
    const TArray<float>& Left,
    const TArray<float>& Right,
    FRicocheyMusicBar& Out,
    const bool bFadeIn,
    const bool bFadeOut)
{
    const int32 FrameCount = Left.Num();
    const int32 FadeSamples = FMath::Clamp(FrameCount / 8, 1, 256);
    constexpr float OutputScale = 0.85f * 32767.0f;
    constexpr int32 PeakLimit = 27851;
    // Volume musique utilisateur : multiplicateur unique au point de mixage
    // final (jamais recette par recette) ; les stingers du module le suivent.
    const float UserVolume = FMath::Clamp(FRicocheyUserSettings::MusicVolume, 0.0f, 1.0f);
    Out.Pcm.SetNumUninitialized(FrameCount * 2);
    for (int32 Index = 0; Index < FrameCount; ++Index)
    {
        float Edge = 1.0f;
        if (bFadeIn && Index < FadeSamples)
        {
            Edge = static_cast<float>(Index) / static_cast<float>(FadeSamples);
        }
        const int32 FromEnd = FrameCount - 1 - Index;
        if (bFadeOut && FromEnd < FadeSamples)
        {
            Edge = FMath::Min(Edge, static_cast<float>(FromEnd) / static_cast<float>(FadeSamples));
        }
        const float Mid = 0.5f * (Left[Index] + Right[Index]);
        const float Side = 0.5f * (Left[Index] - Right[Index]);
        const float Center = SoftClip(Mid);
        const float OutLeft = (Center + Side) * Edge * UserVolume * OutputScale;
        const float OutRight = (Center - Side) * Edge * UserVolume * OutputScale;
        Out.Pcm[Index * 2] = static_cast<int16>(FMath::Clamp(FMath::RoundToInt(OutLeft), -PeakLimit, PeakLimit));
        Out.Pcm[Index * 2 + 1] = static_cast<int16>(FMath::Clamp(FMath::RoundToInt(OutRight), -PeakLimit, PeakLimit));
    }
}

// Sidechain : pompe declenchee par chaque kick, appliquee au sub et au wobble
// avant le softclip final. Attaque quasi instantanee (~2 ms, evite le clic sur
// le sub continu), plancher 0,40 (-8 dB), remontee douce en ~90 ms.
void ApplyDuck(TArray<float>& Duck, const int32 SampleRate, const int32 StartSample)
{
    if (StartSample < 0 || StartSample >= Duck.Num())
    {
        return;
    }
    constexpr float Floor = 0.40f;
    const int32 AttackLength = FMath::Max(1, FMath::RoundToInt(0.002f * SampleRate));
    const int32 ReleaseLength = FMath::Max(1, FMath::RoundToInt(0.090f * SampleRate));
    for (int32 Index = 0; Index < AttackLength; ++Index)
    {
        const int32 Target = StartSample + Index;
        if (Target >= Duck.Num())
        {
            return;
        }
        const float T01 = static_cast<float>(Index) / static_cast<float>(AttackLength);
        Duck[Target] = FMath::Min(Duck[Target], 1.0f + (Floor - 1.0f) * T01);
    }
    for (int32 Index = 0; Index < ReleaseLength; ++Index)
    {
        const int32 Target = StartSample + AttackLength + Index;
        if (Target >= Duck.Num())
        {
            return;
        }
        const float T01 = static_cast<float>(Index) / static_cast<float>(ReleaseLength);
        const float Smooth = T01 * T01 * (3.0f - 2.0f * T01);
        Duck[Target] = FMath::Min(Duck[Target], Floor + (1.0f - Floor) * Smooth);
    }
}

// Integrale analytique (en cycles) de la trajectoire de frequence du sub depuis
// t = 0 jusqu'au debut de la mesure BarIndex. Convention : dans la mesure N le
// sub part de la fondamentale de la mesure N-1 et glisse exponentiellement
// (tau donne) vers celle de N ; exp(-BarSeconds/tau) est numeriquement nul,
// chaque mesure contribue donc F_N * T + (F_{N-1} - F_N) * tau, et la somme des
// termes de glide se telescope. Resultat : phase continue entre mesures sans
// aucun etat persistant.
double SubStartPhaseCycles(const int32 BarIndex, const double BarSeconds, const double GlideTau)
{
    double RootHz[ChordCount];
    double AllRoots = 0.0;
    for (int32 Chord = 0; Chord < ChordCount; ++Chord)
    {
        RootHz[Chord] = static_cast<double>(NoteHz(static_cast<float>(SubRootSemitones[Chord])));
        AllRoots += RootHz[Chord];
    }
    const int32 BarCount = FMath::Max(0, BarIndex);
    const int32 FullCycles = BarCount / ChordCount;
    const int32 Remainder = BarCount % ChordCount;
    double Cycles = static_cast<double>(FullCycles) * BarSeconds * AllRoots;
    for (int32 Bar = 0; Bar < Remainder; ++Bar)
    {
        Cycles += BarSeconds * RootHz[Bar];
    }
    const int32 PrevChord = (((BarCount - 1) % ChordCount) + ChordCount) % ChordCount;
    Cycles += GlideTau * (RootHz[ChordCount - 1] - RootHz[PrevChord]);
    return Cycles - FMath::FloorToDouble(Cycles);
}

// Sub-bass strictement mono : sinus a la fondamentale + 2e harmonique dose
// (equivalent d'une saturation asymetrique douce, rend le sub audible sur
// petites enceintes sans perdre le fondamental, sans offset DC), puis drive
// tanh doux. Glide exponentiel tau 5 ms (transition percue ~15 ms) au
// changement d'accord, phase par integrale analytique : continue entre mesures.
void AddSubBass(
    TArray<float>& Left,
    TArray<float>& Right,
    const int32 SampleRate,
    const int32 BarIndex,
    const TArray<float>& Duck,
    const float Gain)
{
    const int32 FrameCount = Left.Num();
    const double BarSeconds = static_cast<double>(FrameCount) / static_cast<double>(SampleRate);
    constexpr double GlideTau = 0.005;
    const int32 Chord = ((BarIndex % ChordCount) + ChordCount) % ChordCount;
    const int32 PrevChord = (((BarIndex - 1) % ChordCount) + ChordCount) % ChordCount;
    const float TargetHz = NoteHz(static_cast<float>(SubRootSemitones[Chord]));
    const float PreviousHz = NoteHz(static_cast<float>(SubRootSemitones[PrevChord]));
    const float Phase0 = static_cast<float>(SubStartPhaseCycles(BarIndex, BarSeconds, GlideTau));
    const float GlideDecay = FMath::Exp(-1.0f / static_cast<float>(GlideTau * SampleRate));
    const float GlideSpan = (PreviousHz - TargetHz) * static_cast<float>(GlideTau);
    float GlideState = 1.0f;
    for (int32 Index = 0; Index < FrameCount; ++Index)
    {
        const float Time = static_cast<float>(Index) / static_cast<float>(SampleRate);
        GlideState *= GlideDecay;
        const float Cycles = TargetHz * Time + GlideSpan * (1.0f - GlideState);
        const float Phase = FMath::Frac(Phase0 + Cycles);
        const float Tone = FMath::Sin(2.0f * PI * Phase) + 0.20f * FMath::Sin(4.0f * PI * Phase);
        const float Sample = Gain * Duck[Index] * SoftClip(Tone * 1.4f);
        Left[Index] += Sample;
        Right[Index] += Sample;
    }
}

// Wobble dubstep : saw + square polyBLEP desaccordes une octave au-dessus du
// sub, lowpass un-pole dont le cutoff est module par un LFO 120 -> 1600 Hz
// (balayage exponentiel). Le taux du LFO est tire au xorshift par temps parmi
// {1/4, 1/8, 1/16, 1/3} de temps ; la phase du LFO est musicale (fraction du
// temps, cycles entiers par temps) donc la subdivision 1/3 ne derive pas et le
// filtre se referme a chaque frontiere de temps. Corps strictement mono ; la
// largeur vient d'une couche passe-haut 3 poles ~1 kHz retardee (Haas leger).
void AddWobble(
    TArray<float>& Left,
    TArray<float>& Right,
    TArray<float>& Scratch,
    const int32 SampleRate,
    const int32 Chord,
    uint32 Stream,
    const double BarStartSeconds,
    const TArray<float>& Duck,
    const float Gain)
{
    const int32 FrameCount = Left.Num();
    const float SamplesPerBeat =
        static_cast<float>(FrameCount) / static_cast<float>(FRicocheySynthMusic::BeatsPerBar);

    // Cycles entiers de LFO par temps : {1/4, 1/8, 1/16, 1/3} de temps.
    constexpr float LfoCyclesPerBeat[4] = { 4.0f, 8.0f, 16.0f, 3.0f };
    float CyclesPerBeat[FRicocheySynthMusic::BeatsPerBar];
    for (int32 Beat = 0; Beat < FRicocheySynthMusic::BeatsPerBar; ++Beat)
    {
        CyclesPerBeat[Beat] = LfoCyclesPerBeat[NextRandom(Stream) & 3u];
    }

    const float BaseHz = NoteHz(static_cast<float>(SubRootSemitones[Chord] + 12));
    const float SawStep = BaseHz * 1.006f / static_cast<float>(SampleRate);
    const float SquareStep = BaseHz * 0.994f / static_cast<float>(SampleRate);
    float SawPhase = StartPhase(BaseHz * 1.006f, BarStartSeconds);
    float SquarePhase = StartPhase(BaseHz * 0.994f, BarStartSeconds);

    constexpr float LogSweep = 2.5903f; // ln(1600 / 120)
    const float InvAttack = 1.0f / FMath::Max(1.0f, 0.008f * SampleRate);
    const float InvRelease = 1.0f / FMath::Max(1.0f, 0.010f * SampleRate);
    float Filter = 0.0f;
    for (int32 Index = 0; Index < FrameCount; ++Index)
    {
        const int32 Beat = FMath::Min(FRicocheySynthMusic::BeatsPerBar - 1,
            (Index * FRicocheySynthMusic::BeatsPerBar) / FrameCount);
        const float BeatPos = FMath::Max(
            0.0f, (static_cast<float>(Index) - Beat * SamplesPerBeat) / SamplesPerBeat);
        const float Lfo01 = 0.5f - 0.5f * FMath::Cos(2.0f * PI * CyclesPerBeat[Beat] * BeatPos);
        const float CutoffHz = 120.0f * FMath::Exp(LogSweep * Lfo01);
        const float Coefficient = OnePoleCoefficient(CutoffHz, SampleRate);

        SawPhase = FMath::Frac(SawPhase + SawStep);
        SquarePhase = FMath::Frac(SquarePhase + SquareStep);
        const float Saw = SawPhase * 2.0f - 1.0f - PolyBlep(SawPhase, SawStep);
        const float Square = (SquarePhase < 0.5f ? 1.0f : -1.0f)
            + PolyBlep(SquarePhase, SquareStep)
            - PolyBlep(FMath::Frac(SquarePhase + 0.5f), SquareStep);
        const float Raw = SoftClip((Saw + 0.7f * Square) * 1.2f);
        Filter += Coefficient * (Raw - Filter);

        // Rampe anti-clic aux bords de mesure (le LFO y est deja referme).
        const float Edge = FMath::Min(1.0f, Index * InvAttack)
            * FMath::Min(1.0f, (FrameCount - 1 - Index) * InvRelease);
        const float Body = Gain * Duck[Index] * Filter * Edge;
        Left[Index] += Body;
        Right[Index] += Body;
        Scratch[Index] = Body;
    }

    // Couche de largeur : passe-haut 3 poles a 1 kHz, en place dans Scratch,
    // pour que rien de stereo ne subsiste sous ~120 Hz.
    const float HighpassCoefficient = OnePoleCoefficient(1000.0f, SampleRate);
    float Lp1 = 0.0f;
    float Lp2 = 0.0f;
    float Lp3 = 0.0f;
    for (int32 Index = 0; Index < FrameCount; ++Index)
    {
        const float Input = Scratch[Index];
        Lp1 += HighpassCoefficient * (Input - Lp1);
        const float High1 = Input - Lp1;
        Lp2 += HighpassCoefficient * (High1 - Lp2);
        const float High2 = High1 - Lp2;
        Lp3 += HighpassCoefficient * (High2 - Lp3);
        Scratch[Index] = High2 - Lp3;
    }
    const int32 HaasDelay = FMath::Max(1, SampleRate / 400);
    for (int32 Index = 0; Index < FrameCount; ++Index)
    {
        Left[Index] += Scratch[Index] * 0.4f;
        if (Index >= HaasDelay)
        {
            Right[Index] += Scratch[Index - HaasDelay] * 0.4f;
        }
    }
}

// Nappe sombre : 4 saws lowpassees bas, passe-haut leger a 150 Hz (le sub garde
// le bas pour lui). Voix 0-1 mono, voix 2-3 desaccordees gauche/droite. Rampe
// d'attaque/relache par mesure : la nappe se re-articule a chaque accord.
void AddPad(
    TArray<float>& Left,
    TArray<float>& Right,
    const int32 SampleRate,
    const int32 Chord,
    const int32 Level,
    const double BarStartSeconds)
{
    const int32 FrameCount = Left.Num();
    const float CutoffHz = Level == 0 ? 420.0f : 330.0f;
    constexpr float PadGains[4] = { 0.20f, 0.12f, 0.10f, 0.08f };
    const float Gain = PadGains[Level];
    const float Coefficient = OnePoleCoefficient(CutoffHz, SampleRate);
    const float HighpassCoefficient = OnePoleCoefficient(150.0f, SampleRate);
    constexpr float DetuneLeft[4] = { 1.0f, 1.0f, 1.0041f, 0.9957f };
    constexpr float DetuneRight[4] = { 1.0f, 1.0f, 0.9959f, 1.0043f };

    float StepLeft[4];
    float StepRight[4];
    float PhaseLeft[4];
    float PhaseRight[4];
    for (int32 Voice = 0; Voice < 4; ++Voice)
    {
        const float Frequency = NoteHz(static_cast<float>(PadChordSemitones[Chord][Voice]));
        StepLeft[Voice] = Frequency * DetuneLeft[Voice] / static_cast<float>(SampleRate);
        StepRight[Voice] = Frequency * DetuneRight[Voice] / static_cast<float>(SampleRate);
        PhaseLeft[Voice] = StartPhase(Frequency * DetuneLeft[Voice], BarStartSeconds);
        PhaseRight[Voice] = StartPhase(Frequency * DetuneRight[Voice], BarStartSeconds);
    }

    const float InvAttack = 1.0f / FMath::Max(1.0f, 0.020f * SampleRate);
    const float InvRelease = 1.0f / FMath::Max(1.0f, 0.015f * SampleRate);
    float FilterLeft = 0.0f;
    float FilterRight = 0.0f;
    float HighpassLeft = 0.0f;
    float HighpassRight = 0.0f;
    for (int32 Index = 0; Index < FrameCount; ++Index)
    {
        const float Time = static_cast<float>(Index) / static_cast<float>(SampleRate);
        const float Edge = FMath::Min(1.0f, Index * InvAttack)
            * FMath::Min(1.0f, (FrameCount - 1 - Index) * InvRelease);
        const float Envelope = Edge * (0.55f + 0.45f * FMath::Min(1.0f, Time / 0.30f));
        float SumLeft = 0.0f;
        float SumRight = 0.0f;
        for (int32 Voice = 0; Voice < 4; ++Voice)
        {
            PhaseLeft[Voice] = FMath::Frac(PhaseLeft[Voice] + StepLeft[Voice]);
            PhaseRight[Voice] = FMath::Frac(PhaseRight[Voice] + StepRight[Voice]);
            SumLeft += PhaseLeft[Voice] * 2.0f - 1.0f;
            SumRight += PhaseRight[Voice] * 2.0f - 1.0f;
        }
        FilterLeft += Coefficient * (SumLeft * 0.25f - FilterLeft);
        FilterRight += Coefficient * (SumRight * 0.25f - FilterRight);
        HighpassLeft += HighpassCoefficient * (FilterLeft - HighpassLeft);
        HighpassRight += HighpassCoefficient * (FilterRight - HighpassRight);
        Left[Index] += Gain * Envelope * (FilterLeft - HighpassLeft);
        Right[Index] += Gain * Envelope * (FilterRight - HighpassRight);
    }
}

// Kick techno : sinus a chute de pitch 150 -> 45 Hz, decroissance courte,
// queue effilee (pas de marche en fin de fenetre), strictement mono.
void AddKick(
    TArray<float>& Left,
    TArray<float>& Right,
    const int32 StartSample,
    const int32 SampleRate,
    const float Gain)
{
    constexpr float LengthSeconds = 0.18f;
    const int32 Length = FMath::Min(
        Left.Num() - StartSample, FMath::CeilToInt(LengthSeconds * SampleRate));
    if (StartSample < 0 || Length <= 0)
    {
        return;
    }
    float Phase = 0.0f;
    for (int32 Index = 0; Index < Length; ++Index)
    {
        const float Time = static_cast<float>(Index) / static_cast<float>(SampleRate);
        // Chute exponentielle 150 -> 45 Hz.
        const float Frequency = 45.0f + 105.0f * FMath::Exp(-Time * 30.0f);
        Phase = FMath::Frac(Phase + Frequency / static_cast<float>(SampleRate));
        const float Envelope = FMath::Min(1.0f, Time / 0.0015f)
            * FMath::Exp(-Time / 0.055f)
            * FMath::Clamp((LengthSeconds - Time) / 0.012f, 0.0f, 1.0f);
        const float Sample = Gain * Envelope * FMath::Sin(2.0f * PI * Phase);
        Left[StartSample + Index] += Sample;
        Right[StartSample + Index] += Sample;
    }
}

void AddHat(
    TArray<float>& Left,
    TArray<float>& Right,
    const int32 StartSample,
    const int32 SampleRate,
    const float Gain,
    uint32& NoiseState)
{
    const int32 Length = FMath::Min(Left.Num() - StartSample, FMath::CeilToInt(0.035f * SampleRate));
    if (StartSample < 0 || Length <= 0)
    {
        return;
    }
    float Previous = 0.0f;
    for (int32 Index = 0; Index < Length; ++Index)
    {
        const float Time = static_cast<float>(Index) / static_cast<float>(SampleRate);
        const float Noise = RandomBipolar(NoiseState);
        const float Bright = Noise - Previous;
        Previous = Noise;
        // Micro-rampe de 2 echantillons : garde l'attaque du tick mais evite
        // une marche brute quand le hat tombe pile sur un bord de mesure.
        const float Envelope = FMath::Exp(-Time / 0.009f) * FMath::Min(1.0f, Index * 0.5f);
        const float Sample = Gain * Envelope * Bright;
        Left[StartSample + Index] += Sample * 0.8f;
        Right[StartSample + Index] += Sample;
    }
}

// Snare/clap : bruit differencie + tonale 190 Hz, queue effilee, mono.
void AddSnare(
    TArray<float>& Left,
    TArray<float>& Right,
    const int32 StartSample,
    const int32 SampleRate,
    const float Gain,
    uint32& NoiseState)
{
    constexpr float LengthSeconds = 0.20f;
    const int32 Length = FMath::Min(
        Left.Num() - StartSample, FMath::CeilToInt(LengthSeconds * SampleRate));
    if (StartSample < 0 || Length <= 0)
    {
        return;
    }
    float Previous = 0.0f;
    for (int32 Index = 0; Index < Length; ++Index)
    {
        const float Time = static_cast<float>(Index) / static_cast<float>(SampleRate);
        const float Noise = RandomBipolar(NoiseState);
        const float Bright = Noise - Previous * 0.5f;
        Previous = Noise;
        const float NoiseEnvelope = FMath::Exp(-Time / 0.055f);
        const float ToneEnvelope = FMath::Exp(-Time / 0.040f);
        const float Taper = FMath::Clamp((LengthSeconds - Time) / 0.012f, 0.0f, 1.0f);
        const float Sample = Gain * Taper * (
            Bright * 0.75f * NoiseEnvelope
            + FMath::Sin(2.0f * PI * 190.0f * Time) * 0.65f * ToneEnvelope);
        Left[StartSample + Index] += Sample;
        Right[StartSample + Index] += Sample;
    }
}

// Stab sombre : petit accord grave filtre (voix 0-2 de la nappe), percussif,
// strictement mono, place seede sur des contretemps.
void AddStab(
    TArray<float>& Left,
    TArray<float>& Right,
    const int32 StartSample,
    const int32 SampleRate,
    const int32 Chord,
    const float Gain)
{
    constexpr float LengthSeconds = 0.16f;
    const int32 Length = FMath::Min(
        Left.Num() - StartSample, FMath::CeilToInt(LengthSeconds * SampleRate));
    if (StartSample < 0 || Length <= 0)
    {
        return;
    }
    float Steps[3];
    float Phases[3] = { 0.13f, 0.47f, 0.71f };
    for (int32 Voice = 0; Voice < 3; ++Voice)
    {
        Steps[Voice] =
            NoteHz(static_cast<float>(PadChordSemitones[Chord][Voice])) / static_cast<float>(SampleRate);
    }
    const float Coefficient = OnePoleCoefficient(800.0f, SampleRate);
    float Filter = 0.0f;
    for (int32 Index = 0; Index < Length; ++Index)
    {
        const float Time = static_cast<float>(Index) / static_cast<float>(SampleRate);
        float Sum = 0.0f;
        for (int32 Voice = 0; Voice < 3; ++Voice)
        {
            Phases[Voice] = FMath::Frac(Phases[Voice] + Steps[Voice]);
            Sum += Phases[Voice] * 2.0f - 1.0f;
        }
        const float Envelope = FMath::Min(1.0f, Time / 0.003f)
            * FMath::Exp(-Time / 0.050f)
            * FMath::Clamp((LengthSeconds - Time) / 0.010f, 0.0f, 1.0f);
        Filter += Coefficient * (Sum * 0.33f * Envelope - Filter);
        const float Sample = Gain * Filter;
        Left[StartSample + Index] += Sample;
        Right[StartSample + Index] += Sample;
    }
}

void AddStingerTone(
    TArray<float>& Mono,
    const int32 SampleRate,
    const int32 StartSample,
    const float FrequencyHz,
    const float DecaySeconds,
    const float Gain,
    const float SawMix)
{
    const int32 Length = FMath::Min(
        Mono.Num() - StartSample,
        FMath::CeilToInt(DecaySeconds * 5.0f * SampleRate));
    if (StartSample < 0 || Length <= 0)
    {
        return;
    }
    const float Step = FrequencyHz / static_cast<float>(SampleRate);
    float Phase = 0.0f;
    for (int32 Index = 0; Index < Length; ++Index)
    {
        const float Time = static_cast<float>(Index) / static_cast<float>(SampleRate);
        Phase = FMath::Frac(Phase + Step);
        const float Tone = FMath::Sin(2.0f * PI * Phase) * (1.0f - SawMix) + (Phase * 2.0f - 1.0f) * SawMix;
        const float Envelope = FMath::Min(1.0f, Time / 0.003f) * FMath::Exp(-Time / DecaySeconds);
        Mono[StartSample + Index] += Gain * Envelope * Tone;
    }
}

}

int32 FRicocheySynthMusic::ChordForBar(const int32 BarIndex)
{
    return ((BarIndex % BarsPerProgression) + BarsPerProgression) % BarsPerProgression;
}

int32 FRicocheySynthMusic::CurrentChord()
{
    // Mesure audible estimee : la derniere construite moins l'avance de file
    // du pawn. Etat purement sequenceur, aucun aleatoire : deterministe pour
    // une meme sequence d'appels a BuildBar.
    const int32 AudibleBar = FMath::Max(0, RicocheySynthMusicPrivate::GLastBuiltBarIndex - QueueLeadBars);
    return ChordForBar(AudibleBar);
}

float FRicocheySynthMusic::ChordToneHz(
    const int32 Chord,
    const ERicocheyChordTone Tone,
    const float AnchorHz)
{
    using namespace RicocheySynthMusicPrivate;
    const int32 Slot = ChordForBar(Chord);
    int32 PitchClass = ChordTriadPc[Slot][0];
    switch (Tone)
    {
    case ERicocheyChordTone::Third: PitchClass = ChordTriadPc[Slot][1]; break;
    case ERicocheyChordTone::Fifth: PitchClass = ChordTriadPc[Slot][2]; break;
    // Neuvieme diatonique (fondamentale + 2 demi-tons : si, sol, re, la).
    case ERicocheyChordTone::Ninth: PitchClass = (ChordTriadPc[Slot][0] + 2) % 12; break;
    default: break;
    }
    // Octave la plus proche de l'ancre en distance logarithmique : garde le
    // registre de la recette d'origine tout en restant diatonique.
    const float BaseHz = NoteHz(static_cast<float>(PitchClass));
    const float Octaves = FMath::RoundToFloat(FMath::Log2(FMath::Max(1.0f, AnchorHz) / BaseHz));
    return BaseHz * FMath::Pow(2.0f, Octaves);
}

FRicocheyMusicBar FRicocheySynthMusic::BuildBar(
    const uint32 Seed,
    const int32 BarIndex,
    const int32 Intensity,
    const bool bHighQuality)
{
    using namespace RicocheySynthMusicPrivate;

    // Latch de tonalite : les stingers demandent ensuite l'accord audible.
    GLastBuiltBarIndex = BarIndex;

    FRicocheyMusicBar Result;
    Result.SampleRate = bHighQuality ? 48000 : 24000;
    Result.NumChannels = 2;

    const int32 SampleRate = Result.SampleRate;
    const int32 FrameCount = FMath::RoundToInt(SampleRate * BeatsPerBar * 60.0f / BeatsPerMinute);
    const int32 Level = FMath::Clamp(Intensity, 0, 3);
    const int32 Chord = ChordForBar(BarIndex);
    const double BarStartSeconds =
        static_cast<double>(BarIndex) * static_cast<double>(FrameCount) / static_cast<double>(SampleRate);
    const float SamplesPerBeat = static_cast<float>(FrameCount) / static_cast<float>(BeatsPerBar);

    TArray<float> Left;
    TArray<float> Right;
    Left.SetNumZeroed(FrameCount);
    Right.SetNumZeroed(FrameCount);

    // Grille de kicks : 4-on-the-floor aux intensites 1-2, motif dubstep
    // (kick sur 1 et sur le « et » de 2, snare halftime) a l'intensite 3.
    constexpr float KickGains[4] = { 0.0f, 0.90f, 1.00f, 1.05f };
    int32 KickStarts[BeatsPerBar];
    int32 KickCount = 0;
    if (Level == 1 || Level == 2)
    {
        for (int32 Beat = 0; Beat < BeatsPerBar; ++Beat)
        {
            KickStarts[KickCount++] = FMath::RoundToInt(Beat * SamplesPerBeat);
        }
    }
    else if (Level == 3)
    {
        KickStarts[KickCount++] = 0;
        KickStarts[KickCount++] = FMath::RoundToInt(1.5f * SamplesPerBeat);
    }

    // Enveloppe de sidechain partagee par le sub et le wobble.
    TArray<float> Duck;
    Duck.Init(1.0f, FrameCount);
    for (int32 Kick = 0; Kick < KickCount; ++Kick)
    {
        ApplyDuck(Duck, SampleRate, KickStarts[Kick]);
    }

    AddPad(Left, Right, SampleRate, Chord, Level, BarStartSeconds);

    // Le sub est present des l'intensite 0 (drone du menu) et massif ensuite.
    constexpr float SubGains[4] = { 0.34f, 0.62f, 0.72f, 0.76f };
    AddSubBass(Left, Right, SampleRate, BarIndex, Duck, SubGains[Level]);

    if (Level >= 1)
    {
        constexpr float WobbleGains[4] = { 0.0f, 0.22f, 0.34f, 0.42f };
        TArray<float> WobbleScratch;
        WobbleScratch.SetNumUninitialized(FrameCount);
        uint32 WobbleStream = MakeStream(Seed, 0x30B1u + static_cast<uint32>(Chord) * 613u);
        AddWobble(
            Left, Right, WobbleScratch, SampleRate, Chord, WobbleStream,
            BarStartSeconds, Duck, WobbleGains[Level]);

        for (int32 Kick = 0; Kick < KickCount; ++Kick)
        {
            AddKick(Left, Right, KickStarts[Kick], SampleRate, KickGains[Level]);
        }
    }

    constexpr float HatGains[4] = { 0.05f, 0.08f, 0.13f, 0.16f };
    uint32 HatStream = MakeStream(Seed, 0xA7A7u + static_cast<uint32>(Chord) * 977u);
    if (Level == 0)
    {
        // Hats fantomes du menu : contretemps clairsemes, ambiance warehouse.
        for (int32 Beat = 0; Beat < BeatsPerBar; ++Beat)
        {
            const uint32 Draw = NextRandom(HatStream);
            if ((Draw & 1u) == 0u)
            {
                AddHat(
                    Left, Right, FMath::RoundToInt((Beat + 0.5f) * SamplesPerBeat),
                    SampleRate, HatGains[Level], HatStream);
            }
        }
    }
    else if (Level == 1)
    {
        for (int32 Beat = 0; Beat < BeatsPerBar; ++Beat)
        {
            AddHat(
                Left, Right, FMath::RoundToInt((Beat + 0.5f) * SamplesPerBeat),
                SampleRate, HatGains[Level], HatStream);
        }
    }
    else
    {
        // Doubles-croches avec accents seedes.
        for (int32 Sixteenth = 0; Sixteenth < 16; ++Sixteenth)
        {
            const bool bAccent = (NextRandom(HatStream) & 7u) == 0u;
            const float Pattern = (Sixteenth % 4 == 2) ? 1.4f : (Sixteenth % 2 == 0 ? 0.85f : 0.65f);
            AddHat(
                Left, Right,
                FMath::RoundToInt(Sixteenth * SamplesPerBeat * 0.25f),
                SampleRate, HatGains[Level] * Pattern + (bAccent ? 0.05f : 0.0f), HatStream);
        }
    }

    if (Level >= 2)
    {
        uint32 SnareStream = MakeStream(Seed, 0x5A5Au + static_cast<uint32>(Chord) * 419u);
        if (Level == 2)
        {
            AddSnare(Left, Right, FMath::RoundToInt(1.0f * SamplesPerBeat), SampleRate, 0.50f, SnareStream);
            AddSnare(Left, Right, FMath::RoundToInt(3.0f * SamplesPerBeat), SampleRate, 0.50f, SnareStream);
        }
        else
        {
            // Halftime : snare sur le temps 3 uniquement, signature dubstep.
            AddSnare(Left, Right, FMath::RoundToInt(2.0f * SamplesPerBeat), SampleRate, 0.58f, SnareStream);
        }

        // Stabs sombres seedes sur certains contretemps (croches impaires).
        uint32 StabStream = MakeStream(Seed, 0x57ABu + static_cast<uint32>(Chord) * 389u);
        const float StabGain = Level == 2 ? 0.14f : 0.18f;
        for (int32 Slot = 0; Slot < 8; ++Slot)
        {
            const uint32 Draw = NextRandom(StabStream);
            if ((Slot & 1) == 1 && (Draw & 7u) < 3u)
            {
                AddStab(
                    Left, Right, FMath::RoundToInt(Slot * 0.5f * SamplesPerBeat),
                    SampleRate, Chord, StabGain);
            }
        }
    }

    // Fade-in seulement au tout premier demarrage ; jamais de fade entre
    // mesures (continuite par phases au temps absolu et rampes internes).
    FinalizeInterleaved(Left, Right, Result, BarIndex == 0, false);
    return Result;
}

FRicocheyMusicBar FRicocheySynthMusic::BuildStinger(
    const ERicocheyStinger Kind,
    const uint32 Seed,
    const bool bHighQuality,
    const int32 BarIndex)
{
    using namespace RicocheySynthMusicPrivate;

    // Accord de reference : la mesure demandee, sinon l'accord audible du
    // sequenceur. L'accordage ne depend que de cet etat (deterministe),
    // jamais d'un tirage supplementaire.
    const int32 Chord = BarIndex == INDEX_NONE ? CurrentChord() : ChordForBar(BarIndex);

    FRicocheyMusicBar Result;
    Result.SampleRate = bHighQuality ? 48000 : 24000;
    Result.NumChannels = 2;
    const int32 SampleRate = Result.SampleRate;

    float DurationSeconds = 0.4f;
    switch (Kind)
    {
    case ERicocheyStinger::StageClear:     DurationSeconds = 1.2f; break;
    case ERicocheyStinger::GameOver:       DurationSeconds = 2.0f; break;
    case ERicocheyStinger::LifeLost:       DurationSeconds = 0.6f; break;
    case ERicocheyStinger::ComboMilestone: DurationSeconds = 0.4f; break;
    case ERicocheyStinger::UiClick:        DurationSeconds = 0.07f; break;
    case ERicocheyStinger::UiConfirm:      DurationSeconds = 0.15f; break;
    case ERicocheyStinger::UiBack:         DurationSeconds = 0.12f; break;
    default: break;
    }

    const int32 FrameCount = FMath::Max(64, FMath::CeilToInt(DurationSeconds * SampleRate));
    TArray<float> Mono;
    Mono.SetNumZeroed(FrameCount);
    uint32 Stream = MakeStream(Seed, 0xD1CEu + static_cast<uint32>(Kind) * 269u);

    switch (Kind)
    {
    case ERicocheyStinger::StageClear:
    {
        // Montee en arpege sur l'accord courant (deux octaves de triade),
        // meme registre que la montee La mineur d'origine.
        const int32 RiseRoot = PitchClassNearSemitone(ChordTriadPc[Chord][0], 0);
        int32 Rise[6];
        BuildTriadArpeggio(Chord, RiseRoot, Rise, 6);
        for (int32 Note = 0; Note < 6; ++Note)
        {
            const float Detune = 1.0f + RandomBipolar(Stream) * 0.002f;
            AddStingerTone(
                Mono, SampleRate,
                FMath::RoundToInt(Note * 0.085f * SampleRate),
                NoteHz(static_cast<float>(Rise[Note])) * Detune,
                0.16f, 0.24f, 0.30f);
        }
        // Resolution majeure sur la fondamentale courante : tierce picarde
        // sur Am (le geste d'origine), triade diatonique sur F, C et G.
        const int32 ImpactStart = FMath::RoundToInt(0.55f * SampleRate);
        const int32 ImpactRoot = PitchClassNearSemitone(ChordTriadPc[Chord][0], 12);
        const int32 MajorChord[3] = { ImpactRoot, ImpactRoot + 4, ImpactRoot + 7 };
        for (int32 Voice = 0; Voice < 3; ++Voice)
        {
            const float Detune = 1.0f + RandomBipolar(Stream) * 0.002f;
            AddStingerTone(
                Mono, SampleRate, ImpactStart,
                NoteHz(static_cast<float>(MajorChord[Voice])) * Detune,
                0.30f, 0.20f, 0.35f);
        }
        // Sub d'impact : chute vers la fondamentale infra de l'accord courant
        // (90 -> 55 Hz sur Am, exactement la recette d'origine).
        const float SubTargetHz = NoteHz(static_cast<float>(SubRootSemitones[Chord]));
        float Phase = 0.0f;
        for (int32 Index = ImpactStart; Index < FrameCount; ++Index)
        {
            const float Time = static_cast<float>(Index - ImpactStart) / static_cast<float>(SampleRate);
            const float Frequency = SubTargetHz * (1.0f + 0.6364f * FMath::Exp(-Time * 18.0f));
            Phase = FMath::Frac(Phase + Frequency / static_cast<float>(SampleRate));
            const float Envelope = FMath::Min(1.0f, Time / 0.004f) * FMath::Exp(-Time / 0.35f);
            Mono[Index] += 0.50f * Envelope * FMath::Sin(2.0f * PI * Phase);
        }
        break;
    }
    case ERicocheyStinger::GameOver:
    {
        // Descente diatonique vers la fondamentale de l'accord courant ; le
        // sub glisse d'une octave depuis sa fondamentale infra et s'eteint.
        for (int32 Note = 0; Note < 4; ++Note)
        {
            const float Detune = 1.0f + RandomBipolar(Stream) * 0.002f;
            AddStingerTone(
                Mono, SampleRate,
                FMath::RoundToInt(Note * 0.42f * SampleRate),
                NoteHz(static_cast<float>(GameOverFallSemitones[Chord][Note])) * Detune,
                0.50f, 0.26f, 0.22f);
        }
        const float SubRootHz = NoteHz(static_cast<float>(SubRootSemitones[Chord]));
        float Phase = 0.0f;
        for (int32 Index = 0; Index < FrameCount; ++Index)
        {
            const float Time = static_cast<float>(Index) / static_cast<float>(SampleRate);
            const float Frequency = SubRootHz * FMath::Exp(-0.34657f * Time); // -1 octave sur 2 s
            Phase = FMath::Frac(Phase + Frequency / static_cast<float>(SampleRate));
            const float Envelope =
                FMath::Min(1.0f, Time / 0.25f) * FMath::Exp(-FMath::Max(0.0f, Time - 0.9f) / 0.45f);
            Mono[Index] += 0.42f * Envelope * FMath::Sin(2.0f * PI * Phase);
        }
        break;
    }
    case ERicocheyStinger::LifeLost:
    {
        // Chute dissonante courte calee sur la quinte de l'accord courant ;
        // la jumelle a +1 demi-ton garde volontairement la morsure d'origine.
        const float BaseHz = ChordToneHz(Chord, ERicocheyChordTone::Fifth, 340.0f);
        float PhaseA = 0.0f;
        float PhaseB = 0.0f;
        float Previous = 0.0f;
        for (int32 Index = 0; Index < FrameCount; ++Index)
        {
            const float Time = static_cast<float>(Index) / static_cast<float>(SampleRate);
            const float Frequency = BaseHz * FMath::Exp(-Time * 3.2f);
            PhaseA = FMath::Frac(PhaseA + Frequency / static_cast<float>(SampleRate));
            PhaseB = FMath::Frac(PhaseB + Frequency * 1.059f / static_cast<float>(SampleRate));
            const float Tone = SoftClip(((PhaseA * 2.0f - 1.0f) + (PhaseB * 2.0f - 1.0f)) * 1.2f);
            const float Noise = RandomBipolar(Stream);
            const float Bright = Noise - Previous;
            Previous = Noise;
            const float Envelope = FMath::Min(1.0f, Time / 0.002f) * FMath::Exp(-Time * 5.5f);
            Mono[Index] += Envelope * (Tone * 0.5f + Bright * 0.36f * FMath::Exp(-Time * 34.0f));
        }
        // Coup de sub qui retombe sur la fondamentale infra de l'accord
        // (l'ancien repos a 38 Hz frottait contre la basse du sequenceur).
        const float SubRootHz = NoteHz(static_cast<float>(SubRootSemitones[Chord]));
        float SubPhase = 0.0f;
        for (int32 Index = 0; Index < FrameCount; ++Index)
        {
            const float Time = static_cast<float>(Index) / static_cast<float>(SampleRate);
            const float Frequency = SubRootHz * (1.0f + 0.9f * FMath::Exp(-Time * 16.0f));
            SubPhase = FMath::Frac(SubPhase + Frequency / static_cast<float>(SampleRate));
            const float Envelope = FMath::Min(1.0f, Time / 0.003f) * FMath::Exp(-Time / 0.16f);
            Mono[Index] += 0.45f * Envelope * FMath::Sin(2.0f * PI * SubPhase);
        }
        break;
    }
    case ERicocheyStinger::ComboMilestone:
    {
        // Double stab sombre montant : triade courante puis triade une quarte
        // au-dessus ramenee diatonique (Am puis Dm sur la premiere mesure).
        for (int32 Voice = 0; Voice < 3; ++Voice)
        {
            const float Detune = 1.0f + RandomBipolar(Stream) * 0.002f;
            AddStingerTone(
                Mono, SampleRate, 0,
                NoteHz(static_cast<float>(ComboStabLowSemitones[Chord][Voice])) * Detune,
                0.085f, 0.22f, 0.45f);
        }
        for (int32 Voice = 0; Voice < 3; ++Voice)
        {
            const float Detune = 1.0f + RandomBipolar(Stream) * 0.002f;
            AddStingerTone(
                Mono, SampleRate,
                FMath::RoundToInt(0.16f * SampleRate),
                NoteHz(static_cast<float>(ComboStabHighSemitones[Chord][Voice])) * Detune,
                0.10f, 0.24f, 0.45f);
        }
        break;
    }
    case ERicocheyStinger::UiClick:
    {
        // Tick sur la fondamentale courante, registre du La 880 d'origine.
        const float Detune = 1.0f + RandomBipolar(Stream) * 0.002f;
        AddStingerTone(
            Mono, SampleRate, 0,
            ChordToneHz(Chord, ERicocheyChordTone::Root, 880.0f) * Detune,
            0.018f, 0.50f, 0.25f);
        break;
    }
    case ERicocheyStinger::UiConfirm:
    {
        // Quinte puis neuvieme (une quinte juste au-dessus) : meme geste
        // montant que le mi-si d'origine, transpose sur l'accord courant.
        const float DetuneA = 1.0f + RandomBipolar(Stream) * 0.002f;
        const float DetuneB = 1.0f + RandomBipolar(Stream) * 0.002f;
        AddStingerTone(
            Mono, SampleRate, 0,
            ChordToneHz(Chord, ERicocheyChordTone::Fifth, 660.0f) * DetuneA,
            0.030f, 0.42f, 0.25f);
        AddStingerTone(
            Mono, SampleRate,
            FMath::RoundToInt(0.07f * SampleRate),
            ChordToneHz(Chord, ERicocheyChordTone::Ninth, 990.0f) * DetuneB,
            0.035f, 0.50f, 0.25f);
        break;
    }
    case ERicocheyStinger::UiBack:
    {
        // Chirp qui retombe sur la fondamentale courante (ancre sous les
        // 500 Hz d'origine pour que Fa reste dans le registre grave).
        const float RestHz = ChordToneHz(Chord, ERicocheyChordTone::Root, 470.0f);
        const float Detune = 1.0f + RandomBipolar(Stream) * 0.002f;
        float Phase = 0.0f;
        for (int32 Index = 0; Index < FrameCount; ++Index)
        {
            const float Time = static_cast<float>(Index) / static_cast<float>(SampleRate);
            const float Frequency = RestHz * (1.0f + 0.64f * FMath::Exp(-Time * 14.0f)) * Detune;
            Phase = FMath::Frac(Phase + Frequency / static_cast<float>(SampleRate));
            const float Envelope = FMath::Min(1.0f, Time / 0.002f) * FMath::Exp(-Time / 0.045f);
            Mono[Index] += 0.50f * Envelope * FMath::Sin(2.0f * PI * Phase);
        }
        break;
    }
    default:
        break;
    }

    FinalizeInterleaved(Mono, Mono, Result, true, true);
    return Result;
}
