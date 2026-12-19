#pragma once
#include "RicocheyLevelData.h"
#include "GalerieVitree.hpp"
#include "SyncopeInfini.hpp"
#include <algorithm>
#include <array>
#include <cstdint>
#include <cmath>
#include <utility>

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

// Permutations par groupe de six. La dernière position est invariante
// pendant la correction du raccord : retrouver la précédente ne demande
// ni état partagé, ni récursion, y compris si l'on charge un secteur isolé.
inline std::array<int,6> ateliersBruts(uint64_t groupe,uint64_t graine){
    std::array<int,6> ordre{0,1,2,3,4,5};
    Tirage lot{graine^(0xbf5f45adb170d925ULL+groupe*0xc8429e1a16e9d8bdULL)};
    for(int i=5;i>0;--i)std::swap(ordre[i],ordre[lot.entier(i+1)]);
    return ordre;
}
inline int atelierDuSecteur(uint64_t index,uint64_t graine){
    const auto groupe=index/6;
    auto ordre=ateliersBruts(groupe,graine);
    if(groupe&&ordre[0]==ateliersBruts(groupe-1,graine).back()){
        Tirage raccord{graine^(0xd0715a619f64d707ULL+groupe*0x7a867d55dc26e40bULL)};
        std::swap(ordre[0],ordre[1+raccord.entier(4)]);
    }
    return ordre[index%6];
}

inline FRicocheyStageData secteur(uint64_t index,uint64_t graine=Graine,bool syncope=true){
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
    // La cadence des rencontres reste indépendante du décor retenu.
    const int rythme=(int(index%6)+2*int((index/6)%3)+lot.entier(6))%6;
    const int atelier=atelierDuSecteur(index,graine);
    Tirage r{graine+index*0xdecafbad13579bdfULL};
    const auto& a=ateliers[atelier];
    FRicocheyStageData s;
    s.Name=FString::Printf("DERIVE %llu / %s",static_cast<unsigned long long>(index+1),a.nom);
    s.Status="infini";
    s.Theme.GalerieAbyssale=galerievitree::bassin(index,graine);
    s.Theme.AtelierMagnetique=galerievitree::atelier(index,graine);
    s.Theme.ArcadeFantome=galerievitree::fantome(index,graine);
    s.Theme.AtelierMusical=atelier;
    const float h=a.ton+r.reel(-.19f,.19f);
    s.Theme.Hue=h-std::floor(h);
    s.Theme.Saturation=r.reel(.32f,.92f);s.Theme.ValueScale=r.reel(.34f,.74f);
    constexpr const char* murs[]={"brushed_steel","riveted_steel","obsidian_mirror"};
    constexpr const char* sols[]={"grid","checker","checker_grid"};
    constexpr const char* lumiere[]={"normal","bright","dark"};
    s.Theme.Wall=r.entier(3)==0?a.mur:murs[r.entier(3)];
    s.Theme.Floor=r.entier(3)==0?a.sol:sols[r.entier(3)];
    s.Theme.Light=lumiere[r.entier(3)];
    const int niveau=int(std::min<uint64_t>(index,45));
    const int rencontres=4+niveau/15+r.entier(3);
    const float espace=r.reel(760,1010);
    s.Span=2150.f+espace*rencontres;
    for(int k=0;k<rencontres;++k){
        const float z=1300.f+k*espace+r.reel(-125,125);
        const int motif=k==0?r.entier(2):k==rencontres-1?2+r.entier(2):(k+r.entier(4)+rythme)%4;
        if(motif<2){
            FRicocheyGateData cloison;
            cloison.Id=FString::Printf("derive-porte-%d",k);
            cloison.Color=a.couleur;cloison.Z=z;cloison.Thickness=r.reel(86,170);
            FRicocheyHoleData trou;
            // Une vraie ouverture centrale : rayon de bille plus marge Y
            // pour les deux orientations, même quand le trou coulisse.
            constexpr const char* formes[]={"rect","round","losange","triangle"};
            const int forme=r.entier(4);
            trou.Shape=formes[forme];
            trou.Width=forme<2?r.reel(558,675):r.reel(650,760);
            trou.Height=forme<2?r.reel(385,462):r.reel(447,502);
            trou.X=r.reel(-38,38);trou.Y=r.reel(-20,20);
            if(motif==1){
                trou.Mode="slider";trou.Axis=r.entier(2)?"x":"y";
                trou.Amplitude=(trou.Axis=="x")?r.reel(33,54):r.reel(17,29);
                trou.Period=r.reel(2.6f,4.7f);trou.Phase=r.reel(0,6.2831853f);
            }
            // Le triangle se resserre autour de son sommet. Le déplacement
            // est encore amplifié par le ratio paysage du moteur : conserver
            // un passage central, y compris au maximum du coulissement.
            if(forme==3){
                trou.X*=.45f;
                trou.Y*=.60f;
                trou.Amplitude*=.55f;
            }
            // Le premier obstacle enseigne l'alignement avant les écarts
            // du parcours. Les trois premiers secteurs gardent une fenêtre
            // de rattrapage autour de l'axe, y compris au sommet des triangles.
            if(index<3&&k==0){
                trou.Width=forme==3?865.f+.22f*(trou.Width-650.f):std::max(trou.Width,650.f);
                trou.Height=forme==3?555.f+.22f*(trou.Height-447.f):std::max(trou.Height,420.f);
                trou.X*=.35f;
                trou.Y*=.35f;
                trou.Amplitude*=forme==3?.22f:.42f;
            }
            if(k==0&&index%8==3){
                // Ascenseur : on translate réellement le panneau évidé,
                // sans changer l'aire du passage ni frôler le plafond.
                cloison.Id="derive-ascenseur";
                trou.Shape="rect";trou.Mode="slider";trou.Axis="y";
                trou.X*=.3f;trou.Y=0.f;
                trou.Width=std::clamp(trou.Width,596.f,650.f);trou.Height=306.f+.12f*trou.Height;
                trou.Amplitude=54.f+5.f*float(graine%17)/16.f;
                trou.Period=6.4f+.56f*float((graine>>8)%9)/8.f;
                trou.Phase=.3f+1.6f*float((graine>>16)%31)/30.f;
            }else if(k==0&&index%8==7){
                cloison.Id="derive-double-guillotine";
                trou.Shape="rect";trou.Mode="double_guillotine";trou.Axis="y";
                trou.X=trou.Y=0.f;trou.Amplitude=0.f;
                trou.Width=std::clamp(trou.Width,589.f,648.f);trou.Height=400.f+.10f*trou.Height;
                trou.Period=5.9f+.8f*float((graine>>24)%23)/22.f;
                trou.Phase=.4f+1.35f*float((graine>>32)%23)/22.f;
            }
            cloison.Holes.Add(trou);s.Gates.Add(cloison);
        }else{
            // Les formations se déplacent latéralement derrière les bords
            // balisés ; les collisions restent réelles pour une bille déviée.
            for(int rang=0;rang<(motif==2?2:4);++rang){
                const int signe=(rang%2)?1:-1;
                FRicocheyObstacleData o;
                o.Id=FString::Printf("derive-cargo-%d-%d",k,rang);
                constexpr const char* corps[]={"cylinder","box","sphere","cone","pyramid"};
                o.Shape=corps[r.entier(5)];o.Color=a.couleur;
                o.Angle=r.reel(-13,13);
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
    if(syncope)
        if(const int salle=salleSyncope(index,graine);salle>=0)
            return construireSyncope(std::move(s),salle,index,graine);
    return s;
}
}
