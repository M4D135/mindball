#include "RealisationDemo.hpp"
#include "Effets.hpp"
#include <cassert>
#include <cstdio>

int main(){
    using namespace realisationdemo;
    for(const auto dims:{FVector2D{1100,690},FVector2D{960,540},FVector2D{440,680}}){
        Partie p,t;for(auto* j:{&p,&t}){j->fenetre(dims.X,dims.Y);assert(j->demarrerPresentation());}
        Realisateur film,confort,nonDemo; fx::Effets effets; int visions=0; std::array<int,4> plans{},pas{};
        auto avant=Genre::Cockpit;
        int64 derniereCoupe=-100000;
        double poste=0,cote=0;bool passageDevant=false;
        for(int i=0;i<120*Partie::secondesPresentation;++i){
            assert(!p.obstructionDemo()&&!t.obstructionDemo());
            const auto commande=p.pilotePresentation();
            p.pas(commande);t.pas(t.pilotePresentation());
            const auto h=p.trajectoireQA();
            const auto& e=p.etat();
            effets.avancer(1.f/120.f,false);effets.pas(p,{.18f,.44f,1.f,1.f},false);
            const bool vision=effets.doseCapsule(false)>.001f;
            visions+=vision;
            film.pas(p,true,false,dims.X,dims.Y,vision);
            confort.pas(p,true,true,dims.X,dims.Y,false);
            nonDemo.pas(p,false,false,dims.X,dims.Y,false);
            assert(h==p.trajectoireQA()&&h==t.trajectoireQA()&&!confort.plan&&!nonDemo.plan);
            const auto& plan=film.plan;
            ++pas[int(plan.genre)];
            if(plan.genre!=avant){
                if(plan){
                    printf(" coupe %lld secteur %d genre %d vue %.0fx%.0f\n",(long long)e.Tick,e.Stage+1,int(plan.genre),dims.X,dims.Y);
                    ++plans[int(plan.genre)];assert(e.Tick-derniereCoupe>=cockpitMinimum);
                    poste=plan.oeil.z;cote=plan.oeil.x;
                }else derniereCoupe=e.Tick;
            }
            if(plan){
                assert(!vision&&!actionVisible(p)&&!rebondPorteur(p));
                assert(navetteCadree(plan,e.Travel,dims.X/dims.Y,p.monde().Y));
                assert(volumeLibre(p.stage(),std::min(e.Travel-146.,double(plan.oeil.z)-36.),
                                   std::max(e.Travel+235.,double(plan.oeil.z)+36.)));
                if(plan.genre==Genre::Passage){
                    assert(poste==plan.oeil.z&&cote==plan.oeil.x);
                    passageDevant|=e.Travel>=poste+45.;
                }
            }
            avant=plan.genre;
        }
        printf("Plans %.0fx%.0f : poursuite %d/%d, lateral %d/%d, passage %d/%d ; cockpit %d pas.\n",
               dims.X,dims.Y,plans[1],pas[1],plans[2],pas[2],plans[3],pas[3],pas[0]);
        if(format(dims.X,dims.Y))assert(plans[1]&&plans[2]&&plans[3]&&passageDevant);
        else assert(pas[0]==120*Partie::secondesPresentation);
        assert(visions>0);printf("Vision réelle protégée : %d pas.\n",visions);
        assert(pas[0]>=120*Partie::secondesPresentation*.80);
    }
}
