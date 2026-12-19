#include "ChallengerCourbe.hpp"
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
}
