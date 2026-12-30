#pragma once
#include "Accessoires.hpp"

// Décor sans incidence sur l'espace de jeu. Modèles et poses dans Ferro.
namespace serre {
inline constexpr float retrait=248.f;
struct Pt {float x,y,z;};
enum Element { Tole, Sol, Verre, Fibre, Arbre, Fougere };
struct Decoration {Element sorte;Pt centre,taille;float teinte;};
static_assert(sizeof(Decoration)==32);
template<class S> std::vector<S> maillage(bool fougere){
    return accessoires::modele<S>(18+int(fougere));
}
extern "C" void ferro_serre_galerie(const float*,void*,void(*)(void*,const Decoration&));
template<class Ajouter> void galerie(float w,float h,float base,float span,float visible,float loin,Ajouter ajouter){
    const float dimensions[]={w,h,base,span,visible,loin};
    ferro_serre_galerie(dimensions,&ajouter,[](void* destination,const Decoration& d){
        (*static_cast<Ajouter*>(destination))(d);
    });
}
}
