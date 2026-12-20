#pragma once
#include "VolumeCouloir.hpp"
#include <chrono>
#include <cstdio>
#include <cstdlib>

namespace virageslocal {
using Horloge=std::chrono::steady_clock;
inline double ms(Horloge::time_point t){
    return std::chrono::duration<double,std::milli>(Horloge::now()-t).count();
}
inline bool mesures(){
    static const bool actif=std::getenv("RICOCHEY_QA_CADENCE")!=nullptr;
    return actif;
}
inline bool cache(){
    static const bool actif=!std::getenv("RICOCHEY_QA_SANS_CACHE");
    return actif;
}
// Uniquement le parcours combiné 414 × 260 avec ascenseur en position 0.
// Aucun pointeur vers le défi, aucune position mobile ni état de simulation.
struct Fixe {
    std::array<std::vector<volumecouloir::Sommet>,4> parois;
    std::array<std::vector<portes::Sommet>,std::size(volumecouloir::portesBanc)+1> sas;
    Fixe(){
        using namespace volumecouloir;
        const PoseBanc p(414,260,DirectionBanc::combine);
        parois=peau(p,414,260,coupesBanc());
        for(std::size_t i=1;i<std::size(portesBanc);++i)
            sas[i]=porte(p,414,260,float(epaisseurBanc),portesBanc[i],ouvertureBanc(i,414,260));
        sas.back()=porte(p,414,260,float(epaisseurBanc),finBanc-epaisseurBanc,{});
    }
};
inline const Fixe& fixe(){static const Fixe geometrie;return geometrie;}
inline void preparer(){
    const auto t=Horloge::now();
    if(cache())(void)fixe();
    if(mesures())std::printf("PROFIL cache %d preparation %.6f\n",int(cache()),ms(t));
}
}
