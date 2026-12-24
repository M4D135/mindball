#include "Partie.hpp"
#include "LootEnVol.hpp"
#include "Effets.hpp"
#include "ObjetsBonus.hpp"
#include <cassert>
#include <cstdio>

namespace {
using E=ERicocheySimEvent;
using Objet=FRicocheyPowerUpData;
constexpr auto rayon=FRicocheyOriginalArtSpec::BallGameplayRadius;
constexpr uint64 graineTemoin=0x5ba9df300001ULL;
int echecs=0;

FVector2D viser(const Partie& p,const Objet& v,double marge){
    const auto m=p.monde();
    return {v.X/(m.X-marge),-v.Y/(m.Y-marge)};
}
FRicocheyInputFrame viser(FVector2D pad){
    FRicocheyInputFrame in{};
    in.bPaddleAbsolute=true;
    in.PaddleX=pad.X;in.PaddleY=pad.Y;
    return in;
}
int prises(const Partie& p,const Objet& v){
    int n=0;
    for(const auto& evt:p.evenements())if(evt.Type==E::PowerUp){
        assert(evt.Aux==int(fx::Effets::typeCapsule(v.Kind)));
        ++n;
    }
    return n;
}

void essais(const Partie& depart,int i,bool raquette=true){
    const auto& v=depart.stage().PowerUps[i];
    const auto balle=viser(depart,v,rayon),pad=viser(depart,v,depart.demiRaquette());
    const FVector2D loin{v.X>0.?-.82:.82,v.Y>0.?.82:-.82};
    auto contact=[&](const char* nom,FVector2D b,FVector2D r,float recul,bool attendu){
        auto p=depart;
        p.poseQA(v.Z-recul,100,0,45.f);
        p.approcheRaquetteQA(b,r,41.f,1120.f);
        assert(!p.pris(i)&&p.etat().Score==0);
        for(int k=0;k<3;++k){
            p.pas(viser(r));
            if(p.pris(i)!=attendu||prises(p,v)!=int(attendu&&k==0)||p.etat().Score!=(attendu?10:0)){
                std::printf("ECHEC %s section %d %s %.2f %.2f %.2f pas %d pris=%d score=%d\n",
                    nom,p.etat().Stage+1,v.Id.c_str(),v.X,v.Y,v.Z,k,int(p.pris(i)),p.etat().Score);
                ++echecs;
                break;
            }
        }
    };
    // La bille avance de 9,33 cm. A 55 cm latéralement, son écart
    // passe de 57,28 à 55,40 cm et franchit le rayon 40 + 16 cm.
    // Les deux positions restent dans la zone libre de 68 cm.
    auto passage=balle;
    passage.X+=(v.X>0.?-55.:55.)/(depart.monde().X-rayon);
    contact("vol",passage,pad,57,true);
    // Trois essais au même instant initial. La bille est à 36 cm,
    // la raquette à 4,4 cm. Les deux contacts sont valides à t = 0.
    contact("bille",balle,loin,5,true);
    contact("raquette",loin,pad,5,raquette);
    contact("simultane",balle,pad,5,true);
    contact("manque",loin,loin,5,false);
}

// Les dispersions évitent les obstacles. Pour le témoin négatif seul,
// interposer une caisse sans toucher à l'objet ni à son emplacement.
void barriere(const Partie& depart){
    const auto& v=depart.stage().PowerUps[0];
    const auto balle=viser(depart,v,rayon),pad=viser(depart,v,depart.demiRaquette());
    const FVector2D autreCote{v.X>0.?-.95:.95,pad.Y};
    for(bool bloquer:{false,true}){
        FRicocheyObstacleData boite;
        boite.Id="barriere-qa";boite.Shape="box";boite.Kind="block";boite.Mode="fixed";
        boite.Depth=40;boite.Width=40;boite.Height=180;boite.Y=v.Y;
        {
            auto p=depart;
            auto s=p.stage();
            boite.Z=v.Z-20;boite.X=v.X+(v.X>0.?-180.f:180.f);
            if(bloquer)s.Obstacles.Add(boite);
            p.poseQA(v.Z-5,100,0,45.f);
            p.sectionCoqueQA(s);
            p.approcheRaquetteQA({.8,.8},autreCote,41.f,1120.f);
            p.pas(viser(pad));
            assert(p.pris(0)==!bloquer&&prises(p,v)==int(!bloquer));
        }
        {
            auto p=depart;
            auto s=p.stage();
            boite.Z=v.Z-120;boite.X=v.X;boite.Width=160;
            if(bloquer)s.Obstacles.Add(boite);
            p.poseQA(v.Z-230,100,0,45.f);
            p.sectionCoqueQA(s);
            p.approcheRaquetteQA(balle,pad,41.f,1120.f);
            int n=0;bool impact=false;
            for(int k=0;k<16;++k){
                p.pas(viser(pad));
                for(const auto& evt:p.evenements())impact|=evt.Type==E::ObstacleHit;
                n+=prises(p,v);
            }
            assert(impact==bloquer&&p.pris(0)==!bloquer&&n==int(!bloquer));
        }
    }
    std::puts("Caisse témoin en section 2, trajet libre puis bloqué, raquette et bille.");
}

void ancienPlan(const Partie& depart){
    auto point=*depart.pointVoyageLoot();
    point.plan=voyage::loot::planBille;
    Partie ancien{ERicocheyBareme::Ferro};
    assert(ancien.reprendreVoyageLoot(point)&&ancien.lootEnVol()&&!ancien.collecteRaquette());
    ancien.fenetre(1100,690);
    const auto& a=depart.stage().PowerUps[0];
    const auto& b=ancien.stage().PowerUps[0];
    assert(a.Id==b.Id&&a.X==b.X&&a.Y==b.Y&&a.Z==b.Z);
    essais(ancien,0,false);
    std::puts("Reprise plan 1, même objet, collecte par bille seule.");
}
}

