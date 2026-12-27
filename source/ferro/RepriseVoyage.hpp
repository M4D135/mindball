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
    bool valide() const {
        return (bareme==1||bareme==2)&&section>=0&&section<=sections&&polarite>=-1&&polarite<=1&&
               score>=0&&score<=100000000&&vies>=1&&vies<=9&&tick>=0&&tick<=1000000000;
    }
};
inline std::string encoder(const Reprise& p){
    if(!p.valide())return {};
    return std::string(p.bareme==2?formatFerro:format)+std::to_string(p.section)+","+
        std::to_string(p.polarite)+","+std::to_string(p.score)+","+
        std::to_string(p.vies)+","+std::to_string(p.tick)+","+
        (p.bouclier?"1\n":"0\n");
}
inline std::optional<Reprise> decoder(std::string_view s){
    if(s.size()>120)return {};
    const bool ferro=s.starts_with(formatFerro);
    if(!ferro&&!s.starts_with(format))return {};
    s.remove_prefix(ferro?formatFerro.size():format.size());
    const auto champ=[&](auto& valeur,char separateur){
        const auto n=s.find(separateur);
        if(n==s.npos||n==0)return false;
        const auto [fin,erreur]=std::from_chars(s.data(),s.data()+n,valeur);
        if(erreur!=std::errc{}||fin!=s.data()+n)return false;
        s.remove_prefix(n+1);return true;
    };
    Reprise r;r.bareme=ferro?2:1;int b=0;
    if(!champ(r.section,',')||!champ(r.polarite,',')||!champ(r.score,',')||
       !champ(r.vies,',')||!champ(r.tick,',')||!champ(b,'\n')||!s.empty()||
       (b!=0&&b!=1)||!r.valide())return {};
    r.bouclier=b==1;
    return r;
}
}
