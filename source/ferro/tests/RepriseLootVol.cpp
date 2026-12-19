#include "RepriseLootVol.hpp"
#include "LootEnVol.hpp"
#include <cassert>
#include <limits>
#include <cstdio>
int main(){
    using namespace voyage::loot;
    assert(!nouvelle(false,false,1)&&!nouvelle(true,true,1));
    for(auto g:{std::uint64_t(0),std::numeric_limits<std::uint64_t>::max()}){
        auto p=nouvelle(true,false,g);assert(p&&p->plan==planBilleEtRaquette&&autoriseRaquette(*p));
        p->reprise.section=42;p->reprise.score=98765;p->reprise.tick=10000;
        auto charge=encoder(*p);
        assert(!voyage::decoder(charge)&&decoder(charge)==p);
        assert(!decoder(voyage::encoder({.bareme=1}))&&!decoder(voyage::encoder({.bareme=2})));
        assert(!decoder(charge+"x"));
        auto revisionFuture=charge;revisionFuture[format.size()]='3';
        assert(!decoder(revisionFuture));
        auto plan1=*p;plan1.plan=planBille;
        auto ancienne=charge;ancienne[format.size()]='1';
        assert(encoder(plan1)==ancienne&&decoder(ancienne)==plan1&&!autoriseRaquette(plan1));
        // Qualification du couple graine/indice du générateur actuellement
        // expérimenté ; ce n'est pas encore la fabrique de campagne.
        auto avant=infini::secteur(p->reprise.section,p->graine);
        lootvol::placer(avant,p->graine,p->reprise.section);
        auto relu=decoder(charge);assert(relu);
        auto apres=infini::secteur(relu->reprise.section,relu->graine);
        lootvol::placer(apres,relu->graine,relu->reprise.section);
        assert(avant.PowerUps.Num()==apres.PowerUps.Num()&&avant.PowerUps.Num()>0);
        for(int i=0;i<avant.PowerUps.Num();++i){
            const auto& a=avant.PowerUps[i];const auto& b=apres.PowerUps[i];
            assert(a.X==b.X&&a.Y==b.Y&&a.Z==b.Z);
        }
    }
    puts("V3 isolé : ancien point non migré, graine entière reproduite, mêmes positions, révision inconnue refusée.");
}
