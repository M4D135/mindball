#pragma once
#include "RicocheySimulation.h"
#include "Accessoires.hpp"

namespace loot {
enum Silhouette { Gelule, Cachet, Pastille, Fiole, Cristal, Nombre };
struct Dessin { Silhouette forme; float x,y,z; };
static_assert(sizeof(Dessin)==16 && sizeof(ERicocheyPowerUpKind)==1);
extern "C" Dessin ferro_dessin_bonus(ERicocheyPowerUpKind,bool,bool,float);
inline Dessin dessinV37(ERicocheyPowerUpKind genre,bool capsule,bool ancien=false){
    return ferro_dessin_bonus(genre,capsule,ancien,1.f);
}
#if defined(RICOCHEY_QA) && RICOCHEY_QA
inline bool temoin=false;
inline bool temoinV43=false;
#endif
inline Dessin dessin(ERicocheyPowerUpKind genre,bool capsule,bool ancien=false){
    float facteur=.59f;
#if defined(RICOCHEY_QA) && RICOCHEY_QA
    if(temoinV43)facteur=.82f;
#endif
    return ferro_dessin_bonus(genre,capsule,ancien,facteur);
}
template<class S>std::vector<S> maillage(Silhouette forme){
    return accessoires::modele<S>(int(forme));
}
}
