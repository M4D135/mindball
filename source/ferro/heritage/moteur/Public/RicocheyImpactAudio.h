#pragma once

#include "CoreMinimal.h"
#include "RicocheySurfaceCatalog.h"

// Recettes sonores de la version Godot de reference. Le decor continue de
// piloter l'echo du couloir, mais il ne remplace plus le timbre arcade valide.
enum class ERicocheyImpactSound : uint8
{
    WallX,
    WallY,
    FarWall,
    Paddle,
    Gate,
    Obstacle,
    Break,
    Electric,
    Cleared,
    Launch,
    Perfect,
    PowerUp,
    LevelUp,
    Lose,
    GameOver,
    Win,
    GlassCrack,
    GlassShatter,
};

struct RICOCHEY_API FRicocheyAcousticSpace
{
    float EarlyDelaySeconds = 0.025f;
    float LateDelaySeconds = 0.085f;
    float WetLevel = 0.28f;
    float TailSeconds = 0.45f;
};

struct RICOCHEY_API FRicocheyImpactWave
{
    int32 SampleRate = 24000;
    TArray<int16> Pcm;

    float DurationSeconds() const
    {
        return SampleRate > 0 ? static_cast<float>(Pcm.Num()) / static_cast<float>(SampleRate) : 0.0f;
    }
};

class RICOCHEY_API FRicocheyImpactAudio
{
public:
    static FRicocheyAcousticSpace ComputeAcousticSpace(
        const FRicocheySurfacePreset& Surface,
        const FVector2D& CorridorHalfSizeCm,
        float ChamberDepthCm,
        float OpenAreaRatio,
        bool bHighQuality);

    // Les jingles clairement tonals (Perfect, PowerUp, LevelUp, Win, Lose,
    // GameOver, Cleared) s'accordent sur l'accord courant du sequenceur ;
    // ChordOverride force un slot d'accord (tests), INDEX_NONE = accord
    // audible. Les bruits (bonks, verre, electrique...) restent bruts.
    // Le volume SFX utilisateur (FRicocheyUserSettings::SfxVolume) s'applique
    // au point de mixage final.
    static FRicocheyImpactWave BuildImpactWave(
        const FRicocheySurfacePreset& Surface,
        const FRicocheyAcousticSpace& Space,
        ERicocheyImpactSound Sound,
        uint32 Seed,
        float Strength,
        bool bHighQuality,
        int32 ChordOverride = INDEX_NONE);
};
