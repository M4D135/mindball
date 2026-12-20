#include "Scene.hpp"
#include "ReliefSolide.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>

#if !defined(RICOCHEY_QA) || defined(NDEBUG)
#error Ce test demande le moteur QA avec assertions actives.
#endif

namespace {
void verifierMaillage(){
    struct Sommet {scene::V p,n;};
    const scene::V n{0,0,-1};
    const Sommet face[]={{{-.5f,-.5f,-.5f},n},{{-.5f,.5f,-.5f},n},{{.5f,.5f,-.5f},n}};
    const auto v=reliefsolide::densifier(face,3);
    assert(v.size()>3&&v.size()%3==0);
    float aire=0;
    for(size_t i=0;i<v.size();i+=3){
        const auto a=v[i].p,b=v[i+1].p,c=v[i+2].p;
        const float doubleAire=(b.y-a.y)*(c.x-a.x)-(b.x-a.x)*(c.y-a.y);
        assert(doubleAire>0);
        aire+=doubleAire*.5f;
        for(int j=0;j<3;++j){
            const auto p=v[i+j].p,q=v[i+(j+1)%3].p;
            assert(p.z==-.5f&&v[i+j].n.z==-1.f);
            assert(std::hypot(p.x-q.x,p.y-q.y)<=.080001f);
        }
    }
    assert(std::abs(aire-.5f)<1e-6f);
}

void verifierPose(const Partie& jeu,const fx::Effets& trace,fx::V p){
    const auto cle=jeu.trajectoireQA();
    const auto sauvegarde=jeu.sauvegardeVoyage();
    const auto& fronts=trace.fronts;
    assert(std::count_if(fronts.begin(),fronts.end(),[](auto f){return f.age==0;})==1);
    const int indice=fronts[0].age==0?0:1;
    const auto o=fronts[indice].origine;
    assert(std::hypot(o.x-p.x,o.y-p.y,o.z-p.z)<.001f);
    auto seul=trace;
    seul.fronts[1-indice]={};
    seul.amorcerOnde(p);
    assert(seul.fronts[1-indice].age==1.f);
    for(const int ms:{0,60,140,260,450,1000,1200}){
        auto actif=seul;
        actif.avancer(ms*.001f,false);
        auto temoin=actif;
        temoin.fronts={};
        scene::Scene a,b;
        a.construire(jeu,1100,690,false,false,&actif);
        b.construire(jeu,1100,690,false,false,&temoin);
        assert(std::memcmp(&a.vue,&b.vue,sizeof(a.vue))==0);
        assert(a.objets.size()==b.objets.size()&&a.portes.size()==b.portes.size());
        int billes=0;
        for(size_t j=0;j<a.objets.size();++j){
            const auto& x=a.objets[j];
            const auto& y=b.objets[j];
            assert(x.forme==y.forme&&x.secteur==y.secteur&&x.porte==y.porte);
            assert(std::memcmp(&x.pose,&y.pose,sizeof(x.pose))==0);
            if(int(x.pose.centre.w)==scene::Chrome)++billes;
            if(int(x.pose.centre.w)==scene::Etincelle){
                const auto t=x.pose.teinte;
                assert(std::max({t.x,t.y,t.z})<=1.331f);
            }
        }
        assert(billes>0);
        const auto& r=a.reflet;
        assert((r.onde.w>0)+(r.ondeBis.w>0)==int(ms<1180));
        assert(b.reflet.onde.w==0&&b.reflet.ondeBis.w==0);
        actif.avancer(.01f,true);
        actif.avancer(.01f,false);
        assert(actif.onde(false).w==0&&actif.onde(false,1).w==0);
    }
    assert(jeu.trajectoireQA()==cle&&jeu.sauvegardeVoyage()==sauvegarde);
    std::printf("S%d T%lld origine unique %.3f %.3f %.3f cm, 7 poses, caméra et bille stables\n",
                jeu.etat().Stage+1,(long long)jeu.etat().Tick,p.x,p.y,p.z);
}
}

int main(){
    verifierMaillage();
    FRicocheyObstacleData b;
    b.Angle=90;b.Width=100;b.Height=200;
    auto bord=fx::Effets::surObstacle({130,80,900},b,{20,10});
    assert(std::abs(bord.x-120)<.001f&&std::abs(bord.y-60)<.001f&&bord.z==900);
    b.Shape="cylinder";
    bord=fx::Effets::surObstacle({130,80,900},b,{20,10});
    assert(std::abs(std::hypot((bord.x-20)/100,(bord.y-10)/50)-1.f)<.001f);
    FRicocheySimEventRecord coin{};
    coin.Aux=3;
    coin.Ball={.9,.9};
    const FVector2D monde{402,260};
    const auto centre=fx::Effets::position(coin.Ball,coin.Depth,monde);
    const auto contact=fx::Effets::impactParoi(coin,0,monde);
    assert(std::abs(std::hypot(contact.x-centre.x,contact.y-centre.y)-FRicocheyOriginalArtSpec::BallGameplayRadius)<.001f);
    Partie jeu{ERicocheyBareme::Ferro};
    jeu.fenetre(1100,690);
    assert(jeu.demarrerVoyage());
    fx::Effets trace,calme;
    int poses=0;
    for(int k=0;k<3441&&!jeu.perdu();++k){
        auto in=jeu.pilote();in.bBoost=false;in.bAdvance=true;
        if(jeu.etat().bBallStuck){in.bAdvance=false;in.bLaunch=true;}
        if(jeu.etat().Tick>=1960&&jeu.etat().Tick<1980){in.PaddleX=-.81f;in.PaddleY=-.06f;}
        jeu.pas(in);
        const auto cle=jeu.trajectoireQA();
        trace.pas(jeu,{.4f,.82f,1,1},false);
        calme.pas(jeu,{.4f,.82f,1,1},true);
        assert(cle==jeu.trajectoireQA()&&calme.onde(false).w==0&&calme.onde(false,1).w==0);
        const auto& e=jeu.etat();
        if(e.Stage==0&&e.Tick==339){
            for(const auto& evt:jeu.evenements())if(evt.Type==ERicocheySimEvent::WallBounce&&evt.Aux){
                verifierPose(jeu,trace,fx::Effets::impactParoi(evt,e.Travel,jeu.monde()));
                ++poses;break;
            }
        }
        if(e.Stage==1&&(e.Tick==3145||e.Tick==3441)){
            const auto genre=e.Tick==3145?ContactVisuel::Porte:ContactVisuel::Obstacle;
            for(const auto& c:jeu.contactsVisuels())if(c.genre==genre){
                const auto impact=fx::Effets::impactDecor(jeu,c);
                if(genre==ContactVisuel::Porte){
                    const auto h=FRicocheyLevelPack::EffectiveOpening(jeu.stage().Gates[0].Holes[0],jeu.temps(),jeu.monde());
                    const auto centre=fx::Effets::position(c.bille,c.surface,jeu.monde());
                    assert(h.Shape=="rect"&&h.Rotation==0&&std::abs(centre.x-impact.x)<.001f);
                    assert(impact.y-centre.y>33.f&&impact.y-centre.y<34.f);
                    assert(std::abs(impact.y-h.Y-.5f*h.Height)<.001f);
                }
                verifierPose(jeu,trace,impact);
                ++poses;break;
            }
        }
    }
    assert(poses==3);
    std::printf("T3441 éclats actifs %u / %u\n",trace.nombre(),fx::Effets::Max);
    assert(trace.nombre()<fx::Effets::Max/2);
}
