#pragma once
#include "RicocheyLevelData.h"
#include <algorithm>
#include <array>
#include <cstdint>

namespace infini {
// Grammaire du vaisseau, pas une permutation des 150 stages. Chaque élément
// réserve le même axe longitudinal : aucun tir, bonus ou timing n'est
// nécessaire pour que le vaisseau puisse sortir d'un secteur.
inline constexpr uint64_t Graine=0xa417c077b862905dULL;
struct Tirage {
    uint64_t x;
    uint64_t lire(){
        x+=0x9e3779b97f4a7c15ULL;
        uint64_t z=x;
        z=(z^(z>>30))*0xbf58476d1ce4e5b9ULL;
        z=(z^(z>>27))*0x94d049bb133111ebULL;
        return z^(z>>31);
    }
    int entier(int n){return int(lire()%unsigned(n));}
    float reel(float a,float b){return a+(b-a)*float(lire()>>40)*(1.f/16777216.f);}
};

inline FRicocheyStageData secteur(uint64_t index,uint64_t graine=Graine){
    struct Atelier {const char* nom;const char* mur;const char* sol;const char* couleur;float ton;};
    constexpr Atelier ateliers[]={
        {"QUAI NEON","brushed_steel","grid","69e2ff",.54f},
        {"DIODE","brushed_steel","checker","7dffca",.41f},
        {"CANAL CRT","obsidian_mirror","checker_grid","cc88ff",.78f},
        {"SALLE RELAIS","riveted_steel","grid","ffb36e",.075f},
        {"SILOS VECTORIELS","brushed_steel","checker_grid","fb71b2",.89f},
        {"HALO ORBITAL","obsidian_mirror","grid","edf480",.18f},
    };
    Tirage lot{graine};
    // Chaque groupe possède six ateliers distincts ; à la frontière le
    // premier atelier du groupe suivant diffère aussi du précédent.
    const int base=lot.entier(6);
    const int atelier=(int(index%6)+2*int((index/6)%3)+base)%6;
    Tirage r{graine+index*0xdecafbad13579bdfULL};
    const auto& a=ateliers[atelier];
    FRicocheyStageData s;
    s.Name=FString::Printf("DERIVE %llu / %s",static_cast<unsigned long long>(index+1),a.nom);
    s.Status="infini";
    s.Theme.Hue=a.ton;s.Theme.Saturation=.64f;s.Theme.Light=(atelier==0?"bright":"normal");
    s.Theme.Wall=a.mur;s.Theme.Floor=a.sol;
    const int niveau=int(std::min<uint64_t>(index,45));
    const int rencontres=4+niveau/15+r.entier(3);
    const float espace=r.reel(760,1010);
    s.Span=2150.f+espace*rencontres;
    for(int k=0;k<rencontres;++k){
        const float z=1300.f+k*espace+r.reel(-125,125);
        const int motif=k==0?r.entier(2):k==rencontres-1?2+r.entier(2):(k+r.entier(4)+atelier)%4;
        if(motif<2){
            FRicocheyGateData cloison;
            cloison.Id=FString::Printf("derive-porte-%d",k);
            cloison.Color=a.couleur;cloison.Z=z;cloison.Thickness=r.reel(86,170);
            FRicocheyHoleData trou;
            // Une vraie ouverture centrale : rayon de bille plus marge Y
            // pour les deux orientations, même quand le trou coulisse.
            trou.Shape=motif==0?"rect":"round";
            trou.Width=r.reel(558,675);trou.Height=r.reel(385,462);
            trou.X=r.reel(-47,47);trou.Y=r.reel(-28,28);
            if(motif==1){
                trou.Mode="slider";trou.Axis=r.entier(2)?"x":"y";
                trou.Amplitude=(trou.Axis=="x")?r.reel(35,68):r.reel(19,37);
                trou.Period=r.reel(2.6f,4.7f);trou.Phase=r.reel(0,6.2831853f);
            }
            cloison.Holes.Add(trou);s.Gates.Add(cloison);
        }else{
            // Les formations se déplacent latéralement derrière les bords
            // balisés ; les collisions restent réelles pour une bille déviée.
            for(int rang=0;rang<(motif==2?2:4);++rang){
                const int signe=(rang%2)?1:-1;
                FRicocheyObstacleData o;
                o.Id=FString::Printf("derive-cargo-%d-%d",k,rang);
                o.Shape=motif==2?"cylinder":"box";o.Color=a.couleur;
                o.Z=z+r.reel(-35,35)+(rang/2)*120;
                o.X=signe*r.reel(200,265);
                o.Y=(rang/2?1.f:-1.f)*r.reel(45,99);
                o.Width=r.reel(78,128);o.Height=r.reel(111,153);
                o.Depth=r.reel(45,106);o.bBreakable=true;o.HitPoints=motif==2?1:2;
                if(motif==3){
                    o.Mode="move_x";o.Amplitude=r.reel(16,44);o.Speed=r.reel(1.05f,2.1f);
                    o.Phase=r.reel(0,6.2831853f);
                }
                s.Obstacles.Add(o);
            }
        }
    }
    // Un ravitaillement régulier accessible sans lâcher la bille.
    if(index%3==0){
        FRicocheyPowerUpData colis;
        colis.Id="derive-ravitaillement";colis.Kind="life";colis.Z=935.f;
        s.PowerUps.Add(colis);
    }
    return s;
}
}
