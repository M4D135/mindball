#include "Portes.hpp"
#include "PiloteRust.hpp"

extern "C" void ricochey_maillage_porte(float,float,float,const PiloteRust::Trou*,size_t,
    void*,void(*)(void*,const portes::Sommet*,size_t));
static_assert(sizeof(PiloteRust::Trou)==48 && alignof(portes::Sommet)==16);

std::vector<portes::Sommet> portes::maillage(float hX,float hY,float epaisseur,const TArray<FRicocheyHoleData>& ouvertures){
    std::vector<PiloteRust::Trou> trous;
    trous.reserve(ouvertures.Num());
    for(const auto& h:ouvertures){
        auto t=PiloteRust::lire(h);
        // Ces alias du maillage ne modifient pas les règles de collision.
        if(PiloteRust::est(h.Shape,"circle")||PiloteRust::est(h.Shape,"ellipse")) t.forme=1;
        trous.push_back(t);
    }
    std::vector<Sommet> resultat;
    ricochey_maillage_porte(hX,hY,epaisseur,trous.data(),trous.size(),&resultat,
        [](void* cible,const Sommet* p,size_t n) noexcept {
            static_cast<std::vector<Sommet>*>(cible)->assign(p,p+n);
        });
    return resultat;
}
