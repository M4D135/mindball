#pragma once
#include <algorithm>
#include <array>
#include <cmath>

namespace son::detail {
enum class Spectre:unsigned { Verre, Etirement, Repli, Traine, Prisme, Jumeau, RealiteRouge, RealiteBleue, Brume, Sillage, TroisEchos, Expansion };

// Le seul propriétaire du filtre et de la mémoire de retard est le fil audio.
struct MemoireFiltre {
    unsigned index=0, decompte=0;
    float fondu=0, phase=0, secours=0, transitoire=0;
    float courant[7]{}, stereo[10]{};
};
struct StereoSon {float gauche, droite;};
struct EntreeMirage {
    StereoSon sec, jeu;
    float intention;
    int hz;
    unsigned texture;
    float tempo, periode;
    unsigned renforce;
};
using HistoriqueSon = StereoSon[65536];
static_assert(sizeof(MemoireFiltre)==92 && sizeof(EntreeMirage)==40);
extern "C" StereoSon ricochey_mirage(MemoireFiltre*, HistoriqueSon*, EntreeMirage);
extern "C" float ricochey_limiteur(float);
struct MirageSon {
    using Stereo=StereoSon;
    static constexpr unsigned Taille=65536, Masque=Taille-1;
    MemoireFiltre etat{};
    HistoriqueSon historique{};
    Stereo pas(Stereo sec,float intention,int hz,Spectre texture=Spectre::Verre,
               float tempo=-1.f,float periode=.49f,float jeuGauche=0.f,float jeuDroite=0.f){
#if defined(RICOCHEY_QA_RADIO_TEMOIN)
        constexpr unsigned renforce=0;
#else
        constexpr unsigned renforce=1;
#endif
        return ricochey_mirage(&etat,&historique,{sec,{jeuGauche,jeuDroite},intention,hz,
                               unsigned(texture),tempo,periode,renforce});
    }
};
}
