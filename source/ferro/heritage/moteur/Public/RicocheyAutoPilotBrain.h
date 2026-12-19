#pragma once

#include "CoreMinimal.h"
#include "RicocheySimulation.h"
#include "RicocheyLevelData.h"

// Cerveau du bot honnete de QA, porte du DemoBot Godot (demo_bot.gd) : visee
// fold-aware des trous, filet de securite catch, throttle devant mur non
// franchi, anticipation des ouvertures mobiles a l'instant d'arrivee de la
// balle, et ATTENTE VOLONTAIRE : cadence d'avance calee sur le premier
// creneau ouvert des trous lents (grow/slider des stages 29+) pour arriver
// au rendez-vous au lieu de bonker jusqu'au timeout. Fonctions pures et
// deterministes : tout derive de l'etat simule et des donnees de stage,
// jamais d'aleatoire.
struct RICOCHEY_API FRicocheyBrainInput
{
    float PaddleX = 0.0f;   // cible absolue normalisee [-1,1]
    float PaddleY = 0.0f;
    bool bAdvance = true;
    bool bBoost = false;
};

class RICOCHEY_API FRicocheyAutoPilotBrain
{
public:
    // Vitesse humaine de la raquette en unites monde/s (QA honnete).
    static constexpr float HumanPaddleSpeed = 2600.0f;

    // Calcule l'input du tick : poursuite honnete de la balle (jamais de
    // teleportation), visee du trou du prochain mur, throttle prudent.
    static FRicocheyBrainInput ComputeInput(
        const FRicocheySimulationState& State,
        const FRicocheyStageData& Stage,
        const FVector2D& WorldHalfExtents,
        const FVector2D& CurrentPaddle,
        float DeltaSeconds);
};
