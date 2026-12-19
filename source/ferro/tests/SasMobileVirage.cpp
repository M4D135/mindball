#include "SasMobileMonde.hpp"
#include "Infini.hpp"
#include "RicocheyOriginalArtSpec.h"
#include "RicocheySimulation.h"
#include <cassert>
#include <cstdio>

namespace {
using namespace sasmobilemonde;
using V=billemonde::V;
constexpr double R=FRicocheyOriginalArtSpec::BallGameplayRadius;
constexpr double dt=FRicocheySimulation::FixedDeltaSeconds;
constexpr double raccord=900.;
constexpr double vitesse=1120.;
void proche(V a,V b,double e){assert(norme(a-b)<e);}
struct Exercice {
    const volumecouloir::PoseBanc pose{414,260,volumecouloir::DirectionBanc::gauche};
    const FRicocheyStageData secteur=infini::secteur(3,0x47731ULL);
    const FRicocheyGateData g=secteur.Gates[0];
    const Ascenseur asc{pose,414.f,260.f,raccord-g.Thickness*.5,g};
    const double periode=g.Holes[0].Period;
    const double phase=g.Holes[0].Phase;
    const double fermeture=(2.*std::numbers::pi-phase)*periode/(2.*std::numbers::pi);
    const double z0=asc.front()-R-24.,z1=asc.front()+asc.epaisseur()+R+24.;
    const double centreY=asc.ouverture(fermeture).Y-asc.ouverture(fermeture).Height*.5+R;
    const V v{0.,0.,vitesse};
    V entree(double dy=0.)const{return {asc.ouverture(fermeture).X,centreY+dy,z0};}
    double debut(double passage)const{return passage-(raccord-z0)/vitesse;}
    double fin(double passage)const{return debut(passage)+(z1-z0)/vitesse;}
};
void mouvements(){
    Exercice x;
    assert(x.g.Id=="derive-ascenseur"&&x.g.Holes.Num()==1);
    assert(x.asc.front()<raccord&&x.asc.front()+x.asc.epaisseur()>raccord);
    const auto a=x.entree();
    // Même tir, vraie ouverture en mouvement vers le haut : bord en
    // train de dégager. Le panneau ne capte ou ne tord aucun point.
    const double ouvre=(std::numbers::pi-x.phase+.42)*x.periode/(2.*std::numbers::pi);
    assert(x.asc.vitesseLevre(ouvre)<-40.);
    const auto libre=x.asc.balayage(a,x.v,x.debut(ouvre),x.fin(ouvre),R);
    assert(libre.type==Resultat::Libre);
    const auto b=a+x.v*(x.fin(ouvre)-x.debut(ouvre));
    proche(b,{a.x,a.y,x.z1},1e-10);
    // À phase fermée, le vrai linteau et une approche hors du contour
    // produisent deux impacts avant la face, pas un tunnel fantôme.
    const auto phaseFermee=x.fermeture+x.periode*.25;
    const auto facade=x.asc.balayage(a,x.v,x.debut(phaseFermee),x.fin(phaseFermee),R);
    assert(facade.type==Resultat::Contact);
    assert(std::abs(facade.centre.z-(x.asc.front()-R))<1e-5&&facade.normale.z<-.999);
    const auto bord=x.asc.balayage(x.entree(-26.),x.v,x.debut(x.fermeture),x.fin(x.fermeture),R);
    assert(bord.type==Resultat::Contact&&bord.centre.z<raccord-10.);
    // À l'intérieur du contour de quelques cm de plus, la vraie fermeture
    // ne touche plus ce tir ; l'ascenseur n'a pas d'AABB bloquante.
    const auto voisin=x.asc.balayage(x.entree(14.),x.v,x.debut(x.fermeture),x.fin(x.fermeture),R);
    assert(voisin.type==Resultat::Libre);
    std::printf("Ascenseur réel, %s : ouvre à %.6f s, ligne libre jusqu’à %.3f cm ; fermé frappe z %.3f ; bord haut %.3f ; voisin libre.\n",
               x.g.Id.c_str(),ouvre,b.z,facade.centre.z,bord.centre.z);
}
void couture(){
    Exercice x;
    const auto a=x.entree();
    const double debut=x.debut(x.fermeture),fin=x.fin(x.fermeture);
    const auto longPas=x.asc.balayage(a,x.v,debut,fin,R);
    assert(longPas.type==Resultat::Contact&&longPas.normale.y>.999&&std::abs(longPas.centre.z-raccord)<.003);
    unsigned n=0,evenements=0,passages=0;
    double heure=debut;V p=a,v=x.v;
    double tickContact=0.,tempsContact=0.;
    const auto entree=x.asc.ouverture(debut);
    assert(x.asc.mesurer(a,debut).distance>R);
    assert(x.asc.mesurer(a+x.v*(fin-debut),fin).distance>R);
    assert((longPas.premierePreuve-longPas.premierPossible)*(vitesse+x.asc.vitesseMax())<.1);
    while(heure<fin-1e-9){
        const auto suivant=std::min(fin,heure+dt);
        if(heure<=longPas.t+dt&&suivant>=longPas.t-dt){
            // Le contour de l'ascenseur est encore dans le cadre pendant
            // tout le pas, exactement le même état temporel en aperçu.
            assert(x.asc.ouverture(suivant).Y>=entree.Y);
        }
        const auto avantZ=p.z;
        const auto q=p+v*(suivant-heure);
        const auto collision=x.asc.balayage(p,v,heure,suivant,R);
        assert(collision.type!=Resultat::Incertain);
        if(collision.type==Resultat::Libre)p=q;
        else {
            assert(evenements==0&&collision.normale.y>.999);
            ++evenements;
            tickContact=heure;tempsContact=collision.t;
            proche(collision.centre,longPas.centre,.002);
            const auto vm=V{0.,x.asc.vitesseLevre(collision.t),0.};
            assert(vm.y>50.);
            const auto vr=v-vm;
            v=v-collision.normale*(2.*dot(vr,collision.normale));
            // Dépenser le reste du pas sur la bonne face qui s'écarte,
            // certificativement, sans repousser le centre ni dupliquer.
            p=collision.centre+v*(suivant-collision.t);
            assert(x.asc.quitteLevreHaute(collision.centre,p,collision.t,suivant,R));
        }
        if(avantZ<raccord&&p.z>=raccord)++passages;
        heure=suivant;
        ++n;
    }
    assert(evenements==1&&passages==1&&p.z>=x.z1-1e-5);
    assert(v.y>100.&&std::abs(v.z-vitesse)<1e-7);
    // Relecture fine indépendante du pas exact (pas de CCD sous cette
    // recherche, seulement le vrai maillage et un centre mondial).
    constexpr unsigned subdivisions=8192;
    unsigned premiere=0;
    for(unsigned i=0;i<=subdivisions;++i){
        const auto t=tickContact+dt*i/subdivisions;
        if(x.asc.mesurer(a+x.v*(t-debut),t).distance<R){premiere=i;break;}
    }
    assert(premiere>0);
    const double bas=tickContact+dt*(premiere-1)/subdivisions;
    const double haut=tickContact+dt*premiere/subdivisions;
    assert(tempsContact>=bas-1e-7&&tempsContact<=haut+1e-7);
    assert(longPas.premierPossible<=haut&&longPas.premierePreuve>=bas);
    std::printf("Couture s900 : %u pas, 1 seul impact t=%.9f s ; relecture [%.9f %.9f] s ; centre (%.4f %.4f %.4f) ; reprise Vy %.3f cm/s.\n",
                n,tempsContact,bas,haut,longPas.centre.x,longPas.centre.y,longPas.centre.z,v.y);
}
}
int main(){mouvements();couture();}
