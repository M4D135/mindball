#include "CollisionCouloir.hpp"
#include "RicocheyOriginalArtSpec.h"
#include "RicocheySimulation.h"
#include <cassert>
#include <cstdio>
using namespace collision_couloir;
namespace {
constexpr double R=FRicocheyOriginalArtSpec::BallGameplayRadius;
constexpr double dt=FRicocheySimulation::FixedDeltaSeconds;
const FVector2D demi(500,350);
constexpr double joint=2400;
void egale(double a,double b,double e=1e-6){assert(std::abs(a-b)<e);}
struct Exercice {
    Trajet t{500,350};
    FRicocheyStageData a,b;
    std::array<Tranche,2> q{{{&a},{&b}}};
    explicit Exercice(trajet_couloir::Sens sens){
        t.ajouter(joint,sens,28.);
        t.ajouter(joint,trajet_couloir::Sens::haut,24.);
        a.Span=b.Span=joint;
    }
    void porte(std::size_t section,double z,float largeur){
        auto& dst=section?b:a;
        FRicocheyGateData g;g.Z=float(z);g.Thickness=110;
        if(largeur>0){
            FRicocheyHoleData h;h.Width=largeur;h.Height=200;g.Holes.Add(h);
        }
        dst.Gates.Add(g);
    }
    void caisse(std::size_t section,double z,double x=0){
        auto& dst=section?b:a;
        FRicocheyObstacleData v;
        v.Z=float(z);v.X=float(x);v.Width=80;v.Height=180;v.Depth=100;
        dst.Obstacles.Add(v);
    }
    Analyse lire(P a,P b,double r=R){return balayer(t,q,demi,a,b,r);}
};
P bille(const FRicocheySimulationState& e){
    return {e.Ball.X*(demi.X-R),-e.Ball.Y*(demi.Y-R),e.Travel+e.BallDepth};
}

void physique(trajet_couloir::Sens sens){
    Exercice x{sens};
    // Rayon 18 cm vs 40 cm dans un sas de diamètre 60.
    x.porte(1,38.,60);
    assert(!x.lire({0,0,2340},{0,0,2620},18.).contact);
    const auto touche=x.lire({0,0,2388},{0,0,2500});
    assert(touche.prisEnCharge&&touche.contact&&touche.contact->section==1);
    egale(touche.contact->centre.s,2398);

    // L'événement vient d'un StepFixed réel, sollicité dans la zone de
    // franchissement. Le moteur, lui, continue d'employer le rail local.
    FRicocheySimulation sim;
    sim.SetWorldHalfExtents(demi);
    sim.Reset("RACCORD-COURBE",ERicocheyRunMode::Episode1,ERicocheyBareme::Ferro);
    sim.ResetStage(0,false);
    FRicocheyInputFrame in{};in.bPaddleAbsolute=true;
    for(int cote:{1,0}){
        if(cote==0){x.b.Gates.Reset();x.porte(0,2398.,60);}
        const double front=(cote?2438.:2398.)-R;
        sim.SetQaState(2200,float(front-4-2200),0,120);
        sim.SetQaPaddleCollisionState({0,0},{0,0},float(front-4-2200),1120);
        const auto avant=sim.GetState();
        sim.StepFixed(in);
        const auto apres=sim.GetState();
        assert(apres.Tick==avant.Tick+1&&bille(apres).s>front);
        const auto h=x.lire(bille(avant),bille(apres)).contact;
        assert(h&&h->sorte==Sorte::porte&&h->section==std::size_t(cote));
        // Reconstruire un vrai point courbe et l'inverser autour du contact.
        const auto c=x.t.situer(h->centre.s);
        assert(c.section==0); // le rayon touche l'autre secteur avant notre centre.
        const auto p=x.t.repere(c).monde(h->centre.x,h->centre.y);
        const auto local=x.t.local(p,0,c.s-1,std::min(joint,c.s+1));
        assert(local);egale(local->s,c.s);
        sim.RegisterGateHit(false);
        sim.ResolveGateLongitudinalHit(h->centre.s,false);
        int impacts=0;
        for(const auto& evt:sim.PendingEvents())impacts+=evt.Type==ERicocheySimEvent::GateHit;
        assert(impacts==1&&sim.GetState().BallDepthVelocity<0);
        const auto depart=bille(sim.GetState());
        sim.ClearEvents();sim.StepFixed(in);
        assert(!x.lire(depart,bille(sim.GetState())).contact);
    }
    x.a.Gates.Reset();
    x.b.Gates.Reset();
    // Cas de vitesse/max et obstacle autour de la couture, pas de 14 cm
    // implicite : on demande exactement le budget du moteur.
    x.caisse(1,25.);
    sim.SetQaState(1900,900,0,120);
    in.bAdvance=true;in.bBoost=true;
    for(int k=0;k<200;++k){
        // Banc : pas encore rattaché à un hook de moteur, une copie
        // mesure le budget sans faire avancer ou doubler le tick public.
        const auto old=sim.GetState();
        FRicocheySimulation previs=sim;
        previs.StepFixed(in);
        const auto pas=capCoque(x.t,x.q,demi,{0,0,old.Travel},previs.GetState().Speed,dt);
        assert(pas.prisEnCharge&&pas.cm<=previs.GetState().Speed*dt+1e-7);
        in.TravelLimit=old.Travel+pas.cm;sim.StepFixed(in);in.TravelLimit=-1.;
        egale(sim.GetState().Travel-old.Travel,pas.cm,1e-5);
        assert(sim.GetState().Tick==old.Tick+1);
        if(pas.contact){
            assert(pas.contact->sorte==Sorte::bloc&&pas.contact->section==1);
            egale(sim.GetState().Travel,2405.,1e-5);
            return;
        }
    }
    assert(false);
}
}
int main(){
    using trajet_couloir::Sens;
    for(const auto s:{Sens::gauche,Sens::droite,Sens::haut,Sens::bas})physique(s);
    Exercice x{Sens::droite};
    x.porte(0,2360,0);
    x.caisse(1,25);
    auto h=x.lire({0,0,2200},{0,0,2650}).contact;
    assert(h&&h->section==0&&h->sorte==Sorte::porte);egale(h->centre.s,2320);
    h=x.lire({0,0,2650},{0,0,2200}).contact;
    assert(h&&h->section==1&&h->sorte==Sorte::bloc);egale(h->centre.s,2565);
    x.a.Gates.Reset();
    // Même front des deux côtés, un seul premier événement ; la caisse
    // de la droite reste détectée quand on quitte ce front après rebond.
    x.porte(0,2425,0);
    h=x.lire({0,0,2300},{0,0,2600}).contact;
    assert(h&&h->section==0&&h->sorte==Sorte::porte);egale(h->centre.s,2385);
    assert(!x.lire({0,0,2385},{0,0,2350}).contact);
    x.a.Gates.Reset();
    auto libre=capCoque(x.t,x.q,demi,{90,0,2398},1400.,dt);
    assert(libre.prisEnCharge&&!libre.contact);
    const auto march=x.t.avancer({0,2398},libre.cm);
    assert(march.arrivee.section==1);egale(march.arrivee.s,1400.*dt-2.);
    x.b.Obstacles[0].Mode="slider";
    assert(!x.lire({0,0,2200},{0,0,2650}).prisEnCharge);
    x.b.Obstacles[0].Mode="fixed";x.b.Obstacles[0].RotationY=2;
    assert(!x.lire({0,0,2200},{0,0,2650}).prisEnCharge);
    puts("4 courbes : vrais ticks/événement de bille des deux côtés, 4 limites de coque, rayons 40/18, avant/arrière, reste intact, front commun unique.");
}
