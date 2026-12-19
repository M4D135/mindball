#pragma once
#include "ChallengerCourbe.hpp"
#include <memory>

namespace parcoursvolume {
using challenger::Defi;
using challenger::Event;
inline constexpr double arrivee=6000.;
enum class Issue { EnCours, Arrivee, Rate, Indecidable };
class Parcours {
    std::unique_ptr<Defi> jeu=creer();
    Issue resultat_=Issue::EnCours;
    unsigned reprises_=0;
    static std::unique_ptr<Defi> creer(){
        return std::make_unique<Defi>(414,260,volumecouloir::DirectionBanc::combine);
    }
public:
    const Defi& defi()const{return *jeu;}
    Issue resultat()const{return resultat_;}
    unsigned reprises()const{return reprises_;}
    void pas(FRicocheyInputFrame in){
        if(resultat_!=Issue::EnCours)return;
        jeu->pas(in);
        if(jeu->etat().termine){
            const auto& ev=jeu->contacts();
            resultat_=std::count_if(ev.begin(),ev.end(),[](auto e){return e.genre==Event::Sortie;})==1&&
                      std::none_of(ev.begin(),ev.end(),[](auto e){return e.genre==Event::Budget;})
                          ?Issue::Rate:Issue::Indecidable;
        }else if(jeu->etat().arc>=arrivee)resultat_=Issue::Arrivee;
    }
    bool reprendre(){
        // Redépart demandé après une vraie perte, depuis le pont
        // d'origine. Ne jamais transformer un Budget en vie gratuite.
        if(resultat_!=Issue::Rate)return false;
        jeu=creer();
        resultat_=Issue::EnCours;++reprises_;
        return true;
    }
};
// Exemple de joueur CPU limité aux commandes de la vue. Il estime une
// interception en ligne droite, mais ignore les futurs contacts : on
// n'introduit ni contraintes de vitesse ni états de balle artificiels.
struct Pilote {
    unsigned services=0,tenu=0;
    FRicocheyInputFrame lire(const Defi& d){
        using volumecouloir::avant;
        using volumecouloir::enVue;
        const auto a=d.etat();
        const auto f=d.piste()(a.arc+challenger::distanceRaquette);
        const auto n=avant(f);
        const auto vue=enVue(f,a.bille);
        const double relatif=dot(a.vitesse,n)-500.;
        FRicocheyInputFrame in;
        in.bPaddleAbsolute=in.bAdvance=true;
        if(a.tenue){
            in.bLaunch=services==0||tenu>=30;
            ++tenu;
        }else if(dot(a.vitesse,n)<-50.&&vue.z>0.&&vue.z<1000.){
            const auto profondeur=[&](double t){
                return enVue(d.piste()(a.arc+challenger::distanceRaquette+500.*t),a.bille+a.vitesse*t).z-challenger::R;
            };
            double a0=0.,b=std::min(.9,std::max(.02,(vue.z-challenger::R)/-relatif*1.6));
            for(int i=0;i<14;++i){const auto m=(a0+b)*.5;if(profondeur(m)>0.)a0=m;else b=m;}
            const auto point=enVue(d.piste()(a.arc+challenger::distanceRaquette+500.*a0),a.bille+a.vitesse*a0);
            in.PaddleX=float(std::clamp(point.x/309.,-.95,.95));
            in.PaddleY=float(std::clamp(-point.y/155.,-.95,.95));
            in.bLaunch=true;
        }
        return in;
    }
    void observer(const Defi& d){
        for(const auto& evt:d.contacts()){
            if(evt.genre==Event::Service){++services;tenu=0;}
            if(evt.genre==Event::Prise)tenu=0;
        }
    }
};
}
