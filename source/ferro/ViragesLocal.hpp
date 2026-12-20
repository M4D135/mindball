#pragma once
#include "Son.hpp"
#include <cstdlib>
#include <chrono>
#include <thread>
#include "tests/RaccordQA.hpp"

// Même parcours en jeu libre et en recette. Seule la recette dispose
// d'un second exemplaire piloté, témoin des entrées du menu natif.
namespace virageslocal {
using parcoursvolume::Issue;
using raccordqa::exiger;
struct Session {
    Horloge::time_point debut=Horloge::now();
    parcoursvolume::Parcours course{true};
    std::unique_ptr<raccordqa::Sequence> temoin;
    raccordqa::Ordre ordre{};
    bool padAvance=false,padAction=false,stick=false,front=false;
    int px=320,py=207;
    bool controleSon=false,muetQA=false;
    unsigned sons=0;
    void pad(double x,double y,bool avance,bool action){
        if(x||y)stick=true;
        px=320+int(std::round(320*std::clamp(x,-1.,1.)));
        py=207-int(std::round(207*std::clamp(y,-1.,1.)));
        front|=action&&!padAction;
        padAvance=avance;padAction=action;
    }
    void relacher(){
        padAvance=padAction=stick=front=false;
    }
    void appliquer(FRicocheyInputFrame& in){
        if(stick){
            in.bPaddleAbsolute=true;
            in.PaddleX=float(px-320)/320.f;in.PaddleY=float(207-py)/207.f;
        }
        in.bAdvance|=padAvance;in.bLaunch|=padAction||front;front=false;
    }
    // Le consommateur PCM de recette ne coexiste jamais avec la sortie matérielle.
    static float crete(){
        float pcm[1024]{};
        son::detail::melanger(pcm,512);
        float pic=0;
        for(float v:pcm){exiger(std::isfinite(v),"PCM invalide");pic=std::max(pic,std::abs(v));}
        return pic;
    }
    void silence(){
        relacher();son::couperVirage();
        if(controleSon)exiger(crete()==0,"Effet persistant en pause");
    }
    void verifierSon(const char* nom){
        if(!controleSon)return;
        if(muetQA){
            exiger(!crete(),"Effet audible en mode muet");
            ++sons;return;
        }
        float pic=0;
        for(int i=0;i<500&&!pic;++i){
            pic=crete();
            if(!pic)std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
        exiger(pic>0,"Signal PCM absent");
        std::printf("PCM %s %u %.8f\n",nom,course.defi().etat().tick,pic);
        ++sons;
    }
    void audio(){
        using E=challenger::Event;
        for(const auto& contact:course.defi().contacts()){
            if(controleSon){son::couperVirage();exiger(!crete(),"Voix precedente");}
            switch(contact.genre){
                case E::Service:son::lancer();verifierSon("service");break;
                case E::Prise:case E::Raquette:
                    son::impactVirage(true,false);verifierSon(contact.genre==E::Prise?"prise":"raquette");break;
                case E::BordNavette:case E::Ascenseur:case E::MurOuSas:
                    son::impactVirage(false,contact.genre!=E::MurOuSas);verifierSon("impact");break;
                case E::Sortie:case E::PerteNavette:
                    son::interface(ERicocheyStinger::LifeLost);verifierSon("perte");break;
                default:break;
            }
        }
        if(arrivee()){
            if(controleSon){son::couperVirage();exiger(!crete(),"Voix a l'arrivee");}
            son::interface(ERicocheyStinger::StageClear);verifierSon("arrivee");
        }
    }
    ~Session(){son::couperVirage();if(controleSon)son::detail::arreter();}
    explicit Session(bool verifier){
        const auto creation=ms(debut);
        controleSon=verifier&&std::getenv("RICOCHEY_QA_PAD_SON");
        if(controleSon){
            muetQA=std::getenv("RICOCHEY_QA_PAD_MUET")!=nullptr;
            son::detail::demarrer();
            exiger(!crete(),"Effet au titre");
        }
        const auto t=Horloge::now();
        if(verifier)temoin=std::make_unique<raccordqa::Sequence>();
        if(mesures())std::printf("PROFIL entree jeu %.6f temoin %.6f\n",creation,ms(t));
    }
    bool arrivee()const{return course.resultat()==Issue::Arrivee;}
    bool perdu()const{return course.resultat()==Issue::Rate;}
    bool arret()const{return course.resultat()!=Issue::EnCours;}
    bool reprendre(){
        const auto t=Horloge::now();
        if(!course.reprendre())return false;
        const auto creation=ms(t);
        relacher();
        const auto t2=Horloge::now();
        if(temoin)temoin->reprendre();
        if(mesures())std::printf("PROFIL reprise jeu %.6f temoin %.6f\n",creation,ms(t2));
        return true;
    }
    raccordqa::Ordre suivant(){return ordre=temoin->commande();}
    void pas(FRicocheyInputFrame in){
        if(arret())return;
        appliquer(in);
        const bool chrono=mesures()&&course.defi().etat().tick<2;
        const auto t=chrono?Horloge::now():Horloge::time_point{};
        course.pas(in);
        if(chrono)std::printf("PROFIL pas %u %u %.6f\n",course.reprises(),course.defi().etat().tick,ms(t));
        audio();
        const auto& d=course.defi();
        if(!temoin)return;
        temoin->pas(ordre,in);
        const auto& b=temoin->course.defi().etat();
        const auto& a=d.etat();
        exiger(a.tick==b.tick&&a.arc==b.arc&&a.x==b.x&&a.y==b.y&&a.tenue==b.tenue&&
               a.bille==b.bille&&a.vitesse==b.vitesse&&course.resultat()==temoin->course.resultat(),
               "Le jeu et le parcours de reference divergent");
        if(arrivee())temoin->valider();
    }
};
}
