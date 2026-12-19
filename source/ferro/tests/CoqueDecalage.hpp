#pragma once
#include "Partie.hpp"
#include <cassert>
#include <cstdio>
#include <array>
#include <algorithm>

namespace coquetest {
template<class Dessiner> bool verifier(Partie& p,Dessiner dessiner){
    using E=ERicocheySimEvent;
    for(const auto dims:{FVector2D(1100,690),FVector2D(440,680)}){
        if(!p.demarrer(ERicocheyRunMode::Episode1,0,1))return false;
        p.fenetre(dims.X,dims.Y);
        FRicocheyStageData s; s.Span=8000;
        FRicocheyGateData g;g.Z=1500;g.Thickness=110;
        FRicocheyHoleData h;h.X=170;h.Width=160;h.Height=200;g.Holes.Add(h);
        s.Gates.Add(g);
        FRicocheyObstacleData b;b.Z=1350;b.Depth=100;b.Width=160;b.Height=350;b.X=175;
        s.Obstacles.Add(b);
        p.sectionCoqueQA(s);
        int traverses=0,plans=0,rebonds=0,relances=0;
        uint64 empreinte=0;
        std::array<Partie::PointVue,2> dernier{p.vueSecurisee(),p.vueSecurisee(true)};
        for(int tick=0;tick<640&&p.vueSecurisee().z<1760.;++tick){
            const auto avant=p.etat();
            auto i=p.pilote(); i.bAdvance=true;i.bBoost=true;
            if(avant.bBallStuck){i.bBoost=true;i.bLaunch=true;}
            p.pas(i);
            empreinte=empreinte*1315423911ULL+p.trajectoireQA();
            relances+=avant.bBallStuck&&!p.etat().bBallStuck;
            for(const auto& evt:p.evenements())rebonds+=evt.Type==E::GateHit||evt.Type==E::ObstacleHit||evt.Type==E::PaddleCatch;
            for(bool confort:{false,true}){
                const auto v=p.vueSecurisee(confort);
                bool dans=false;
                const auto a=dernier[confort];dernier[confort]=v;
                for(int sample=1;sample<=8;++sample){
                    const double f=sample/8.;
                    const double z=std::lerp(a.z,v.z,f);
                    if(z>=b.Z-17.&&z<=b.Z+b.Depth+17.)
                        dans|=FRicocheyLevelPack::ObstacleContainsBall(b,
                            {std::lerp(a.x,v.x,f),std::lerp(a.y,v.y,f)},p.temps(),p.monde(),17.f);
                }
                {
                    if(dans&&traverses==0)printf("TRAVERSÉE : %.0fx%.0f confort=%d tick=%d, vue x%.2f y%.2f z%.2f.\n",
                        dims.X,dims.Y,int(confort),tick,v.x,v.y,v.z);
                    traverses+=dans;
                }
                if(v.z>=g.Z&&v.z<=g.Z+g.Thickness){
                    const auto o=FRicocheyLevelPack::EffectiveOpening(h,p.temps(),p.monde());
                    if(!FRicocheyLevelPack::OpeningAdmits(o,{v.x,v.y},17.f))return false;
                    if(plans<6&&!dessiner(dims,confort,v,plans))return false;
                    ++plans;
                }
            }
        }
        printf("Coque %.0fx%.0f : %d contacts ; %d images dans la vraie ouverture ; %d traversées obstacle ; %d relances ; trace %016llx, score %d.\n",
            dims.X,dims.Y,rebonds,plans,traverses,relances,static_cast<unsigned long long>(empreinte),p.etat().Score);
        if(plans<=0||rebonds<=0)return false;
#if !defined(TEMOIN_COQUE_CHEAT)
        if(traverses!=0)return false;
#else
        if(traverses<=0)return false;
#endif
    }
    return true;
}
}
