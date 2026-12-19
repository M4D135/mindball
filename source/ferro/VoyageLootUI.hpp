#pragma once
// Le choix d'une reprise d'essai ne donne pas les commandes au pilote.
// Une éventuelle trace explicite s'applique ensuite au même pas.
namespace voyagelootui {
constexpr bool pilotageAuto(bool demo,bool essai,bool testManette,bool voyageInteractif){
    return demo||(essai&&!testManette&&!voyageInteractif);
}
}
#if defined(RICOCHEY_QA) && RICOCHEY_QA
#include "Menu.hpp"
#include "Partie.hpp"
#include "Profil.hpp"

namespace voyagelootui {
// Cas absents, terminés ou illisibles ne sont jamais confondus.
inline int choix(const Profil& profil){
    bool invalide=false;
    const auto point=profil.lireVoyageLootQA(invalide);
    return invalide||(point&&point->reprise.terminee())?-2:
        point?point->reprise.section:-1;
}

inline bool lancer(const Profil& profil,Partie& cible,int sectionAnnoncee,std::uint64_t graine){
    bool invalide=false;
    const auto point=profil.lireVoyageLootQA(invalide);
    if(invalide||(point&&point->reprise.terminee())||
       sectionAnnoncee!=(point?point->reprise.section:-1))return false;
    Partie essai{ERicocheyBareme::Ferro};
    if(!(point?essai.reprendreVoyageLootQA(*point):essai.demarrerVoyageLootQA(true,false,graine)))return false;
    if(!point&&(!essai.pointVoyageLootQA()||
       !profil.sauverVoyageLootQA(*essai.pointVoyageLootQA())))return false;
    cible=std::move(essai);
    return true;
}
}
#endif
