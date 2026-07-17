#pragma once

#include "CoreMinimal.h"

// Reglages utilisateur globaux : source unique ecrite par le menu Options
// (et la sauvegarde au chargement), lue par l'audio, l'input et l'UI.
// Statiques simples plutot que subsystem : lecture par tick cote audio,
// aucune dependance UObject, testable en NullRHI.
struct RICOCHEY_API FRicocheyUserSettings
{
    // Volumes normalises [0,1], appliques en plus du volume maitre existant.
    static float MusicVolume;
    static float SfxVolume;

    // Multiplicateur de vitesse des modes RELATIFS (clavier/gamepad).
    // La souris et le tactile visent en absolu : jamais multiplies.
    static float Sensitivity;

    // 0 = FR, 1 = EN, 2 = ES.
    static int32 LanguageIndex;
};
