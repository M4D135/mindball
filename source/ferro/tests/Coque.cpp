#include "Scene.hpp"
#include <cassert>
#include <cstdio>

using Mode=ERicocheyRunMode;
static Partie preparer(const FRicocheyStageData& section){
    Partie g;
    assert(g.demarrer(Mode::Episode1,0,1));
    g.fenetre(1100,690);
    g.sectionCoqueQA(section);
    return g;
}

int main(){
    FRicocheyStageData s;
    s.Span=8000;
    FRicocheyGateData cloison;cloison.Z=940;cloison.Thickness=115;
    s.Gates.Add(cloison);
    auto g=preparer(s);
    FRicocheyInputFrame in{};
    in.bPaddleAbsolute=true;in.bBoost=true;
    bool fissure=false;
    for(int k=0;k<470;++k){g.pas(in);fissure|=g.chocCoque()>.95f;}
    assert(fissure);
    assert(g.etat().Travel>850&&g.etat().Travel<940);
    assert(g.etat().Speed<.1&&g.vueSecurisee().z<940);
    assert(g.etat().Tick>200);
    printf("Cloison pleine : boost tenu, arrêt à %.1f devant %.1f.\n",g.etat().Travel,cloison.Z);
    auto colle=preparer(s);
    FRicocheyInputFrame ralenti{};ralenti.bAdvance=true;
    for(int i=0;i<60;++i)colle.pas(ralenti);
    colle.collerBilleQA();
    const double arret=colle.etat().Travel;
    for(int i=0;i<96;++i){colle.pas(in);assert(colle.etat().bBallStuck&&colle.etat().Travel==arret);}
    in.bLaunch=true;colle.pas(in);in.bLaunch=false;
    assert(!colle.etat().bBallStuck&&colle.etat().Travel==arret);
    colle.pas(in);assert(colle.etat().Travel>arret);
    puts("Bille collée : 96 pas de boost à vitesse nulle ; relance puis mouvement.");


    FRicocheyHoleData passage;
    passage.Shape="rect";passage.X=170;passage.Width=170;passage.Height=200;
    s.Gates[0].Holes.Add(passage);
    g=preparer(s);
    int entre=0;
    for(int k=0;k<650&&g.vueSecurisee().z<1180;++k){
        g.pas(in);
        const auto v=g.vueSecurisee();
        if(v.z>=940&&v.z<=1055){
            const auto o=FRicocheyLevelPack::EffectiveOpening(g.stage().Gates[0].Holes[0],g.temps(),g.monde());
            assert(FRicocheyLevelPack::OpeningAdmits(o,{v.x,v.y},17.f));
            ++entre;
        }
    }
    assert(g.vueSecurisee().z>=1180&&entre>2);
    printf("Porte décentrée : %d pas de caméra dans la vraie ouverture.\n",entre);

    s.Gates.Reset();
    FRicocheyObstacleData bloc;
    bloc.Z=920;bloc.Depth=110;bloc.Width=1600;bloc.Height=980;bloc.Shape="box";
    s.Obstacles.Add(bloc);
    g=preparer(s);
    for(int k=0;k<470;++k)g.pas(in);
    assert(g.etat().Travel>860&&g.etat().Travel<920&&g.etat().Speed<.1);
    assert(g.vueSecurisee().z<920);
    printf("Obstacle infranchissable : arrêt à %.1f devant %.1f.\n",g.etat().Travel,bloc.Z);

    s.Obstacles[0].Width=215;s.Obstacles[0].Height=258;
    g=preparer(s);
    entre=0;
    for(int k=0;k<650&&g.vueSecurisee().z<1180;++k){
        g.pas(in);
        const auto v=g.vueSecurisee();
        if(v.z>=920&&v.z<=1030){
            assert(!FRicocheyLevelPack::ObstacleContainsBall(g.stage().Obstacles[0],{v.x,v.y},g.temps(),g.monde(),17.f));
            ++entre;
        }
    }
    assert(entre>2&&g.vueSecurisee().z>=1180);
    printf("Obstacle contourné : %d pas à côté, jamais dans la matière.\n",entre);
}
