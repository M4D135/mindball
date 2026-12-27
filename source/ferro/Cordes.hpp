#pragma once
#include "RicocheyLevelData.h"
#include <cstddef>

// À la frontière avec passages/cordes.rs seules les données géométriques
// voyagent. Les chaînes de caractères et les conteneurs du niveau restent ici.
namespace cordes {
struct Ouverture {
    float x,y,largeur,hauteur,amplitude,rotation,periode,phase,ouverte,fermee,transition;
    int axe,mode;
    bool entiere;
};
struct Trou { Ouverture source; int forme; bool arrondi; };
struct Corde {
    double a[2],b[2],tick0,debut,fin,lo,hi;
    float monde[2],rayon;
    bool collee;
};
struct Sortie {
    double xy[2],z,devant;
    float epaisseur,rayon,monde[2],temps;
};
static_assert(sizeof(Trou)==64 && offsetof(Trou,arrondi)==60);
static_assert(sizeof(Corde)==88 && offsetof(Corde,collee)==84);
static_assert(sizeof(Sortie)==56 && offsetof(Sortie,temps)==48);
bool passage(const Corde&,const TArray<FRicocheyHoleData>&);
bool sortie(const Sortie&,const TArray<FRicocheyHoleData>&);
}
