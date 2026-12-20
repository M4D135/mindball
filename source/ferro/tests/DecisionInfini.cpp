#include "Partie.hpp"
#include <array>
#include <cassert>
#include <cstdio>
#include <fstream>
// Uniquement les actions et événements simulés, sans profil ni périphérique.
namespace {
void vol(int id,int w,int h,int d,int fin){
    Partie jeu{ERicocheyBareme::Ferro};
    jeu.fenetre(w,h);
    const bool demo=id>=2;
    assert(demo?jeu.demarrerPresentation(d,true):jeu.demarrerInfiniQA(id));
    std::ofstream f("vol-"+std::to_string(id)+".f32",std::ios::binary);
    assert(f);
    const auto& e=jeu.etat();
    int attente=0,maxi=0,secteur=0,volee=0,impacts=0;
    while(!jeu.perdu() && (demo?e.Tick<21600:e.Stage<fin)){
        auto in=jeu.pilotePresentation();
        if(id==0)Partie::souris(in,std::lround((1.+in.PaddleX)*w*.5),std::lround((1.-in.PaddleY)*h*.5),w,h);
        assert(in.bPaddleAbsolute&&!in.bGodMode&&in.TravelLimit<0.&&std::abs(in.PaddleX)<=1.&&std::abs(in.PaddleY)<=1.);
        auto s=e.Stage;auto z=e.Travel;auto t=e.Tick;auto colle=e.bBallStuck;
        jeu.pas(in);
        assert(e.Tick==t+1&&e.Tick<800000&&(!colle||(e.Travel==z&&e.Stage==s)));
        if(s!=e.Stage||z!=e.Travel)attente=0;
        else ++attente;
        if(attente>maxi){maxi=attente;secteur=s+1;}
        unsigned ev=0;
        for(auto& x:jeu.evenements()){
            ev=ev*31+1+int(x.Type);
            if(s==28&&x.Type==ERicocheySimEvent::PaddleCatch)++volee;
            if(s==28&&x.Type==ERicocheySimEvent::GateHit)++impacts;
        }
        if(!id&&s==28&&(attente==600||e.Stage!=s))
            std::printf("S29 t=%lld z=%.6f attente=%d vitesse=%.4f avance=%d renvois=%d impacts=%d vies=%d\n",
                (long long)e.Tick,double(e.Travel),attente,double(e.Speed),in.bAdvance,volee,impacts,e.Lives);
        const std::array<float,16> r={float(e.Stage),float(e.Travel),float(e.Speed),in.PaddleX,in.PaddleY,
            float(in.bAdvance+2*in.bLaunch+4*in.bBoost),float(e.Ball.X),float(e.Ball.Y),float(e.BallDepth),float(e.BallVelocity.X),
            float(e.BallVelocity.Y),float(e.BallDepthVelocity),float(e.Score),float(e.Lives),float(e.RandomState),float(ev)};
        f.write(reinterpret_cast<const char*>(r.data()),sizeof r);
    }
    f.close();assert(f);
    std::printf("VOL id=%d t=%lld S=%d score=%d vies=%d attenteMax=%d en=%d\n",id,(long long)e.Tick,e.Stage+1,e.Score,e.Lives,maxi,secteur);
    assert(demo?e.Tick==21600:(e.Stage==fin||jeu.perdu()));
}
}
int main(){
    vol(0,1100,690,1,30);
    vol(1,440,680,1,256);
    vol(2,440,680,2,0);
    vol(3,1376,774,1,0);
}
