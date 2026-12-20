#pragma once
#ifdef RICOCHEY_VIRAGES_LOCAL
#include "../FixeVirages.hpp"
#endif
#include "RaquetteContinue.hpp"
#include "NavetteVolumeRecette.hpp"
#include "RicocheyOriginalArtSpec.h"
#include "RicocheySimulation.h"
#include <cassert>

// Passerelle QA de commandes, sans intégration à l'application.
// En vol, l’œil et la raquette se déplacent et tournent sur le repère
// réel. La bille en vol reste dans le monde, sans transport par le rail.
namespace challenger {
using V=billemonde::V;
using volumecouloir::dot;
using volumecouloir::avant;
using volumecouloir::Repere;
using billemonde::Triangle;
using billemonde::Impact;
inline constexpr double R=FRicocheyOriginalArtSpec::BallGameplayRadius;
inline constexpr double dt=FRicocheySimulation::FixedDeltaSeconds;
inline constexpr double distanceRaquette=382., vitesseService=1120., largeurRaquette=105.;
enum class Event { Service, MurOuSas, Raquette, Prise, Sortie, Budget, Ascenseur, BordNavette, PerteNavette, NavetteSuspendue };
struct Contact {Event genre;double t;V position,normale;};
struct Etat {
    unsigned tick=0;
    double arc=0.,x=0.,y=0.;
    Repere oeil,raquette;
    V bille,vitesse{};
    bool tenue=true,termine=false;
};
class Defi {
    using PoseBanc=volumecouloir::PoseBanc;
    const float w,h;
    const PoseBanc trajet;
    std::vector<Triangle> triangles;
    std::optional<sasmobilemonde::Ascenseur> ascenseur;
    std::optional<navetteascenseur::Tentative> navette;
    bool parcoursMobile=false;
    double origineTemps=0.;
    Etat e;
    std::vector<Contact> journal;
    Repere poserRaquette(double arc,double x,double y)const{
        auto f=trajet(arc+distanceRaquette);
        f.origine=f.placer(x,y);
        return f;
    }
    bool deplacementTenu(Repere h)const{
        return !billemonde::balayer(e.bille,h.placer(tenueX,tenueY)+avant(h)*R,R,triangles);
    }
    void ajouter(Event genre,double temps,V normale={}){
        journal.push_back({genre,temps,e.bille,normale});
    }
public:
    Defi(const Defi&)=delete; // l'ascenseur référence le trajet de ce défi
    Defi& operator=(const Defi&)=delete;
    Defi(float demiL,float demiH,volumecouloir::DirectionBanc direction,
         std::optional<ascenseurrecette::Phase> variante={},std::optional<navetterecette::Cas> varianteNavette={})
        :w(demiL),h(demiH),trajet(w,h,direction){
        using namespace volumecouloir;
#ifdef RICOCHEY_VIRAGES_LOCAL
        const auto* fixe=(virageslocal::cache()&&w==414&&h==260&&direction==DirectionBanc::combine&&
                          varianteNavette==navetterecette::Cas::Ouvert&&!variante)?&virageslocal::fixe():nullptr;
        if(fixe){
            for(const auto& face:fixe->parois)billemonde::ajouter(triangles,face);
        }else
#endif
        for(const auto& face:peau(trajet,w,h,coupesBanc()))billemonde::ajouter(triangles,face);
        if(variante||varianteNavette){
            parcoursMobile=direction==DirectionBanc::combine&&varianteNavette.has_value();
            if(!parcoursMobile&&direction!=DirectionBanc::gauche)throw std::invalid_argument("Ascenseur : défi gauche uniquement");
            auto g=ascenseurrecette::porte();
            const auto front=ascenseurrecette::couture-g.Thickness*.5;
            ascenseur.emplace(trajet,w,h,front,std::move(g));
            origineTemps=varianteNavette?navetterecette::origine(*varianteNavette,*ascenseur):
                ascenseurrecette::origine(*variante,*ascenseur);
            if(varianteNavette)navette.emplace(trajet,*ascenseur,navetteascenseur::Position{},origineTemps);
        }
#ifdef RICOCHEY_VIRAGES_LOCAL
        if(fixe){
            for(std::size_t i=1;i<fixe->sas.size();++i)billemonde::ajouter(triangles,fixe->sas[i]);
        }else
#endif
        {
        for(std::size_t i=ascenseur?1:0;i<std::size(portesBanc);++i)
            billemonde::ajouter(triangles,porte(trajet,w,h,float(epaisseurBanc),
                                  portesBanc[i],ouvertureBanc(i,w,h)));
        billemonde::ajouter(triangles,porte(trajet,w,h,float(epaisseurBanc),finBanc-epaisseurBanc,{}));
        }
        e.oeil=trajet(0.);
        e.raquette=poserRaquette(0.,0.,0.);
        e.bille=e.raquette.placer(tenueX,tenueY)+avant(e.raquette)*R;
    }
    const Etat& etat()const{return e;}
    const auto& contacts()const{return journal;}
    const auto& piste()const{return trajet;}
    const auto& porteMobile()const{return ascenseur;}
    bool coqueVisible()const{return !navette||!navette->perdue();}
    double tempsPorte()const{return origineTemps+e.tick*dt;}
    double arcMaxMobile()const{
        return ascenseur&&(!parcoursMobile||navette)?ascenseur->front()-distanceRaquette-2.*R-6.:
            volumecouloir::finBanc-volumecouloir::epaisseurBanc-distanceRaquette-2.*R-4.;
    }
    // BLaunch = service de la bille déjà tenue ; sur un vrai retour,
    // maintien de bLaunch = prise. Sans maintenir : renvoi sur la plaque.
    void pas(FRicocheyInputFrame in){
        journal.clear();if(e.termine)return;
        const auto debutPas=e;
        ++e.tick;
        const bool frontService=in.bLaunch&&!launchPresse;
        launchPresse=in.bLaunch;
        if(!std::isfinite(in.PaddleX)||!std::isfinite(in.PaddleY))return;
        const auto cible=[](double u,double demi,double courant,bool absolu){
            const auto v=std::clamp(u,-1.,1.);
            return absolu?v*demi:std::clamp(courant+12.*v,-demi,demi);
        };
        auto x=cible(in.PaddleX,w-largeurRaquette,e.x,in.bPaddleAbsolute);
        auto y=cible(-in.PaddleY,h-largeurRaquette,e.y,in.bPaddleAbsolute);
        const auto limit=[](double courant,double souhaite){return courant+std::clamp(souhaite-courant,-12.,12.);};
        x=limit(e.x,x);y=limit(e.y,y);
        const auto ancien=e.raquette;
        const bool avantPerte=coqueVisible();
        double tempsPerte=avantPerte?dt:0.;
        bool service=false;
        // Passé le dos de la porte et le rayon de la coque, la suite
        // réutilise les contrôles des quatre sas fixes. La bille conserve
        // le balayage de l'ascenseur, même sur une trajectoire de retour.
        if(parcoursMobile&&navette&&coqueVisible()&&!navette->suspendue()&&
           e.arc>ascenseur->front()+ascenseur->epaisseur()+navetteascenseur::rayonCoque+20.)
            navette.reset();
        if(navette){
            navette->pas(in.bAdvance&&e.arc+volumecouloir::vitesseBanc*dt<(e.tenue?arcMaxMobile():navetterecette::cap),x,y);
            const auto pose=navette->pose();
            e.arc=pose.s;e.x=pose.x;e.y=pose.y;
            e.oeil=trajet(e.arc);e.raquette=poserRaquette(e.arc,e.x,e.y);
            if(const auto& signal=navette->signal()){
                const double t=std::clamp(signal->temps-(origineTemps+debutPas.tick*dt),0.,dt);
                if(signal->genre==navetteascenseur::Signal::Bord)ajouter(Event::BordNavette,t);
                else if(signal->genre==navetteascenseur::Signal::Perte){
                    tempsPerte=t;ajouter(Event::PerteNavette,t);
                }else ajouter(Event::NavetteSuspendue,t);
            }
            if(e.tenue){
                // Une bille tenue n'est pas réapparue lors d'une perte.
                // Dans la recette cette situation n'arrive pas : on a
                // servi à l'entrée, loin de l'ascenseur.
                if(!coqueVisible()){e.termine=true;return;}
                e.bille=e.raquette.placer(tenueX,tenueY)+avant(e.raquette)*R;
                if(!frontService)return;
                e.tenue=false;e.vitesse=avant(e.raquette)*vitesseService;
                ajouter(Event::Service,0.,avant(e.raquette));service=true;
            }
        }else if(e.tenue){
            const auto arc=std::min(e.arc+double(in.bAdvance)*volumecouloir::vitesseBanc*dt,
                     arcMaxMobile());
            const auto demande=poserRaquette(arc,x,y);
            if(deplacementTenu(demande)){
                e.arc=arc;e.x=x;e.y=y;
                e.oeil=trajet(e.arc);e.raquette=demande;
                e.bille=e.raquette.placer(tenueX,tenueY)+avant(e.raquette)*R;
            }
            if(!frontService)return;
            e.tenue=false;e.vitesse=avant(e.raquette)*vitesseService;
            ajouter(Event::Service,0.,avant(e.raquette));
        }else{
            // Tester l’enveloppe de navette sur la vraie géométrie :
            // l’orientation autorisée n’influence jamais la bille libre.
            const auto prochaine=e.arc+volumecouloir::vitesseBanc*dt;
            const auto futur=poserRaquette(prochaine,x,y);
            const auto delta=futur.origine-ancien.origine;
            const auto oeil=trajet(prochaine);
            // Rayon extérieur + longueur max du petit écart à la corde.
            const double marge=normeMaxCoque(debutPas.arc,prochaine,x,y);
            const bool dansVolume=ascenseur&&!parcoursMobile?prochaine<=arcMaxMobile():
                prochaine+distanceRaquette<volumecouloir::finBanc-volumecouloir::epaisseurBanc;
            if(in.bAdvance&&dansVolume&&
               !billemonde::balayer(ancien.origine,ancien.origine+delta,largeurRaquette*std::sqrt(2.)+marge,triangles)&&
               !billemonde::balayer(e.oeil.origine,oeil.origine,18.+marge,triangles)){
                e.arc=prochaine;e.oeil=oeil;
            }
            e.x=x;e.y=y;e.raquette=poserRaquette(e.arc,x,y);
        }
        service=service||(!journal.empty()&&journal.back().genre==Event::Service);
        const auto depart=service?e:debutPas;
        const auto fin=e;
        const auto f=[&](double t){
            const auto u=t/dt;
            return poserRaquette(std::lerp(depart.arc,fin.arc,u),std::lerp(depart.x,fin.x,u),std::lerp(depart.y,fin.y,u));
        };
        const double ds=(fin.arc-depart.arc)/dt;
        const double k=trajet.trajet.courbureMax();
        const double decalage=std::max(std::abs(depart.x),std::abs(fin.x))+
                              std::max(std::abs(depart.y),std::abs(fin.y));
        const double lateral=std::hypot(fin.x-depart.x,fin.y-depart.y)/dt;
        const double Lpad=ds*(1.+k*(decalage+2.*largeurRaquette))+lateral;
        double temps=0.;
        for(int i=0;i<8&&temps<dt;++i){
            const auto duree=dt-temps;
            const auto position=e.bille;
            const auto cible=position+e.vitesse*duree;
            auto matiere=billemonde::balayer(position,cible,R,triangles);
            auto limite=matiere?temps+matiere->t*duree:dt;
            const double phasePas=origineTemps+debutPas.tick*dt;
            bool mobileAvant=false;
            if(ascenseur&&limite>temps){
                const auto q=position+e.vitesse*(limite-temps);
                if(ascenseur->peutToucher(position,q,R)&&!ascenseur->quitteFaceAvant(position,q,R)&&
                   !ascenseur->quitteLevreHaute(position,q,phasePas+temps,phasePas+limite,R)){
                    const auto m=ascenseur->balayage(position,e.vitesse,phasePas+temps,phasePas+limite,R);
                    if(m.type==sasmobilemonde::Resultat::Incertain){
                        e=debutPas;e.termine=true;journal.clear();ajouter(Event::Budget,temps);return;
                    }
                    if(m.type==sasmobilemonde::Resultat::Contact){
                        limite=m.t-phasePas;
                        matiere=Impact{(limite-temps)/duree,m.centre,m.point,m.normale};
                        mobileAvant=true;
                    }
                }
            }
            const auto pose=f(temps);
            const auto delta=position-pose.origine;
            const auto n=avant(pose);
            const double v=std::sqrt(dot(e.vitesse,e.vitesse));
            const double rotation=ds*k;
            // Prouver la séparation d'une balle sur la face qui repart
            // vers l'avant : borne de dérivée de (P-centre) . normale,
            // valable même pendant la rotation du plan sur ce pas.
            const double baisse=v*rotation*duree+ds*(1.+decalage*k)+
                (std::sqrt(dot(delta,delta))+(v+Lpad)*duree)*rotation;
            const bool separe=dot(delta,n)>=R-1e-9&&dot(e.vitesse,n)>baisse+1e-8;
            raquettecontinue::Resultat r;
            const auto finRaquette=std::min(limite,tempsPerte);
            if(!separe&&finRaquette>temps)
                r=raquettecontinue::balayer(position,e.vitesse,temps,finRaquette,largeurRaquette,R,v+Lpad,f);
            if(r.statut==raquettecontinue::Resultat::Incertain){
                // Conserver l'état avant le pas : rien ne traverse une
                // raquette sur un résultat numériquement indécidable.
                e=debutPas;e.termine=true;journal.clear();ajouter(Event::Budget,temps);return;
            }
            auto raquette=r.statut==raquettecontinue::Resultat::Contact?
                std::optional<Impact>{{(r.t-temps)/duree,r.centre,r.point,r.normale}}:std::nullopt;
            if(raquette&&dot(raquette->normale,avant(f(r.t)))<.5)raquette.reset();
            const auto porteAvant=matiere&&(!raquette||matiere->t<=raquette->t+1e-10);
            const auto contact=porteAvant?matiere:raquette;
            if(!contact){
                e.bille=cible;
                if(coqueVisible()&&volumecouloir::enVue(e.raquette,e.bille).z< -2.*R){
                    ajouter(Event::Sortie,dt);e.termine=true;
                }
                return;
            }
            temps+=contact->t*duree;
            e.bille=position+(cible-position)*contact->t;
            const auto auContact=f(temps);
            const auto local=volumecouloir::enVue(auContact,e.bille);
            if(!porteAvant&&!navette&&in.bLaunch&&std::abs(local.z-R)<1e-6){
                tenueX=local.x;tenueY=local.y;
                e.arc=std::lerp(depart.arc,fin.arc,temps/dt);
                e.x=std::lerp(depart.x,fin.x,temps/dt);e.y=std::lerp(depart.y,fin.y,temps/dt);
                e.oeil=trajet(e.arc);e.raquette=auContact;
                e.tenue=true;e.vitesse={};
                ajouter(Event::Prise,temps,contact->normale);
                return;
            }
            V vitesseMateriau{};
            if(porteAvant&&mobileAvant)vitesseMateriau=ascenseur->vitesseMatiere(contact->point,phasePas+temps);
            if(!porteAvant){
                const auto p=volumecouloir::enVue(auContact,contact->point);
                const auto a=std::max(0.,temps-1e-6),b=std::min(dt,temps+1e-6);
                if(b>a)vitesseMateriau=(f(b).placer(p.x,p.y)-f(a).placer(p.x,p.y))*(1./(b-a));
            }
            const auto vrel=e.vitesse-vitesseMateriau;
            e.vitesse=e.vitesse-contact->normale*(2.*dot(vrel,contact->normale));
            ajouter(porteAvant?(mobileAvant?Event::Ascenseur:Event::MurOuSas):Event::Raquette,temps,contact->normale);
            // Pas de décalage d'artifice : le sweep ignore le contact
            // au temps zéro seulement s'il est déjà séparant.
        }
        if(temps<dt){ajouter(Event::Budget,temps);e.termine=true;return;}
    }
private:
    double normeMaxCoque(double ancien,double fin,double x,double y)const{
        // La distance à la corde est au plus le plus court trajet
        // depuis une extrémité : 1/2 du majorant de longueur du chemin.
        const auto ep=std::max(std::abs(e.x),std::abs(x))+std::max(std::abs(e.y),std::abs(y));
        return .5*((fin-ancien)*(1.+ep*trajet.trajet.courbureMax())+std::hypot(x-e.x,y-e.y));
    }
    double tenueX=0.,tenueY=0.;
    bool launchPresse=false;
};
}
