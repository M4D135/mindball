#pragma once
#include "RicocheyProgress.h"
#include "RicocheyUserSettings.h"
#include "RepriseVoyage.hpp"
#include "RepriseLootVol.hpp"
#include <string>

struct OptionsMac {
    bool son=true,musique=true,confort=false,palette=false,grandHUD=false,portrait=false,pleinEcran=false;
    int difficulte=1;
    bool croisiereRapide=false;
#ifdef RICOCHEY_TRIP
    bool definition=false,demoAuto=true;
    int avertissement=0; // version du texte d'avertissement déjà lu, 0 : jamais
#endif
};
class Profil {
public:
    explicit Profil(std::string destination): chemin(std::move(destination)) {}
    FRicocheyProgress progression, recordsFerro;
    bool lireRecordsFerro();
    bool sauverRecordsFerro() const;
    OptionsMac options;
    bool lire(); // l'absence d'une sauvegarde est normale
    bool sauver() const;
    bool corrompu() const {return interdit;}
    const std::string& destination() const {return chemin;}
    std::optional<voyage::Reprise> lireVoyage(bool& corrompu) const;
    bool sauverVoyage(const voyage::Reprise&) const;
    std::optional<voyage::loot::Point> lireVoyageLoot(bool& corrompu) const;
    bool sauverVoyageLoot(const voyage::loot::Point&) const;
    bool renouvelerVoyageLoot(const voyage::loot::Point& termine,const voyage::loot::Point& neuf) const;
#if defined(RICOCHEY_QA) && RICOCHEY_QA
    std::optional<voyage::loot::Point> lireVoyageLootQA(bool& corrompu) const{return lireVoyageLoot(corrompu);}
    bool sauverVoyageLootQA(const voyage::loot::Point& p) const{return sauverVoyageLoot(p);}
#endif
private:
    std::string chemin;
    bool interdit=false, recordsInterdits=false;
};

inline int stageReprise(const FRicocheyProgress& p,ERicocheyRunMode m){
    using M=ERicocheyRunMode;
    return m==M::Episode1||m==M::Episode2||m==M::Episode3?std::clamp(p.HighestStageCleared(m),0,49):0;
}
