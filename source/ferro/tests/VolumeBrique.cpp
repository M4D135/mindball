#include "VolumeBrique.hpp"
#include <cassert>
#include <cstdio>

int main(){
    using volume_obstacle::P;
    using volume_brique::coupe;
    assert(coupe({0,0,0},{0,0,0}));
    assert(coupe({0,0,-.8},{0,0,.8}));
    assert(!coupe({.501,.501,-.7},{.501,.501,.7}));
    // Coin biseauté de la vraie brique, pas un coin vide supposé
    // d'une capsule analytique ou d'un autre modèle.
    const P coinA{.49,.49,.13},coinB{.49,.49,.19};
    assert(volume_obstacle::coupe(volume_obstacle::Forme::boite,coinA,coinB));
    assert(!coupe(coinA,coinB));
    assert(coupe({.49,.49,-.13},{.49,.49,-.19})); // la forme réelle est non convexe
    assert(coupe({-.372169167,-.203094806,-.482049290},
                 {-.364293487,-.196624005,-.469164351})); // l39_o08, t106304
    assert(!coupe({.5,.5,.5},{.6,.6,.6})); // pas de faux contact de bord
    std::puts("Brique réelle : volume fermé, traversée opaque, coin biseauté légal et témoin l39_o08.");
}
