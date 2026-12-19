#pragma once
#include "HorlogeMusique.hpp"
#include <cstdint>

namespace musique {
// Trois morceaux originaux en plus du fond de menu. Formes différentes
// (basse, ligne haute, batterie et timbre), même grille pour les fondus.
enum class Morceau : unsigned { Fond, Bande, Cathode, Orbite };
constexpr int partitions=3;
constexpr Morceau morceau(Cue cue){
    switch(cue){
        case Cue::Silence:return Morceau::Fond;
        case Cue::CanalCRT: case Cue::Silos: case Cue::Essaim: case Cue::Inversion:
        case Cue::Duel: case Cue::Reacteur: case Cue::RelaisTransmission:return Morceau::Cathode;
        case Cue::Halo: case Cue::Horizon: case Cue::Arrivee: case Cue::Observatoire:
        case Cue::Delivrance: case Cue::Azur:return Morceau::Orbite;
        default:return Morceau::Bande;
    }
}
constexpr unsigned bitMorceau(Morceau m){return 1u<<unsigned(m);}
constexpr int piste(Morceau m){return int(m)-1;}

struct Stereo {float l=0,r=0;};
inline float grain(unsigned echantillon){
    auto n=(echantillon+1u)*0x45d9f3bu;n=(n^(n>>16))*0x45d9f3bu;
    return float(int((n^(n>>16))&65535u)-32768)*(1.f/32768.f);
}
inline float enveloppe(float p,float relache){
    return lisse(p*.16f*60.f)*lisse((1.f-p)*relache);
}
inline Stereo synthese(Morceau m,int mesure,int echantillon,int duree,int frequence,
                      const std::array<float,4>& accord){
    const int style=piste(m);
    if(style<0||style>=partitions||duree<16||frequence<=0)return {};
    const auto g=subdivision(echantillon,duree);
    if(!g.longueur)return {};
    const float p=float(g.local)/float(g.longueur-1);
    const float t=float(g.local)/frequence;
    constexpr int basses[partitions][16]={
        {0,-1,0,2, 0,-1,3,-1, 0,2,-1,0, 0,-1,1,-1},
        {0,0,-1,2, -1,0,1,-1, 0,-1,0,3, 0,0,-1,2},
        {0,-1,-1,-1, 2,-1,-1,-1, 0,-1,-1,-1, 3,-1,-1,-1},
    };
    constexpr int themes[partitions][2][16]={
        {{-1,-1,0,-1, 2,-1,-1,3, -1,-1,2,-1, 1,-1,0,-1},
         {-1,3,-1,-1, 2,-1,1,-1, -1,3,-1,-1, 1,-1,-1,0}},
        {{0,2,3,-1, 2,1,-1,3, 0,-1,1,2, -1,3,2,-1},
         {3,-1,2,0, -1,1,2,-1, 3,2,-1,3, 0,-1,1,2}},
        {{-1,2,-1,-1, -1,-1,3,-1, -1,-1,1,-1, -1,-1,0,-1},
         {-1,-1,3,-1, -1,-1,2,-1, -1,0,-1,-1, -1,-1,1,-1}},
    };
    constexpr unsigned kicks[]{0x1111u,0x2141u,0x0101u};
    constexpr unsigned snares[]{0x1010u,0x1080u,0x1000u};
    constexpr unsigned hats[]{0x5555u,0xaaaaU,0x0444u};
    const int slot=g.index;
    const unsigned bit=1u<<slot;
    const int b=basses[style][slot], n=themes[style][(mesure>>1)&1][slot];
    const float basse=b<0?0.f:.20f*enveloppe(p,style==1?3.8f:2.5f)
        *tonalite(t*accord[b]*.25f,style==1?.33f:.15f);
    const float f=n<0?0.f:accord[n]*(style==1?2.f:1.f);
    const float n0=n<0?0.f:enveloppe(p,2.1f)*.12f*tonalite(t*f,style==1?.75f:style==2?.04f:.25f);
    const float halo=style==2?.105f*lisse(p*3.f)*lisse((1.f-p)*2.1f)*
        (.6f*tonalite(t*accord[0]*.5f,.03f)+.4f*tonalite(t*accord[2]*.5f,.03f)):0.f;
    float percussions=0;
    if(kicks[style]&bit){
        const float chute=1.f-p;
        percussions+=.23f*lisse(p*42.f)*chute*chute*
            tonalite(t*(51.f+43.f*chute),.06f);
    }
    const unsigned hasard=unsigned(echantillon)+unsigned(mesure)*6211u;
    if(snares[style]&bit)
        percussions+=.116f*enveloppe(p,4.f)*(1.f-p)*(1.f-p)*grain(hasard);
    if(hats[style]&bit)
        percussions+=.031f*enveloppe(p,4.f)*(1.f-p)*(grain(hasard)-grain(hasard+1u))*.5f;
    const float base=basse+percussions+halo;
    return {base+n0*(slot&1?.88f:.63f),base+n0*(slot&1?.63f:.88f)};
}
}
