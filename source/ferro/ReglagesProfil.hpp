#pragma once
#include "RicocheyUserSettings.h"

// Les quatre valeurs du menu restent accessibles aux lecteurs de l'hôte.
struct ReglagesProfil {
    using R=FRicocheyUserSettings;
    float musique=R::MusicVolume,effets=R::SfxVolume,sensibilite=R::Sensitivity;
    int langue=R::LanguageIndex;
    void appliquer() const {
        R::MusicVolume=musique; R::SfxVolume=effets; R::Sensitivity=sensibilite; R::LanguageIndex=langue;
    }
};
static_assert(sizeof(ReglagesProfil)==16);
