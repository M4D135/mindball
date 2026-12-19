#include "DefiVolumeRecette.hpp"
#include <cassert>
#include <cstdio>
#include <iostream>
#include <string_view>
using namespace challenger;
using V=billemonde::V;
namespace {
using D=volumecouloir::DirectionBanc;
double norme(V p){return std::sqrt(dot(p,p));}
void egal(V p,V q,double e=1e-7){assert(norme(p-q)<e);}
FRicocheyInputFrame ordre(bool avance=false,bool prendre=false,float x=0,float y=0){
    FRicocheyInputFrame o;o.bPaddleAbsolute=true;o.bAdvance=avance;o.bLaunch=prendre;
    o.PaddleX=x;o.PaddleY=y;return o;
}
void serviceCourbe(D sens){
    const bool vertical=sens==D::monte||sens==D::descend;
    Defi d(414,260,sens);
    const auto arc=vertical?3500.:1220.;
    const auto phase=vertical?3u:1u;
    for(int t=0;t<1000&&d.etat().arc<arc;++t)d.pas(ordre(true));
    assert(d.etat().tenue&&d.etat().arc>=arc);
    const auto e=d.etat();
    assert(d.piste().trajet.situer(e.arc).section==phase);
    egal(e.oeil.origine,d.piste()(e.arc).origine);
    egal(e.raquette.origine,d.piste()(e.arc+distanceRaquette).origine);
    const V v=avant(e.raquette)*vitesseService;
    assert(std::abs(vertical?v.y:v.x)>100.);
    d.pas(ordre(false,true));
    assert(!d.etat().tenue&&d.contacts().size()==1&&d.contacts()[0].genre==Event::Service);
    egal(d.etat().bille,e.bille+v*dt);
    unsigned choque=0;
    for(int t=0;t<750&&!choque&&!d.etat().termine;++t){
        const auto debut=d.etat();
        d.pas(ordre());
        if(d.contacts().empty()){
            egal(d.etat().bille,debut.bille+v*dt);
            egal(d.etat().vitesse,v);
        }else{
            assert(d.contacts().size()==1);
            const auto c=d.contacts()[0];
            assert(c.genre==Event::MurOuSas&&c.t>=0.&&c.t<=dt);
            const V repart=v-c.normale*(2.*dot(v,c.normale));
            egal(c.position,debut.bille+v*c.t);
            egal(d.etat().bille,c.position+repart*(dt-c.t));
            egal(d.etat().vitesse,repart);
            ++choque;
            std::printf("Sens %d depuis s%.1f : service V=(%.3f %.3f %.3f), %d pas libres, choc (%.3f %.3f %.3f) à %.6f du pas.\n",
                        int(sens),e.arc,v.x,v.y,v.z,t,c.position.x,c.position.y,c.position.z,c.t);
        }
    }
    assert(choque==1&&!d.etat().termine);
}
void avanceEtVol(){
    Defi d(414,260,D::droite);
    d.pas(ordre(true,true));
    assert(!d.etat().tenue);
    const auto depart=d.etat();
    for(int t=0;t<60;++t){
        d.pas(ordre(true));
        assert(d.contacts().empty());
        egal(d.etat().bille,depart.bille+depart.vitesse*((t+1)*dt));
        egal(d.etat().oeil.origine,depart.oeil.origine+V{0,0,(t+1)*500.*dt});
    }
    std::printf("Avance + vol : 60 vrais pas ; œil %.1f cm, bille %.1f cm, vitesse libre inchangée.\n",
                d.etat().arc-depart.arc,d.etat().bille.z-depart.bille.z);
}
void rotationIntermediaire(){
    using namespace raquettecontinue;
    const volumecouloir::PoseBanc piste(414,260,D::gauche);
    const auto pose=[&](double t){
        auto f=piste(1850.+500.*(t-dt*.5));
        f.origine=f.placer(2.+360.*(t-dt*.5),0.);
        return f;
    };
    const auto milieu=pose(dt*.5);
    const V tangente=(milieu.x-milieu.y)*(1./std::sqrt(2.));
    const auto cote=largeurRaquette+15.;
    const auto n=avant(milieu);
    const double profondeur=std::sqrt(R*R-450.)-.08;
    const auto point=milieu.placer(cote,cote)+n*profondeur;
    const auto translation=(pose(dt).origine-pose(0.).origine)*(1./dt);
    const V vitesse=tangente*1050.+translation;
    const auto depart=point-vitesse*(dt*.5);
    const double L=norme(vitesse)+500.*(1.+piste.trajet.courbureMax()*(5.+2.*largeurRaquette))+360.;
    assert(mesurer(depart,pose,0.,largeurRaquette).distance>R);
    assert(mesurer(depart+vitesse*dt,pose,dt,largeurRaquette).distance>R);
    const auto r=balayer(depart,vitesse,0.,dt,largeurRaquette,R,L,pose);
    assert(r.statut==Resultat::Contact);
    // Relecture indépendante en 65 536 micro-pas du même mouvement
    // et de la même distance physique (aucune tolérance de collision).
    constexpr int division=65536;
    int premier=0;
    for(int k=1;k<division;++k){
        const double t=dt*k/division;
        if(mesurer(depart+vitesse*t,pose,t,largeurRaquette).distance<R){premier=k;break;}
    }
    assert(premier);
    const auto bas=dt*(premier-1)/division,haut=dt*premier/division;
    assert(r.t>=bas&&r.t<=haut&&r.avant<=r.t&&r.apres<=haut&&r.apres>=bas);
    const auto h=mesurer(depart+vitesse*haut,pose,haut,largeurRaquette);
    egal(r.centre,depart+vitesse*r.t);
    assert(norme(r.point-h.point)<=L*dt/division);
    assert(norme(r.normale-(h.centre-h.point)*(1./h.distance))<=2.*L*dt/(division*R));
    assert(norme(avant(pose(r.t))-avant(pose(0.)))>1e-5);
    const auto manque=balayer(depart+n*.2,vitesse,0.,dt,largeurRaquette,R,L,pose);
    assert(manque.statut==Resultat::Libre);
    std::printf("CCD tournant : deux extrémités libres, t=%.9f, intervalle relecture=[%.9f, %.9f], voisin libre.\n",r.t,bas,haut);
}
void commandesDansVirage(){
    for(const bool viser:{true,false}){
        Defi d(414,260,D::gauche);
        d.pas(ordre(true,true));
        unsigned volEnRotation=0,prises=0,sorties=0,budget=0;
        for(int t=0;t<1000&&!d.etat().tenue&&!d.etat().termine;++t){
            const auto a=d.etat();const auto normale=avant(a.raquette);
            const bool revient=dot(a.vitesse,normale)<0.;
            d.pas(ordre(true,revient,0,(!viser&&revient)?1.f:0.f));
            const auto apres=d.etat();
            const auto dn=avant(apres.raquette)-normale;
            if(d.contacts().empty()){
                egal(apres.vitesse,a.vitesse);
                egal(apres.bille,a.bille+a.vitesse*dt);
                if(apres.arc>a.arc&&dot(dn,dn)>1e-10)++volEnRotation;
            }
            for(const auto& evt:d.contacts()){
                budget+=evt.genre==Event::Budget;
                sorties+=evt.genre==Event::Sortie;
                if(evt.genre==Event::Prise){
                    ++prises;
                    assert(apres.arc>a.arc&&dot(dn,dn)>1e-10&&evt.t>0.&&evt.t<dt);
                    egal(evt.position,apres.bille);
                    egal(evt.normale,avant(apres.raquette),1e-6);
                    egal(evt.position,a.bille+a.vitesse*evt.t);
                    std::printf("Prise par commandes en virage : arc %.3f → %.3f cm, dt choc %.9f.\n",a.arc,apres.arc,evt.t);
                }
            }
        }
        assert(volEnRotation>25&&budget==0);
        assert(viser?(prises==1&&sorties==0&&d.etat().tenue):(prises==0&&sorties==1&&d.etat().termine));
        std::printf("Commande %s : %u pas libres réellement en rotation, %u prise, %u sortie.\n",viser?"alignée":"décentrée",volEnRotation,prises,sorties);
    }
}
void renvoiDansVirage(){
    Defi d(414,260,D::gauche);
    d.pas(ordre(true,true));
    for(int t=0;t<1000&&!d.etat().termine;++t){
        const auto debut=d.etat();
        d.pas(ordre(true,false));
        for(auto hit:d.contacts())if(hit.genre==Event::Raquette){
            const auto apres=d.etat();
            assert(d.contacts().size()==1&&apres.arc>debut.arc&&hit.t>0.&&hit.t<dt);
            assert(!apres.tenue&&dot(debut.vitesse,hit.normale)<0.&&dot(apres.vitesse,hit.normale)>0.);
            egal(hit.position,debut.bille+debut.vitesse*hit.t);
            egal(apres.bille,hit.position+apres.vitesse*(dt-hit.t));
            d.pas(ordre(true));
            assert(d.contacts().empty()&&!d.etat().termine);
            egal(d.etat().vitesse,apres.vitesse);
            egal(d.etat().bille,apres.bille+apres.vitesse*dt);
            std::printf("Renvoi sur plaque en rotation : reliquat %.9f s ; prochain pas sans double événement.\n",dt-hit.t);
            return;
        }
    }
    assert(false&&"Le vrai retour n'a pas rencontré la raquette en rotation");
}
void recettesNatives(){
    for(const auto sens:{D::gauche,D::droite,D::monte,D::descend})
    for(const bool rater:{false,true}){
        const auto plan=defirecette::plan(sens);
        assert(plan);
        Defi d(414,260,sens);
        unsigned contacts=0, prises=0, sorties=0, rotationLibre=0;
        const auto attendu=rater?plan->rate:plan->prise;
        for(unsigned t=0;t<attendu;++t){
            const auto e=d.etat();
            d.pas(defirecette::commandes(*plan,t,rater));
            const auto& a=d.etat();
            if(d.contacts().empty()&&!a.tenue){
                egal(a.vitesse,e.vitesse);egal(a.bille,e.bille+e.vitesse*dt);
                if(norme(avant(a.raquette)-avant(e.raquette))>1.e-6)++rotationLibre;
            }
            const auto f=a.oeil;
            egal(f.origine,d.piste()(a.arc).origine);
            const auto pad=d.piste()(a.arc+distanceRaquette);
            egal(a.raquette.origine,pad.placer(a.x,a.y));egal(avant(a.raquette),avant(pad));
            const float x=a.bille.x,y=a.bille.y,z=a.bille.z;
            assert(norme(V{x,y,z}-a.bille)<=defirecette::borneFlottant(x,y,z));
            for(const auto& evt:d.contacts()){
                assert(evt.genre!=Event::Budget);
                if(evt.genre==Event::MurOuSas)++contacts;
                if(evt.genre==Event::Prise||evt.genre==Event::Sortie){
                    assert(a.tick==attendu);
                    prises+=evt.genre==Event::Prise;sorties+=evt.genre==Event::Sortie;
                    if(!rater)assert(std::abs(evt.t-plan->heure)<=dt/65536.);
                    egal(evt.position,a.bille);
                }
            }
        }
        assert(contacts>=1&&rotationLibre>=25);
        assert(rater?(prises==0&&sorties==1&&d.etat().termine): (prises==1&&sorties==0&&d.etat().tenue));
        std::printf("Recette native sens %d, %s : tick %u, %u chocs décor, %u pas en rotation libre, XYZ=(%.6f %.6f %.6f).\n",
             int(sens),rater?"raté":"prise",attendu,contacts,rotationLibre,d.etat().bille.x,d.etat().bille.y,d.etat().bille.z);
    }
}
void captureEtLiberation(){
    Defi d(414,260,D::ligne);
    d.pas(ordre(false,true));
    unsigned murs=0,prises=0;
    for(int t=0;t<1600&&!prises&&!d.etat().termine;t++){
        const auto e=d.etat();
        d.pas(ordre(false,e.vitesse.z<0.));
        for(const auto& evt:d.contacts()){
            if(evt.genre==Event::MurOuSas)++murs;
            if(evt.genre==Event::Prise){
                ++prises;assert(d.etat().tenue);
                egal(evt.position,d.etat().bille);
            }
        }
    }
    assert(murs==1&&prises==1&&d.etat().tenue);
    const auto prise=d.etat();
    d.pas(ordre(false,true)); // maintien: ne doit pas relancer
    assert(d.etat().tenue);
    d.pas(ordre(false,false,.03f));
    assert(d.etat().tenue&&d.etat().bille.x>prise.bille.x);
    const auto tenu=d.etat();
    d.pas(ordre(false,true,.03f));
    assert(!d.etat().tenue&&d.contacts()[0].genre==Event::Service);
    egal(d.etat().bille,tenu.bille+avant(tenu.raquette)*vitesseService*dt);
    std::printf("Sas/fond réel : 1 réflexion, 1 prise à la raquette, déplacement tenu puis relance effective.\n");
    Defi manque(414,260,D::ligne);
    manque.pas(ordre(false,true));
    for(int t=0;t<1600&&!manque.etat().termine;t++)manque.pas(ordre(false,true,.9f,.6f));
    assert(manque.etat().termine&&!manque.etat().tenue&&manque.contacts()[0].genre==Event::Sortie);
}
}
// Permet de soumettre les commandes du même défi depuis un fichier ou un
// terminal, sans injecter une pose, un angle, une vitesse ou un événement.
int commandes(std::string_view direction){
    D sens;
    if(direction=="gauche")sens=D::gauche;
    else if(direction=="droite")sens=D::droite;
    else if(direction=="haut")sens=D::monte;
    else if(direction=="bas")sens=D::descend;
    else if(direction=="droit")sens=D::ligne;
    else return 2;
    Defi d(414,260,sens);
    int avance=0,service=0;
    float x=0,y=0;
    std::cerr<<"Commandes par pas : x y avance(0/1) service/prise(0/1)\n";
    for(unsigned n=0;n<21600;++n){
        if(!(std::cin>>x)){if(std::cin.eof())return 0;return 2;}
        if(!(std::cin>>y>>avance>>service)||!std::isfinite(x)||!std::isfinite(y)||
           std::abs(x)>1.f||std::abs(y)>1.f||(avance!=0&&avance!=1)||(service!=0&&service!=1))return 2;
        d.pas(ordre(avance!=0,service!=0,x,y));
        const auto& e=d.etat();
        std::printf("%u arc=%.6f XYZ=(%.6f %.6f %.6f) V=(%.6f %.6f %.6f) tenue=%d\n",
                    e.tick,e.arc,e.bille.x,e.bille.y,e.bille.z,e.vitesse.x,e.vitesse.y,e.vitesse.z,int(e.tenue));
        for(const auto& evt:d.contacts())
            std::printf("  contact=%d t=%.9f XYZ=(%.6f %.6f %.6f)\n",
                        int(evt.genre),evt.t,evt.position.x,evt.position.y,evt.position.z);
        if(e.termine)return 0;
    }
    return 0;
}
int main(int argc,char** argv){
    if(argc==3&&std::string_view{argv[1]}=="--commandes")return commandes(argv[2]);
    if(argc!=1)return 2;
    for(auto sens:{D::gauche,D::droite,D::monte,D::descend})serviceCourbe(sens);
    avanceEtVol();captureEtLiberation();
    rotationIntermediaire();commandesDansVirage();renvoiDansVirage();recettesNatives();
}
