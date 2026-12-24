#include "NavetteAscenseur.hpp"
#include <cassert>
#include <cstdio>

namespace {
using namespace navetteascenseur;
using sasmobilemonde::Ascenseur;
using V=billemonde::V;
constexpr double dt=ascenseurrecette::dt;
struct Banc {
    const volumecouloir::PoseBanc piste{414,260,volumecouloir::DirectionBanc::gauche};
    const FRicocheyGateData g=ascenseurrecette::porte();
    const Ascenseur asc{piste,414,260,900.-g.Thickness*.5,g};
    const double periode=g.Holes[0].Period,phase=g.Holes[0].Phase;
    double instant(double angle)const{return (angle-phase)*periode/(2.*std::numbers::pi);}
};
struct Trajet {
    unsigned pad=0,coque=0,contactsBille=0;
    V bille{};
    Position fin;
    Resultat dernier;
    double temps{};
};
Trajet rouler(const Banc& x,double phase,Position p){
    Trajet r;
    constexpr V vitesseBille{0,0,1120.};
    const V billeDepart{x.asc.ouverture(phase).X,0.,570.};
    // Une vraie ligne libre au centre de l'ouverture. Garder la même
    // bille et les mêmes entrées, même si le plateau haut est refusé.
    r.bille=billeDepart;
    bool navetteEnMouvement=true,suiviPad=false,suiviCoque=false;
    for(unsigned n=0;n<150;++n){
        const auto a=phase+n*dt,b=phase+(n+1)*dt;
        const auto tir=x.asc.balayage(r.bille,vitesseBille,a,b,40.);
        assert(tir.type!=sasmobilemonde::Resultat::Incertain);
        r.contactsBille+=tir.type==sasmobilemonde::Resultat::Contact;
        assert(r.contactsBille==0); // ne pas déclencher de rebond au contact navette
        r.bille=r.bille+vitesseBille*(b-a);
        if(navetteEnMouvement){
            const auto pr=avancer(x.piste,x.asc,p,{p.s+500.*dt,p.x,p.y},a,b);
            assert(pr.type!=Type::Incertain);
            const auto ancien=p;p=pr.realisee;
            if(ancien.s+decalage<x.asc.front()&&p.s+decalage>=x.asc.front())suiviPad=true;
            if(ancien.s<x.asc.front()&&p.s>=x.asc.front())suiviCoque=true;
            if(suiviPad&&ancien.s+decalage<x.asc.front()+x.asc.epaisseur()&&p.s+decalage>=x.asc.front()+x.asc.epaisseur())++r.pad;
            if(suiviCoque&&ancien.s<x.asc.front()+x.asc.epaisseur()&&p.s>=x.asc.front()+x.asc.epaisseur())++r.coque;
            if(pr.type!=Type::Libre){navetteEnMouvement=false;r.temps=a;}
            r.dernier=pr;
        }
    }
    assert(norme(r.bille-(billeDepart+vitesseBille*(150.*dt)))<1e-8);
    r.fin=p;
    return r;
}
void navigation(){
    Banc x;
    const Position depart{390.,x.asc.ouverture(0.).X,-80.};
    const auto libre=rouler(x,x.instant(1.5*std::numbers::pi),depart);
    assert(libre.dernier.type==Type::Libre&&libre.pad==1&&libre.coque==1);
    const auto ferme=rouler(x,x.instant(.5*std::numbers::pi),depart);
    assert(ferme.dernier.type==Type::Bord&&ferme.dernier.corps==Corps::Raquette&&ferme.pad==0&&ferme.coque==0);
    assert(ferme.fin.s+decalage+demiEpaisseur<x.asc.front()+.01);
    const auto p=poser(x.piste,ferme.fin);
    assert(marge(p,x.asc.triangles(ferme.dernier.dernierLibre)).marge>=0.);
    const auto profondeur=ferme.fin.s+(ferme.dernier.preuve-ferme.dernier.dernierLibre)*500.;
    assert(marge(poser(x.piste,{profondeur,ferme.fin.x,ferme.fin.y}),x.asc.triangles(ferme.dernier.preuve)).marge<0.);
    assert(norme(libre.bille-ferme.bille)<1e-9);
    std::printf("Vraies commandes : ouvert, raquette et coque passent à s=%.6f ; fermé, raquette bloquée contre le bord à s=%.6f, z nez=%.6f.\n",
                libre.fin.s,ferme.fin.s,ferme.fin.s+decalage+demiEpaisseur);
    std::printf("Même bille libre aux deux phases : XYZ=(%.6f %.6f %.6f), 150 pas, aucun renvoi caché.\n",
                libre.bille.x,libre.bille.y,libre.bille.z);
}
void fermetureSansAvance(){
    Banc x;
    // Le plateau occupe déjà le vrai trou. Coque loin en amont ; le
    // linteau seul se déplace vers le haut du rectangle physique.
    const Position immobile{900.-decalage,x.asc.ouverture(0.).X,-80.};
    const auto pose=poser(x.piste,immobile);
    const auto fermeture=x.instant(2.*std::numbers::pi);
    const auto a=fermeture-.22,b=fermeture;
    assert(marge(pose,x.asc.triangles(a)).marge>0.);
    assert(marge(pose,x.asc.triangles(b)).marge<0.);
    const auto choc=avancer(x.piste,x.asc,immobile,immobile,a,b);
    assert(choc.type==Type::Pincement&&choc.corps==Corps::Raquette);
    assert(choc.dernierLibre>=a&&choc.preuve<=b&&choc.preuve>choc.dernierLibre);
    assert(choc.realisee.s==immobile.s&&choc.realisee.y==immobile.y);
    // Le test ne tire pas une navette déjà devenue pénétrante de la
    // matière comme si cette reprise arbitraire était un franchissement.
    const auto repriseInvalide=avancer(x.piste,x.asc,immobile,immobile,b,b+dt);
    assert(repriseInvalide.type==Type::Incertain&&repriseInvalide.realisee.s==immobile.s);
    assert(marge(pose,x.asc.triangles(choc.dernierLibre)).marge>=0.);
    constexpr unsigned subdivisions=8192;
    unsigned entree=0;
    for(unsigned i=1;i<=subdivisions;++i){
        if(marge(pose,x.asc.triangles(std::lerp(a,b,double(i)/subdivisions))).marge<0.){entree=i;break;}
    }
    assert(entree);
    const auto gauche=std::lerp(a,b,double(entree-1)/subdivisions),droite=std::lerp(a,b,double(entree)/subdivisions);
    assert(choc.dernierLibre<=droite&&choc.preuve>=gauche);
    std::printf("Pincement stationnaire : intervalle [%.9f, %.9f] s, relecture [%.9f, %.9f] s ; pose suspendue avant intersection.\n",
                choc.dernierLibre,choc.preuve,gauche,droite);
}
void politique(){
    Banc x;
    const Position initial{390.,x.asc.ouverture(0.).X,-80.};
    Tentative devant(x.piste,x.asc,initial,x.instant(.5*std::numbers::pi));
    unsigned alertes=0;
    for(int k=0;k<150;++k){
        devant.pas(true);
        assert(!devant.perdue()&&!devant.suspendue());
        if(devant.signal()){assert(devant.signal()->genre==Signal::Bord);++alertes;}
    }
    const auto bloque=devant.pose();
    assert(alertes==1&&bloque.s+decalage+demiEpaisseur<x.asc.front());
    // Même si le mécanisme rouvre, maintenir la pression ne rejoue
    // ni l'avance ni le choc. Relâcher autorise un nouveau geste.
    for(int k=0;k<400&&x.asc.ouverture(devant.temps()).Y> -32.;++k){
        devant.pas(true);assert(!devant.signal()&&devant.pose().s==bloque.s);
    }
    assert(x.asc.ouverture(devant.temps()).Y<=-32.);
    devant.pas(false);
    for(int k=0;k<144;++k){devant.pas(true);assert(!devant.signal()&&!devant.perdue()&&!devant.suspendue());}
    assert(devant.pose().s>x.asc.front()+x.asc.epaisseur());

    Tentative dedans(x.piste,x.asc,initial,x.instant(1.5*std::numbers::pi));
    while(dedans.pose().s<900.-decalage){
        dedans.pas(true);assert(!dedans.signal()&&!dedans.perdue()&&!dedans.suspendue());
    }
    const auto arretee=dedans.pose();
    assert(arretee.s+decalage>x.asc.front()&&arretee.s+decalage<x.asc.front()+x.asc.epaisseur());
    // Même bille distante et libre, indépendante du corps; la perte
    // ne touche ni sa position, ni son horloge, ni sa vitesse.
    V bille{10.,0.,1700.};
    const V v{0.,0.,1120.};
    unsigned pertes=0,pas=0;
    double impact=0.;
    const auto t0=dedans.temps();
    for(;pas<560;++pas){
        dedans.pas(dedans.perdue());
        const auto a=t0+pas*dt;
        const auto tir=x.asc.balayage(bille,v,a,a+dt,40.);
        assert(tir.type==sasmobilemonde::Resultat::Libre);
        bille=bille+v*dt;
        assert(!dedans.suspendue()&&dedans.pose().s==arretee.s);
        if(dedans.signal()){
            const auto signal=*dedans.signal();
            assert(signal.genre==Signal::Perte&&dedans.perdue());
            assert(!pertes++&&signal.dernierePose.s==arretee.s);
            impact=signal.temps;
        }
    }
    assert(pertes==1&&dedans.perdue());
    assert(norme(bille-(V{10.,0.,1700.}+v*(pas*dt)))<1e-8);
    assert(std::abs(dedans.temps()-(t0+pas*dt))<1e-8);
    std::printf("Politique isolée : 1 bord pendant le maintien, relâcher puis avancer réussi ; 1 perte en fermeture interne à %.9f s ; bille distante intacte %u pas.\n",impact,pas);
}

}
int main(){navigation();fermetureSansAvance();politique();}
