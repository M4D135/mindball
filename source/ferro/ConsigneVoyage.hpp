#pragma once
#include <algorithm>
#include <cstdint>

namespace consignevoyage {
enum class Phase { Normale, Viser, Renvoyer, SasInitial, Avancer, Relancer,
                   Duel, SasBossOuvre, MurBriques, Breche };
struct Etat {
    bool billeCollee=false, premierSas=false, sasInitialOuvert=false,
         boss=false, sasBossPassable=false;
    int cibles=0, volies=0, requis=0;
    bool cloisonBriques=false, breche=false;
};
inline Phase lire(Etat e){
    if(e.billeCollee)return Phase::Relancer;
    if(e.boss){
        if(e.sasBossPassable)return Phase::Avancer;
        return e.cibles<e.requis?Phase::Duel:Phase::SasBossOuvre;
    }
    if(e.cloisonBriques)return e.breche?Phase::Breche:Phase::MurBriques;
    if(!e.premierSas)return Phase::Normale;
    if(e.sasInitialOuvert)return Phase::Avancer;
    if(e.cibles>=6)return Phase::SasInitial;
    return e.volies==0?Phase::Viser:Phase::Renvoyer;
}
// Horloge du jeu, indépendante de la fréquence de rendu. Redessiner,
// mettre en pause et reprendre ne relancent pas un conseil expiré.
struct Rappel {
    int section=-1, code=-1;
    std::int64_t vu=-1, debut=0;
    float lire(int s,int c,std::int64_t tick,bool confort){
        if(section!=s||code!=c||tick<vu){section=s;code=c;debut=tick;}
        vu=tick;
        if(!c)return 0.f;
        const auto age=tick-debut;
        const auto entre=confort?1.f:std::clamp(float(age)/28.f,0.f,1.f);
        return entre*std::clamp(float(530-age)/96.f,0.f,1.f);
    }
};
}
