#include "TrajetCouloir.hpp"
#include "Partie.hpp"
#include "RicocheyOriginalArtSpec.h"
#include <cassert>
#include <cstdio>
#include <limits>
#include <utility>
using namespace trajet_couloir;
namespace {
constexpr std::array<Sens,4> virages{Sens::gauche,Sens::haut,Sens::droite,Sens::bas};
void proches(V a,V b,double eps=1e-8){if((a-b).norme()>=eps)fprintf(stderr,"écart %.12g > %.12g : (%.9g %.9g %.9g) vs (%.9g %.9g %.9g)\n",(a-b).norme(),eps,a.x,a.y,a.z,b.x,b.y,b.z);assert((a-b).norme()<eps);}
template<class F> void refuse(F f){bool ok=false;try{f();}catch(const std::invalid_argument&){ok=true;}assert(ok);}
void geometrique(){
    // Les quatre sens depuis le même repère. L’axe transverse opposé
    // n’orbite pas : le transport ne fabrique pas un roulis.
    for(const auto sens:virages){
        Trajet p{624,480};
        p.ajouter(6800,sens,90);
        const auto f=p.repere({0,6800});
        const V v=sens==Sens::gauche?V{-1,0,0}:sens==Sens::droite?V{1,0,0}:sens==Sens::haut?V{0,1,0}:V{0,-1,0};
        proches(f.avant,v);
        assert(f.centre.dot(v)>0.&&f.centre.z>0.);
        proches(v.z==0&&v.x!=0?f.haut:f.droite,v.x!=0?V{0,1,0}:V{1,0,0});
    }
    Trajet p{624,480};
    p.ajouter(1300,Sens::droit);
    refuse([&]{p.ajouter(100,Sens::droite,50);});
    refuse([&]{p.ajouter(100,Sens::gauche,-10);});
    refuse([&]{p.ajouter(100,Sens::droit,20);});
    refuse([&]{p.ajouter(std::numeric_limits<double>::quiet_NaN(),Sens::droit);});
    assert(p.nombre()==1&&p.longueur()==1300);
    for(const auto sens:virages)p.ajouter(4800,sens,60);
    p.ajouter(1300,Sens::droit);
    for(std::size_t n=0;n<p.nombre();++n){
        const auto L=p.longueur(n);
        for(int i=0;i<=200;++i){
            const auto s=L*i/200.;
            const auto r=p.repere({n,s});
            proches(r.droite.croix(r.haut),r.avant);
            assert(std::abs(r.haut.norme()-1.)<1e-10&&std::abs(r.droite.norme()-1.)<1e-10&&
                   std::abs(r.avant.norme()-1.)<1e-10&&std::abs(r.haut.dot(r.avant))<1e-10);
            if(i>0&&i<200){
                const auto a=p.repere({n,s-.01}),b=p.repere({n,s+.01});
                proches((b.centre-a.centre)*50.,r.avant,1e-6);
                for(double x:{-624.,-200.,0.,200.,624.})for(double y:{-480.,0.,480.})
                    assert((b.monde(x,y)-a.monde(x,y)).dot(r.avant)>.01);
            }
            for(const auto [x,y]:{std::pair{-624.,-480.},std::pair{624.,480.},std::pair{0.,0.},std::pair{-237.,119.}}){
                const auto monde=r.monde(x,y);
                const auto l=p.local(monde,n,std::max(0.,s-20.),std::min(L,s+20.));
                assert(l&&std::abs(l->x-x)<1e-7&&std::abs(l->y-y)<1e-7&&std::abs(l->s-s)<1e-7);
            }
            assert(!p.local(r.monde(625,0),n,std::max(0.,s-20.),std::min(L,s+20.)));
        }
        if(n+1<p.nombre()){
            const auto a=p.repere({n,L}), b=p.repere({n+1,0.});
            proches(a.centre,b.centre);proches(a.avant,b.avant);proches(a.droite,b.droite);proches(a.haut,b.haut);
            proches(a.monde(624,-480),b.monde(624,-480));
            // Contrôler aussi les dérivées de premier ordre au bord, et
            // courbure ↘ 0 sur chaque côté, au lieu de seulement comparer deux poses.
            const auto avant=p.repere({n,L-.25}),apres=p.repere({n+1,.25});
            proches((a.centre-avant.centre)*4.,a.avant,1e-8);
            proches((apres.centre-b.centre)*4.,b.avant,1e-8);
            proches((a.avant-avant.avant)*4.,V{},1e-8);
            proches((apres.avant-b.avant)*4.,V{},1e-8);
        }
    }
    const auto a=p.avancer({0,1298},8.);
    assert(a.arrivee.section==1&&a.arrivee.s==6.&&a.reste==0.);
    const auto b=p.avancer(a.arrivee,-9.);
    assert(b.arrivee.section==0&&b.arrivee.s==1297.&&b.reste==0.);
    const auto c=p.avancer({0,1300},4800.*3+7);
    assert(c.arrivee.section==4&&c.arrivee.s==7.&&c.reste==0.);
    const auto d=p.avancer(c.arrivee,p.longueur()+42.-p.abscisse(c.arrivee));
    assert(d.arrivee.section==p.nombre()-1&&d.arrivee.s==1300.&&d.reste==42.);
    const auto e=p.avancer({1,1.},-1400.);
    assert(e.arrivee.section==0&&e.arrivee.s==0.&&e.reste==-99.);

    // Homing on a known piece is essential: a loop can have two valid
    // answers for the same world location, even when every Jacobian is OK.
    Trajet boucle{624,480};
    for(int k=0;k<4;++k)boucle.ajouter(6800,Sens::droite,90);
    const auto point=boucle.repere({0,0.}).monde(100.,50.);
    proches(point,boucle.repere({3,6800.}).monde(100.,50.));
    const auto commencement=boucle.local(point,0,0.,20.);
    const auto fin=boucle.local(point,3,6780.,6800.);
    assert(commencement&&fin&&std::abs(commencement->s)<1e-8&&std::abs(fin->s-6800.)<1e-8);
}

void passerLeMoteur(FVector2D format){
    // Même entrée Partie que la démo du titre. Le test lit les états moteur
    // et les projette dans le tube; il NE prétend pas afficher ou piloter
    // l'application courbe. Pas de poses forcées, ni de God mode.
    Partie demo;
    demo.fenetre(format.X,format.Y);
    assert(demo.demarrerPresentation());
    Trajet p{624,580};
    int avant=-1;
    unsigned sas=0, contacts=0, echantillons=0, franchissements=0, boosts=0;
    double borneRestes=0.;
    const auto ajouter=[&](int section,double L){
        const auto sens=virages[std::size_t(section)%virages.size()];
        const double angle=std::min(35.,L*.020); // petite courbure pour les sections courtes
        p.ajouter(L,sens,angle);
    };
    for(int tick=0;tick<120*Partie::secondesPresentation;++tick){
        const auto e=demo.etat();
        if(e.Stage!=avant){
            assert(e.Stage==avant+1);
            if(avant>=0)++sas;
            ajouter(e.Stage,demo.stage().Span);
            avant=e.Stage;
        }
        const auto in=demo.pilotePresentation();
        assert(!in.bGodMode&&!demo.obstructionDemo());
        boosts+=in.bBoost;
        const auto monde=demo.monde();
        const auto R=FRicocheyOriginalArtSpec::BallGameplayRadius;
        const double x=e.Ball.X*std::max(40.,monde.X-R), y=-e.Ball.Y*std::max(40.,monde.Y-R);
        const double balle=e.Travel+e.BallDepth;
        if(tick%32==0&&balle>=0.&&balle<=p.longueur(e.Stage)){
            const auto r=p.repere({std::size_t(e.Stage),balle});
            const auto l=p.local(r.monde(x,y),std::size_t(e.Stage),std::max(0.,balle-4.),
                                 std::min(p.longueur(e.Stage),balle+4.));
            assert(l&&std::abs(l->x-x)<1e-7&&std::abs(l->y-y)<1e-7);
            ++echantillons;
        }
        demo.pas(in);
        const auto& apres=demo.etat();
        assert(!demo.victoire()&&!demo.perdu()&&apres.Tick==tick+1);
        for(const auto& evt:demo.evenements()){
            contacts+=evt.Type==ERicocheySimEvent::GateHit||evt.Type==ERicocheySimEvent::ObstacleHit;
            franchissements+=evt.Type==ERicocheySimEvent::GatePass;
        }
        if(apres.Stage!=e.Stage){
            const auto n=std::size_t(e.Stage);
            // AdvanceToStage preserves the speed from StepFixed. Thus this
            // reproduces exactly its centre-distance calculation in cm.
            const double ds=double(apres.Speed)*FRicocheySimulation::FixedDeltaSeconds;
            assert(apres.Travel==0.&&ds>=0.);
            const auto a=p.avancer({n,e.Travel},ds);
            // Le prototype conserve le reliquat. La simulation existante
            // remet Travel à zéro pour la section suivante : mesurer ce
            // delta, ne pas l'ignorer dans une future intégration.
            assert(a.reste>=0.&&a.reste<=ds+1e-8);
            assert(std::abs(a.reste-(e.Travel+ds-p.longueur(n)))<1e-8);
            borneRestes=std::max(borneRestes,a.reste);
        }
    }
    assert(sas>=6&&contacts&&franchissements&&echantillons>=300&&boosts>0);
    printf("Démo %.0fx%.0f : %u raccords, %u portes, %u contacts; %u poses mondiales relues; reliquat max %.3f cm.\n",
           format.X,format.Y,sas,franchissements,contacts,echantillons,borneRestes);
}
}
int main(){
    geometrique();
    for(const auto format:{FVector2D(1100,690),FVector2D(440,680)})passerLeMoteur(format);
}
