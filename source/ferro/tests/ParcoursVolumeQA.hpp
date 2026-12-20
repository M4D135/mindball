#pragma once
#include "ChallengerCourbe.hpp"
#include <memory>

namespace parcoursvolume {
using challenger::Defi;
using challenger::Event;
inline constexpr double arrivee=6000.;
enum class Issue { EnCours, Arrivee, Rate, Indecidable };
class Parcours {
    const bool mobile;
    std::shared_ptr<Defi> jeu;
    Issue resultat_=Issue::EnCours;
    unsigned reprises_=0;
    std::shared_ptr<Defi> creer()const{
        if(mobile)return std::make_shared<Defi>(414,260,volumecouloir::DirectionBanc::combine,
            std::nullopt,navetterecette::Cas::Ouvert);
        return std::make_shared<Defi>(414,260,volumecouloir::DirectionBanc::combine);
    }
public:
    explicit Parcours(bool ascenseur=false):mobile(ascenseur),jeu(creer()){}
    std::shared_ptr<Defi> instance()const{return jeu;}
    const Defi& defi()const{return *jeu;}
    Issue resultat()const{return resultat_;}
    unsigned reprises()const{return reprises_;}
    void pas(FRicocheyInputFrame in){
        if(resultat_!=Issue::EnCours)return;
        jeu->pas(in);
        if(mobile){
            for(const auto& e:jeu->contacts()){
                if(e.genre==Event::NavetteSuspendue||e.genre==Event::Budget){
                    resultat_=Issue::Indecidable;return;
                }
                if(e.genre==Event::PerteNavette)resultat_=Issue::Rate;
            }
            if(resultat_==Issue::Rate)return;
        }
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
struct Passe {
    using Position=navetteascenseur::Position;
    // Un test de bord indépendant du rayon conservateur du pilote :
    // vrais triangles des portes et tube, vraie plaque et coque,
    // majorant du mouvement continu entre deux commandes.
    const Defi& d;
    std::vector<billemonde::Triangle> matiere;
    unsigned certificats=0;
    explicit Passe(const Defi& jeu):d(jeu){
        using namespace volumecouloir;
        const auto& p=d.piste();
        for(const auto& f:peau(p,414,260,coupesBanc()))billemonde::ajouter(matiere,f);
        for(unsigned j=d.porteMobile()?1:0;j<std::size(portesBanc);++j)
            billemonde::ajouter(matiere,porte(p,414,260,epaisseurBanc,portesBanc[j],ouvertureBanc(j,414,260)));
        billemonde::ajouter(matiere,porte(p,414,260,epaisseurBanc,finBanc-epaisseurBanc,{}));
    }
    bool verifier(const challenger::Etat& a,const challenger::Etat& b){
        if(d.porteMobile()){
            const auto t=d.tempsPorte();
            const auto r=navetteascenseur::avancer(d.piste(),*d.porteMobile(),
                {a.arc,a.x,a.y},{b.arc,b.x,b.y},t-challenger::dt,t);
            if(r.type!=navetteascenseur::Type::Libre)return false;
        }
        const auto k=d.piste().trajet.courbureMax();
        const auto decalage=std::max(std::abs(a.x),std::abs(b.x))+std::max(std::abs(a.y),std::abs(b.y));
        const auto vitesse=std::abs(a.arc-b.arc)*(1.+k*(decalage+214.))+
            std::hypot(a.x-b.x,a.y-b.y);
        auto verifier=[&](auto&& self,double lo,double hi,unsigned profondeur)->bool{
            const auto t=(lo+hi)*.5;
            const Position p{std::lerp(a.arc,b.arc,t),std::lerp(a.x,b.x,t),std::lerp(a.y,b.y,t)};
            const auto marge=navetteascenseur::marge(navetteascenseur::poser(d.piste(),p),matiere).marge;
            if(marge>vitesse*(hi-lo)*.5+.001){++certificats;return true;}
            if(profondeur>=16||marge<0.)return false;
            return self(self,lo,t,profondeur+1)&&self(self,t,hi,profondeur+1);
        };
        return verifier(verifier,0.,1.,0);
    }
};
}
