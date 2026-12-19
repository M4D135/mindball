#include "Attract.hpp"
#include <cassert>
#include <cstdio>
int main(){
    demo::Cycle c;
    assert(c.prochain(0,true,true)==-1);
    assert(c.prochain(5,true,true)==-1);
    assert(c.prochain(5.01,true,true)==0);
    assert(c.actif()&&!c.aRendre(50.0,false));
    assert(c.aRendre(50.02,false));
    assert(c.geste(50.02)&&!c.actif());
    assert(c.prochain(55.,true,true)==-1);
    assert(!c.geste(55.));
    assert(c.prochain(59.99,true,true)==-1);
    assert(c.prochain(60.01,true,true)==4);
    assert(c.aRendre(60.02,true));
    assert(c.geste(60.02));
    assert(c.prochain(90.,false,true)==-1); // hors titre
    assert(c.prochain(95.01,true,false)==-1); // fenêtre inactive
    assert(c.prochain(100.02,true,true)==9);
    assert(c.geste(101.));
    assert(c.prochain(106.01,true,true)==14);
    assert(c.geste(107.));
    assert(c.prochain(112.01,true,true)==19);
    assert(c.geste(113.));
    assert(c.prochain(118.01,true,true)==0);
    puts("Démo Unreal : attente 5 s, arrêt 45 s ou fin, geste consommé, rotation 1/5/10/15/20.");
}
