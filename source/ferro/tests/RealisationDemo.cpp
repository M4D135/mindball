#include "RealisationDemo.hpp"
#include "NavetteR01.hpp"
#include "Effets.hpp"
#include <cassert>
#include <cstdio>

int main(){
    using namespace realisationdemo;
    struct Sommet {std::array<float,4> p,n;};
    const auto maillage=navetter01::maillage<Sommet>();
    float nez=0;
    for(const auto& lot:maillage)for(const auto& sommet:lot)nez=std::max(nez,sommet.p[2]);
    assert(nez>100.f&&nez<155.f);

    for(const auto dims:{FVector2D{1100,690},FVector2D{960,540},FVector2D{440,680}}){
        Partie p,t;for(auto* j:{&p,&t}){j->fenetre(dims.X,dims.Y);assert(j->demarrerPresentation());}
        Realisateur film,confort,nonDemo; fx::Effets effets; int visions=0; std::array<int,4> plans{},pas{};
        auto avant=Genre::Cockpit;
        int64 derniereCoupe=-100000, debutAngle=0;
        std::array<int,4> longueurs{}; int plusCourt=100000; bool visionInjecteeVerifiee=false;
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
            if(film.plan&&!visionInjecteeVerifiee){
                // Témoin indépendant de la variété de loot de la graine :
                // le signal visuel doit rendre le cockpit au même pas.
                auto temoinVision=film;
                temoinVision.pas(p,true,false,dims.X,dims.Y,true);
                assert(!temoinVision.plan);visionInjecteeVerifiee=true;
            }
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
                    poste=plan.oeil.z;cote=plan.oeil.x;debutAngle=e.Tick;
                }else {
                    derniereCoupe=e.Tick;
                    const int duree=int(e.Tick-debutAngle);
                    longueurs[int(avant)]=std::max(longueurs[int(avant)],duree);
                    plusCourt=std::min(plusCourt,duree);
                    printf(" fin %lld genre %d durée %d pas\n",(long long)e.Tick,int(avant),duree);
                }
            }
            if(plan){
                assert(!vision&&!actionVisible(p)&&!rebondPorteur(p));
                const double coque=positionNavette(p);
                assert(coque+nez+30.<e.Travel); // coque entière derrière le plan optique
                assert(navetteCadree(plan,coque,dims.X/dims.Y,p.monde().Y));
                assert(volumeLibre(p.stage(),std::min(coque-146.,double(plan.oeil.z)-36.),
                                   std::max({coque+235.,e.Travel+100.,double(plan.oeil.z)+36.})));
                if(plan.genre==Genre::Passage){
                    assert(poste==plan.oeil.z&&cote==plan.oeil.x);
                    passageDevant|=coque>=poste+45.;
                }
            }
            avant=plan.genre;
        }
        printf("Plans %.0fx%.0f : poursuite %d/%d, lateral %d/%d, passage %d/%d ; cockpit %d pas.\n",
               dims.X,dims.Y,plans[1],pas[1],plans[2],pas[2],plans[3],pas[3],pas[0]);
        if(format(dims.X,dims.Y)){
            assert(plans[1]&&plans[2]&&plans[3]&&passageDevant&&visionInjecteeVerifiee);
            printf("Vues les plus longues, poursuite=%d, latéral=%d, passage=%d ; plus courte=%d pas.\n",
                   longueurs[1],longueurs[2],longueurs[3],plusCourt);
            assert(longueurs[1]>=120&&longueurs[2]>=120&&longueurs[3]>=65&&plusCourt>=40);
        }
        else assert(pas[0]==120*Partie::secondesPresentation);
        printf("Vision naturelle protégée : %d pas. Signal injecté dans un plan : %d.\n",visions,int(visionInjecteeVerifiee));
        assert(pas[0]>=120*Partie::secondesPresentation*.80);
    }
}
