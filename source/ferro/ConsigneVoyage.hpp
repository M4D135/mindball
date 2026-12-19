#pragma once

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
}
