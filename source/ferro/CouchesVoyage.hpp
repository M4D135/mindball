#pragma once
#include "Son.hpp"
#include "PartitionArcade.hpp"

namespace son::detail {

// Quatre voix en contrepoint des partitions du Voyage. Toutes suivent
// l'accord et la grille de la mesure consommée, sans horloge supplémentaire.
// Le silence aux deux extrémités de chaque croche permet de changer de
// combinaison en cours de mesure sans couper une note.
inline musique::Stereo jouerCouches(unsigned masque,int mesure,int index,int longueur,
                                     musique::Grille g,const std::array<float,4>& accord){
    using musique::lisse;
    using musique::tonalite;
    const int croche=g.index/2;
    const int debut=(croche*longueur+7)/8,fin=((croche+1)*longueur+7)/8;
    const float t=float(index-debut)/frequence,reste=float(fin-1-index)/frequence;
    const float s=float(g.local)/frequence,queue=float(g.longueur-1-g.local)/frequence;
    musique::Stereo voix{};
    if(masque&Calme){
        // Deux voicings alternés, notes longues derrière la ligne de tête.
        constexpr int renversements[2][8]={{0,2,1,-1,3,2,-1,1},{2,-1,3,1,2,-1,1,0}};
        const int n=renversements[mesure&1][croche];
        if(n>=0){
            const float souffle=.061f*lisse(t/.052f)*lisse(reste/.096f);
            const float a=tonalite(t*accord[n]*.25f,0.f);
            const float b=tonalite(t*accord[(n+2)%4]*.50f,0.f);
            voix.l+=souffle*(.74f*a+.26f*b);
            voix.r+=souffle*(.45f*a+.55f*b);
        }
    }
    if(masque&Poussee){
        // Basse en doubles croches, décalée de deux cases à la réponse.
        constexpr int marche[16]={0,2,-1,0, 3,0,1,-1, 0,-1,2,1, 0,3,-1,2};
        const int n=marche[(g.index+2*(mesure&1))%16];
        if(n>=0){
            const float pulse=.112f*lisse(s/.007f)*lisse(queue/.078f);
            const float grave=tonalite(s*accord[n]*.125f,.06f);
            const float trait=tonalite(s*accord[n]*.5f,.28f)*lisse(queue/.10f);
            voix.l+=pulse*(.80f*grave+.20f*trait);
            voix.r+=pulse*(.80f*grave+.14f*trait);
        }
    }
    if(masque&Capsule){
        // Réponse claire en éventail sur les deux canaux.
        constexpr int arp[8]={0,2,3,1,2,1,3,0};
        const float h=s*accord[arp[g.index%8]]*(g.index&1?1.f:2.f);
        const float cloche=.083f*lisse(s/.008f)*lisse(queue/.10f)*
            (.75f*tonalite(h,0.f)+.25f*tonalite(2.f*h,.13f));
        voix.l+=cloche*(g.index&1?.42f:1.f);
        voix.r+=cloche*(g.index&1?1.f:.42f);
    }
    if(masque&Objectif){
        // Ostinato en 3+3+2, soutenu par un coup grave aux points d'appui.
        constexpr int appel[8]={0,-1,3,2,-1,3,1,-1};
        const int n=appel[croche];
        if(n>=0){
            const float impact=(croche==0||croche==3||croche==6)?
                .086f*lisse(t/.005f)*lisse(reste/.18f)*tonalite(t*(54.f+32.f*reste),.03f):0.f;
            const float reponse=.058f*lisse(t/.018f)*lisse(reste/.16f)*tonalite(t*accord[n]*.5f,.14f);
            voix.l+=impact+.70f*reponse;
            voix.r+=impact+reponse;
        }
    }
    return voix;
}
}
