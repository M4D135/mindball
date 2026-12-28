// La clé 11 du carnet ouvre un duel, y compris avec un ancien profil.
#pragma once
#include "../Rencontre.hpp"
namespace rencontre::automate {
inline void monter(Rencontre& r,const Monde& m){
    r.duel=true;
    detail::trip_defi_monter(r.cibles.data(),{11,r.rang,m.X,m.Y,m.rayon,0.f});
}
inline const Fiche fiche{{"DUEL", "DUEL", "DUELO"},true,55.f,4,0,monter,nullptr,nullptr};
}
