#pragma once
#include "RicocheyProgress.h"
#include "RicocheyUserSettings.h"
#include <string>

struct OptionsMac {
    bool son=true,musique=true,confort=false,palette=false,grandHUD=false,portrait=false,pleinEcran=false;
    int difficulte=1;
};
class Profil {
public:
    explicit Profil(std::string destination): chemin(std::move(destination)) {}
    FRicocheyProgress progression;
    OptionsMac options;
    bool lire(); // l'absence d'une sauvegarde est normale
    bool sauver() const;
    bool corrompu() const {return interdit;}
private:
    std::string chemin;
    bool interdit=false;
};

inline int stageReprise(const FRicocheyProgress& p,ERicocheyRunMode m){
    using M=ERicocheyRunMode;
    return m==M::Episode1||m==M::Episode2||m==M::Episode3?std::clamp(p.HighestStageCleared(m),0,49):0;
}
