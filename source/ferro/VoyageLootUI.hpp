#pragma once
// Le choix d'une reprise d'essai ne donne pas les commandes au pilote.
// Une éventuelle trace explicite s'applique ensuite au même pas.
namespace voyagelootui {
constexpr bool pilotageAuto(bool demo,bool essai,bool testManette,bool voyageInteractif){
    return demo||(essai&&!testManette&&!voyageInteractif);
}
}
#include "RouteVoyage.hpp"
#include "Partie.hpp"
#include "Profil.hpp"

namespace voyagelootui {
struct Etat {
    routevoyage::EtatV3 nature;
    int section;
};
inline Etat etat(const Profil& profil){
    using E=routevoyage::EtatV3;
    bool invalide=false;
    const auto point=profil.lireVoyageLoot(invalide);
    if(invalide)return {E::Invalide,-1};
    if(!point)return {E::Absent,-1};
    return point->reprise.terminee()?Etat{E::Termine,-1}:Etat{E::Actif,point->reprise.section};
}
// Cas absents, terminés ou illisibles ne sont jamais confondus.
inline int choix(const Profil& profil){
    bool invalide=false;
    const auto point=profil.lireVoyageLoot(invalide);
    return invalide||(point&&point->reprise.terminee())?-2:
        point?point->reprise.section:-1;
}

inline bool lancer(const Profil& profil,Partie& cible,int sectionAnnoncee,std::uint64_t graine){
    bool invalide=false;
    const auto point=profil.lireVoyageLoot(invalide);
    if(invalide||(point&&point->reprise.terminee())||
       sectionAnnoncee!=(point?point->reprise.section:-1))return false;
    Partie essai{ERicocheyBareme::Ferro};
    if(!(point?essai.reprendreVoyageLoot(*point):essai.demarrerVoyageLoot(true,false,graine)))return false;
    if(!point&&(!essai.pointVoyageLoot()||
       !profil.sauverVoyageLoot(*essai.pointVoyageLoot())))return false;
    cible=std::move(essai);
    return true;
}
// Le chemin de confirmation annulé ne regarde même pas le répertoire.
inline bool recommencer(const Profil& profil,Partie& cible,const voyage::loot::Point& attendu,
                        bool confirme,std::uint64_t graine){
    if(!confirme)return false;
    Partie essai{ERicocheyBareme::Ferro};
    if(!essai.demarrerVoyageLoot(true,false,graine)||!essai.pointVoyageLoot()||
       !profil.renouvelerVoyageLoot(attendu,*essai.pointVoyageLoot()))return false;
    cible=std::move(essai);
    return true;
}

}
