#pragma once

#include "CoreMinimal.h"

struct RICOCHEY_API FRicocheyMusicBar
{
    int32 SampleRate = 48000;
    int32 NumChannels = 2;
    TArray<int16> Pcm; // stéréo entrelacé

    float DurationSeconds() const
    {
        return SampleRate > 0 && NumChannels > 0
            ? static_cast<float>(Pcm.Num() / NumChannels) / static_cast<float>(SampleRate)
            : 0.0f;
    }
};

enum class ERicocheyStinger : uint8
{
    StageClear,
    GameOver,
    LifeLost,
    ComboMilestone,
    UiClick,
    UiConfirm,
    UiBack,
};

// Degres d'accord exposes pour accorder stingers et jingles sur la tonalite
// courante du sequenceur (progression Am - F - C - G, gamme La eolien).
enum class ERicocheyChordTone : uint8
{
    Root,
    Third,
    Fifth,
    Ninth,
};

class RICOCHEY_API FRicocheySynthMusic
{
public:
    static constexpr float BeatsPerMinute = 140.0f;
    static constexpr int32 BeatsPerBar = 4;
    static constexpr int32 BarsPerProgression = 4;

    // Le pawn garde environ deux mesures d'avance dans sa file procedurale :
    // la mesure audible est la derniere construite moins ce retard.
    static constexpr int32 QueueLeadBars = 2;

    // Intensity: 0 = menu warehouse (drone sub + nappe sombre + hats fantômes),
    // 1 = techno drive (kick 4/4 + sub roulant + hats offbeat + wobble discret),
    // 2 = boost (+snare 2/4, hats 16e, wobble au premier plan, stabs),
    // 3 = drop dubstep halftime (snare sur 3, wobble massif, kick 1 + « et » de 2).
    // Le volume musique utilisateur (FRicocheyUserSettings::MusicVolume)
    // s'applique au point de mixage final de tout ce que rend le module.
    static FRicocheyMusicBar BuildBar(uint32 Seed, int32 BarIndex, int32 Intensity, bool bHighQuality);

    // BarIndex INDEX_NONE : le stinger s'accorde sur l'accord de la mesure
    // audible (etat courant du sequenceur) ; une mesure explicite fige
    // l'accord, pour les tests et le rendu hors ligne.
    static FRicocheyMusicBar BuildStinger(
        ERicocheyStinger Kind, uint32 Seed, bool bHighQuality, int32 BarIndex = INDEX_NONE);

    // Tonalite courante : slot d'accord (0 Am, 1 F, 2 C, 3 G) d'une mesure,
    // et accord de la mesure audible estimee du sequenceur.
    static int32 ChordForBar(int32 BarIndex);
    static int32 CurrentChord();

    // Frequence d'un degre de l'accord demande, placee dans l'octave la plus
    // proche de AnchorHz (distance logarithmique). Toutes les sorties sont
    // diatoniques La eolien : c'est le point d'accordage unique des SFX.
    static float ChordToneHz(int32 Chord, ERicocheyChordTone Tone, float AnchorHz);
};