int main(){
    for(uint64 graine:{graineTemoin,uint64(314)})for(int w:{1100,440}){
        int n=0,sections=0;
        unsigned formes=0,quadrants=0;
        for(int s=0;s<voyage::sections;++s){
            Partie p{ERicocheyBareme::Ferro};
            const voyage::loot::Point point{{.section=s,.bareme=2},graine};
            assert(p.reprendreVoyageLoot(point)&&p.pointVoyageLoot()==point);
            p.fenetre(w,690);
            if(!p.lootEnVol())continue;
            assert(p.collecteRaquette());
            if(s==1&&w==1100&&graine==graineTemoin){
                assert(!p.stage().PowerUps.IsEmpty());
                barriere(p);
                ancienPlan(p);
            }
            sections+=!p.stage().PowerUps.IsEmpty();
            for(int i=0;i<p.stage().PowerUps.Num();++i){
                const auto& v=p.stage().PowerUps[i];
                assert(lootvol::emplacementLibre(p.stage(),{v.X,v.Y,v.Z}));
                const auto type=fx::Effets::typeCapsule(v.Kind);
                const bool capsule=fx::Effets::profilCapsule(type).capsule;
                const auto d=loot::dessin(type,capsule),ancien=loot::dessinV37(type,capsule);
                assert(d.x>0&&d.y>0&&d.z>0&&d.x<ancien.x&&d.y<ancien.y&&d.z<ancien.z);
                formes|=1u<<d.forme;
                quadrants|=1u<<((v.X>0)+2*(v.Y>0));
                essais(p,i);
                ++n;
            }
        }
        assert(n==317&&sections==148);
        assert(formes==(1u<<loot::Nombre)-1&&quadrants==15);
        std::printf("Voyage %llu %dx690, %d sections, %d objets, %d silhouettes.\n",
                    static_cast<unsigned long long>(graine),w,sections,n,int(loot::Nombre));
    }
    std::printf("PrisesVisions %d echec(s)\n",echecs);
    return echecs!=0;
}
