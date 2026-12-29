#pragma once
#include <charconv>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace voyage {
inline constexpr int sections=160;
inline constexpr std::string_view format="MINDBALL-PRISME/1\n", formatFerro="MINDBALL-PRISME/2\n";

// Sauvegarde du sas d'entrée : jamais un état de collision en plein vol.
// Les effets temporaires de gélule expirent ; le bouclier durable est conservé.
struct Reprise {
    int section=0,polarite=0,score=0,vies=5;
    std::int64_t tick=0;
    bool bouclier=false;
    int bareme=1;
    bool operator==(const Reprise&) const=default;
    bool terminee() const{return section==sections;}
    bool valide() const;
};

extern "C" bool trip_reprise_valide(const Reprise&);
inline bool Reprise::valide() const { return trip_reprise_valide(*this); }
extern "C" size_t trip_reprise_encoder(const Reprise&,char*);
extern "C" bool trip_reprise_decoder(const char*,size_t,Reprise&);
inline std::string encoder(const Reprise& p){
    char texte[180]{};
    const auto taille=trip_reprise_encoder(p,texte);
    return {texte,taille};
}
inline std::optional<Reprise> decoder(std::string_view s){
    Reprise valeur{};
    if(!trip_reprise_decoder(s.data(),s.size(),valeur))return {};
    return valeur;
}
}
