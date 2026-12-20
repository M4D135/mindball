#pragma once
#include "ParcoursVolumeQA.hpp"
#include <cstdio>
#include <stdexcept>

namespace raccordqa {
using namespace parcoursvolume;
inline void exiger(bool b,const char* message){
    if(!b)throw std::runtime_error(message);
}
struct Ordre {
    int x,y;
    bool avance,action;
    FRicocheyInputFrame lire()const{
        FRicocheyInputFrame in{};
        in.bPaddleAbsolute=true;
        in.bAdvance=avance;in.bLaunch=action;
        in.PaddleX=float(x-320)/320.f;in.PaddleY=float(207-y)/207.f;
        return in;
    }
};
// Les deux fenêtres QA reçoivent les mêmes pixels entiers de 640 x 414.
struct Sequence {
    Parcours course{true};
    Pilote pilote;
    std::unique_ptr<Passe> passe=std::make_unique<Passe>(course.defi());
    unsigned pertes=0,prises=0,services=0,chocs=0,libres=0,raccords=0,portes=0;
    unsigned plaque=0,coque=0;
    bool fin()const{return course.resultat()==Issue::Arrivee;}
    bool perdu()const{return course.resultat()==Issue::Rate;}
    void reprendre(){
        exiger(perdu()&&pertes==1&&course.defi().etat().tick==521,"Rate attendu au pas 521");
        course.pas({});
        exiger(course.defi().etat().tick==521,"Redepart automatique");
        passe.reset();
        exiger(course.reprendre()&&!course.reprendre(),"Reprise non unique");
        passe=std::make_unique<Passe>(course.defi());
        const auto& e=course.defi().etat();
        exiger(e.arc==0.&&e.tick==0&&e.tenue&&course.defi().coqueVisible(),"Depart invalide");
    }
    Ordre commande(){
        const auto& d=course.defi();
        const auto t=d.etat().tick;
        if(!course.reprises())return t?Ordre{560,31,false,false}:Ordre{320,207,false,true};
        auto in=pilote.lire(d);
        if(t<251)in=navetterecette::commande(navetterecette::Cas::Ouvert,t);
        return {320+int(std::round(in.PaddleX*320)),207-int(std::round(in.PaddleY*207)),in.bAdvance,in.bLaunch};
    }
    void pas(Ordre o,const FRicocheyInputFrame& in){
        const auto ref=o.lire();
        exiger(in.bPaddleAbsolute&&in.PaddleX==ref.PaddleX&&in.PaddleY==ref.PaddleY&&
               in.bLaunch==ref.bLaunch&&in.bAdvance==ref.bAdvance&&!in.bGodMode&&in.TravelLimit<0.,
               "Divergence de commande native");
        const auto& d=course.defi();
        const auto a=d.etat();
        course.pas(in);
        const auto& b=d.etat();
        exiger(b.tick==a.tick+1&&b.tick<=2000&&b.arc>=a.arc&&b.arc-a.arc<=500.*challenger::dt+1e-8,"Avance invalide");
        if(!passe->verifier(a,b)){
            std::fprintf(stderr,"Intervalle refuse t%u s=%.8f\n",b.tick,b.arc);
            throw std::runtime_error("Coque ou plaque non certifiee");
        }
        if(course.reprises())pilote.observer(d);
        unsigned mask=0;
        for(const auto& c:d.contacts()){
            mask|=1u<<unsigned(c.genre);
            if(c.genre==Event::Sortie)++pertes;
            else if(c.genre==Event::Service)++services;
            else if(c.genre==Event::Prise)++prises;
            else if(c.genre==Event::MurOuSas)++chocs;
            else throw std::runtime_error("Signal inattendu dans le parcours libre");
        }
        const auto& asc=*d.porteMobile();
        const auto dos=asc.front()+asc.epaisseur();
        auto franchit=[&](double s){return a.arc<s&&b.arc>=s;};
        plaque+=franchit(dos-challenger::distanceRaquette+navetteascenseur::demiEpaisseur);
        coque+=franchit(dos+navetteascenseur::rayonCoque);
        for(auto s:volumecouloir::raccordsBanc)raccords+=franchit(s);
        for(unsigned j=1;j<std::size(volumecouloir::portesBanc);++j)
            portes+=franchit(volumecouloir::portesBanc[j]+volumecouloir::epaisseurBanc);
        if(!a.tenue&&!b.tenue&&d.contacts().empty()){
            exiger(a.vitesse==b.vitesse&&sasmobilemonde::norme(b.bille-(a.bille+a.vitesse*challenger::dt))<1e-8,
                   "Deviation XYZ sans contact");
            ++libres;
        }
        std::printf("TRACE %u %u %d %d %d %d %u %d %.17g %.17g %.17g %.17g %.17g %.17g %.17g %.17g %.17g %.17g\n",
            course.reprises(),b.tick,o.x,o.y,int(o.avance),int(o.action),mask,int(b.tenue),b.arc,b.x,b.y,
            b.bille.x,b.bille.y,b.bille.z,b.vitesse.x,b.vitesse.y,b.vitesse.z,double(asc.ouverture(d.tempsPorte()).Y));
    }
    bool photo()const{
        const auto t=course.defi().etat().tick;
        return course.reprises()?(t==1||t==96||t==144||t==216||t==351||t==840||fin()):perdu();
    }
    void valider()const{
        exiger(fin()&&course.reprises()==1&&pertes==1&&plaque==1&&coque==1&&portes==4&&raccords==4&&
               services==4&&prises==3&&libres>1500&&course.defi().etat().tick==1497,"Parcours incomplet");
        std::printf("PASS 521 + 1497 pas, pertes=%u services=%u prises=%u fixes=%u libres=%u plaque=%u coque=%u raccords=%u sas fixes=%u\n",
                    pertes,services,prises,chocs,libres,plaque,coque,raccords,portes);
    }
};
}
