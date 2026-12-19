#pragma once
#include "RepriseVoyage.hpp"

// Contrat de la variante QA Voyage. Aucune lecture des
// fichiers V1/V2 n'est remplacée par ce codec, aucun appel en production.
namespace voyage::loot {
inline constexpr std::string_view format="RICOCHEY-PRISME-LOOT/3\n";
inline constexpr std::string_view fichier="Voyage-Prisme-Loot3.sauve";
inline constexpr unsigned revision=1;
struct Point {
    voyage::Reprise reprise;
    std::uint64_t graine=0;
    unsigned plan=revision;
    bool operator==(const Point&)const=default;
};
inline std::optional<Point> nouvelle(bool choisie,bool repriseExistante,std::uint64_t graine){
    if(!choisie||repriseExistante)return {};
    return Point{{.bareme=2},graine};
}
inline std::string encoder(const Point& p){
    if(p.plan!=revision||p.reprise.bareme!=2||!p.reprise.valide())return {};
    const auto charge=voyage::encoder(p.reprise);
    return std::string(format)+std::to_string(p.plan)+","+std::to_string(p.graine)+"\n"+charge;
}
inline std::optional<Point> decoder(std::string_view s){
    if(s.size()>180||!s.starts_with(format))return {};
    s.remove_prefix(format.size());
    Point p;
    auto champ=[&](auto& n,char c){
        const auto i=s.find(c);if(i==s.npos||i==0)return false;
        const auto [fin,statut]=std::from_chars(s.data(),s.data()+i,n);
        if(statut!=std::errc{}||fin!=s.data()+i)return false;
        s.remove_prefix(i+1);return true;
    };
    if(!champ(p.plan,',')||p.plan!=revision||!champ(p.graine,'\n')||!s.starts_with(voyage::formatFerro))return {};
    const auto r=voyage::decoder(s);
    if(!r)return {};
    p.reprise=*r;
    return p;
}
}
