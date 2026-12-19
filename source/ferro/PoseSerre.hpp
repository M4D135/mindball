#pragma once
#include "Scene.hpp"
#include <cstdio>

namespace poseserre {
// Paramètres communs à Metal et Direct3D, sans pilote ni temps réel. Le gel
// explicite n'est accessible que dans le chemin de qualification.
inline constexpr unsigned Largeur=1100,Hauteur=690;
#if defined(RICOCHEY_QA) && RICOCHEY_QA
inline bool ouvrir(Partie& partie) {
    if(!partie.demarrerVoyage(3,-1)||partie.stage().Status!="serre-voyage")return false;
    partie.fenetre(Largeur,Hauteur);partie.poseQA(900,1250,1000,139);
    return true;
}
inline void rapport(const Partie& partie,const scene::Scene& s){
    unsigned arbres=0,fougeres=0;
    for(const auto& o:s.objets){
        arbres+=unsigned(o.forme==scene::ArbreSerre);
        fougeres+=unsigned(o.forme==scene::FougereSerre);
    }
    const auto& c=s.vue;
    std::printf("POSE SERRE : %u x %u ; section %d ; distance %.3f ; oeil %.3f %.3f %.3f ; objets %zu ; arbres %u ; fougeres %u\n",
       Largeur,Hauteur,partie.etat().Stage,partie.etat().Travel,c.oeil.x,c.oeil.y,c.oeil.z,s.objets.size(),arbres,fougeres);
}
#endif
}
