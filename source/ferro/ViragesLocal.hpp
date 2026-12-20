#pragma once
#include "tests/RaccordQA.hpp"

// Même parcours en jeu libre et en recette. Seule la recette dispose
// d'un second exemplaire piloté, témoin des entrées du menu natif.
namespace virageslocal {
using parcoursvolume::Issue;
using raccordqa::exiger;
struct Session {
    parcoursvolume::Parcours course{true};
    std::unique_ptr<raccordqa::Sequence> temoin;
    raccordqa::Ordre ordre{};
    explicit Session(bool verifier){
        if(verifier)temoin=std::make_unique<raccordqa::Sequence>();
    }
    bool arrivee()const{return course.resultat()==Issue::Arrivee;}
    bool perdu()const{return course.resultat()==Issue::Rate;}
    bool arret()const{return course.resultat()!=Issue::EnCours;}
    bool reprendre(){
        if(!course.reprendre())return false;
        if(temoin)temoin->reprendre();
        return true;
    }
    raccordqa::Ordre suivant(){return ordre=temoin->commande();}
    void pas(FRicocheyInputFrame in){
        if(arret())return;
        course.pas(in);
        const auto& d=course.defi();
        if(!temoin)return;
        temoin->pas(ordre,in);
        const auto& b=temoin->course.defi().etat();
        const auto& a=d.etat();
        exiger(a.tick==b.tick&&a.arc==b.arc&&a.x==b.x&&a.y==b.y&&a.tenue==b.tenue&&
               a.bille==b.bille&&a.vitesse==b.vitesse&&course.resultat()==temoin->course.resultat(),
               "Le jeu et le parcours de reference divergent");
        if(arrivee())temoin->valider();
    }
};
}
