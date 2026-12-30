#pragma once
#include "RicocheyLevelData.h"
#include <cstddef>
#include <vector>

// À la frontière avec passages/cordes.rs seules les données géométriques
// voyagent. Les chaînes de caractères et les conteneurs du niveau restent ici.
namespace cordes {
struct Ouverture {
    float x,y,largeur,hauteur,amplitude,rotation,periode,phase,ouverte,fermee,transition;
    int axe,mode;
    bool entiere;
};
struct Trou { Ouverture source; int forme; bool arrondi; };
// En général, les découpes d’une porte tiennent sur la pile.
// Les packs plus complexes ne sont pas limités à quatre ouvertures.
class Decoupes {
    Trou pile[4];
    std::vector<Trou> autres;
public:
    const std::size_t n;
    explicit Decoupes(const TArray<FRicocheyHoleData>& trous);
    const Trou* data() const { return autres.empty()?pile:autres.data(); }
};
static_assert(sizeof(Trou)==64 && offsetof(Trou,arrondi)==60);
Trou lire(const FRicocheyHoleData&);
}
