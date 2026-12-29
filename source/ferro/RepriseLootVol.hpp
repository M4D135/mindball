#pragma once
#include "RepriseVoyage.hpp"

// Format V3 indépendant de V1/V2. Le plan versionne uniquement la
// collecte ; la graine et le placement de la campagne ne changent pas.
namespace voyage::loot {
inline constexpr std::string_view format="MINDBALL-PRISME-LOOT/3\n";
inline constexpr std::string_view fichier="Voyage-Prisme-Loot3.sauve";
inline constexpr unsigned planBille=1;
inline constexpr unsigned planBilleEtRaquette=2;
inline constexpr unsigned revision=planBilleEtRaquette;
constexpr bool planConnu(unsigned plan){return plan==planBille||plan==planBilleEtRaquette;}
struct Point {
    voyage::Reprise reprise;
    std::uint64_t graine=0;
    unsigned plan=revision;
    bool operator==(const Point&)const=default;
};
constexpr bool autoriseRaquette(const Point& p){return p.plan==planBilleEtRaquette;}

inline std::optional<Point> nouvelle(bool choisie,bool repriseExistante,std::uint64_t graine){
    if(!choisie||repriseExistante)return {};
    return Point{{.bareme=2},graine};
}
extern "C" size_t trip_point_encoder(const Point&,char*);
extern "C" bool trip_point_decoder(const char*,size_t,Point&);
inline std::string encoder(const Point& p){
    char texte[180]{};
    const auto taille=trip_point_encoder(p,texte);
    return {texte,taille};
}
inline std::optional<Point> decoder(std::string_view s){
    Point valeur{};
    if(!trip_point_decoder(s.data(),s.size(),valeur))return {};
    return valeur;
}
}
