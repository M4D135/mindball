// Le onzième emplacement garde sa clé de carnet et sa place dans le parcours.
#pragma once
#include "../Rencontre.hpp"
namespace rencontre::flipper {
inline void monter(Rencontre& r,const Monde& m){
    auto& tete=r.cibles[0];
    tete.genre=1;tete.z=600.f;tete.lx=189.f;tete.ly=156.f;tete.lz=108.f;
    r.duel=true;
    detail::trip_defi_monter(r.cibles.data(),{11,r.rang,m.X,m.Y,m.rayon,0.f});
}
inline const Fiche fiche{{"DUEL", "DUEL", "DUELO"},true,55.f,4,0,monter,nullptr,nullptr};
}
