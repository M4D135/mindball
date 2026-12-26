#pragma once
#include <array>
#include <cstddef>

namespace demo {
// RicocheyPlayerController : seuils et ordre des stages de la démo Unreal.
// L'horloge murale contrôle l'attente, pas le temps de la simulation.
struct Cycle {
    static constexpr double Attente=5., Duree=45.;
    static constexpr std::array<int,5> Stages{0,4,9,14,19};

    int prochain(double maintenant,bool auTitre,bool autorise){
        if(active_)return -1;
        if(!auTitre||!autorise||entree_<0||maintenant<entree_){
            entree_=maintenant;
            return -1;
        }
        if(maintenant-entree_<=Attente)return -1;
        active_=true;debut_=maintenant;
        const int stage=Stages[index_];
        index_=(index_+1)%Stages.size();
        return stage;
    }
    bool lancerPresentation(double maintenant){
        if(active_)return false;
        active_=presentation_=true;
        debut_=maintenant;
        return true;
    }
    bool presentation() const{return presentation_;}
    bool geste(double maintenant){
        entree_=maintenant;
        if(!active_)return false;
        active_=presentation_=false;return true;
    }
    // Prise en main directe de la démo sans retour au titre ni saut d'état.
    bool prendreEnMain(double maintenant){
        if(!active_||!presentation_)return false;
        entree_=maintenant;
        active_=presentation_=false;
        return true;
    }
    bool aRendre(double maintenant,bool partieTerminee) const{
        return active_&&(partieTerminee||(!presentation_&&maintenant-debut_>Duree));
    }
    bool actif() const{return active_;}
private:
    double entree_=-1,debut_=0;
    std::size_t index_=0;
    bool active_=false,presentation_=false;
};
}
