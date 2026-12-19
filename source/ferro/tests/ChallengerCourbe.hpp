#pragma once
#include "BalayageBilleMonde.hpp"
#include "RicocheyOriginalArtSpec.h"
#include "RicocheySimulation.h"
#include <cassert>

// Passerelle QA de commandes, sans intégration à l'application.
// Avance avec la bille tenue. En vol, centre de raquette mobile dans
// un seul plan droit par pas : aucun calcul de balayage rotatif inventé.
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
enum class Event { Service, MurOuSas, Raquette, Prise, Sortie, Budget };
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
    Etat e;
    std::vector<Contact> journal;
    Repere poserRaquette(double arc,double x,double y)const{
        auto f=trajet(arc+distanceRaquette);
        f.origine=f.placer(x,y);
        return f;
    }
    static auto plaque(Repere f){
        const auto m=largeurRaquette;
        const auto a=f.placer(-m,-m),b=f.placer(m,-m),c=f.placer(m,m),d=f.placer(-m,m);
        return std::array<Triangle,2>{{{a,b,c},{a,c,d}}};
    }
    bool deplacementTenu(Repere h)const{
        return !billemonde::balayer(e.bille,h.placer(tenueX,tenueY)+avant(h)*R,R,triangles);
    }
    void ajouter(Event genre,double temps,V normale={}){
        journal.push_back({genre,temps,e.bille,normale});
    }
public:
    Defi(float demiL,float demiH,volumecouloir::DirectionBanc direction)
        :w(demiL),h(demiH),trajet(w,h,direction){
        using namespace volumecouloir;
        for(const auto& face:peau(trajet,w,h,coupesBanc()))billemonde::ajouter(triangles,face);
        for(std::size_t i=0;i<std::size(portesBanc);++i)
            billemonde::ajouter(triangles,porte(trajet,w,h,float(epaisseurBanc),
                                  portesBanc[i],ouvertureBanc(i,w,h)));
        billemonde::ajouter(triangles,porte(trajet,w,h,float(epaisseurBanc),finBanc-epaisseurBanc,{}));
        e.oeil=trajet(0.);
        e.raquette=poserRaquette(0.,0.,0.);
        e.bille=e.raquette.placer(tenueX,tenueY)+avant(e.raquette)*R;
    }
    const Etat& etat()const{return e;}
    const auto& contacts()const{return journal;}
    const auto& piste()const{return trajet;}
    // BLaunch = service de la bille déjà tenue ; sur un vrai retour,
    // maintien de bLaunch = prise. Sans maintenir : renvoi sur la plaque.
    void pas(FRicocheyInputFrame in){
        journal.clear();if(e.termine)return;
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
        if(e.tenue){
            const auto arc=std::min(e.arc+double(in.bAdvance)*volumecouloir::vitesseBanc*dt,
                     volumecouloir::finBanc-volumecouloir::epaisseurBanc-distanceRaquette-2.*R-4.);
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
            // Les droites permettent le vrai déplacement simultané :
            // plaque et oeil translatés de la géométrie native; la bille
            // ne reçoit aucun terme de vitesse de navette.
            const auto prochaine=e.arc+volumecouloir::vitesseBanc*dt;
            const auto futur=poserRaquette(prochaine,x,y);
            const auto delta=futur.origine-ancien.origine;
            const auto oeil=trajet(prochaine);
            const auto orientation=avant(futur)-avant(ancien);
            if(in.bAdvance&&prochaine+distanceRaquette<volumecouloir::finBanc-volumecouloir::epaisseurBanc&&
               dot(orientation,orientation)<1e-22&&
               !billemonde::balayer(ancien.origine,ancien.origine+delta,largeurRaquette*std::sqrt(2.),triangles)&&
               !billemonde::balayer(e.oeil.origine,oeil.origine,18.,triangles)){
                e.arc=prochaine;e.oeil=oeil;
            }
            e.x=x;e.y=y;e.raquette=poserRaquette(e.arc,x,y);
        }
        // Le pas du service débute à la position exacte de libération.
        // En vol, la plaque est translatée, jamais tournée en cachette.
        const bool service=!journal.empty()&&journal.back().genre==Event::Service;
        const auto base=service?e.raquette:ancien;
        const auto mouvement=e.raquette.origine-base.origine;
        const auto plate=plaque(base);
        double temps=0.;
        for(int i=0;i<8&&temps<dt;++i){
            const auto duree=dt-temps;
            const auto position=e.bille;
            const auto cible=position+e.vitesse*duree;
            const auto matiere=billemonde::balayer(position,cible,R,triangles);
            // Changer seulement l'observateur du test plaque: on retire
            // la translation de chaque extrémité, pas à l'état de bille.
            auto raquette=billemonde::balayer(position-mouvement*(temps/dt),cible-mouvement,R,plate);
            if(raquette&&dot(raquette->normale,avant(base))<.5)raquette.reset();
            const auto porteAvant=matiere&&(!raquette||matiere->t<=raquette->t+1e-10);
            const auto contact=porteAvant?matiere:raquette;
            if(!contact){
                e.bille=cible;
                if(volumecouloir::enVue(e.raquette,e.bille).z< -2.*R){
                    ajouter(Event::Sortie,dt);e.termine=true;
                }
                return;
            }
            temps+=contact->t*duree;
            e.bille=position+(cible-position)*contact->t;
            if(!porteAvant&&in.bLaunch&&std::abs(dot(avant(base),(e.bille-(base.origine+mouvement*(temps/dt))))-R)<1e-6){
                // Fixer à l'endroit touché; pas de téléportation vers le
                // centre de la raquette au moment du contact.
                auto f=base;f.origine=f.origine+mouvement*(temps/dt);
                const auto local=volumecouloir::enVue(f,e.bille);
                tenueX=local.x;tenueY=local.y;
                e.x=dot(f.origine-trajet(e.arc+distanceRaquette).origine,f.x);
                e.y=dot(f.origine-trajet(e.arc+distanceRaquette).origine,f.y);
                e.raquette=f;
                e.tenue=true;e.vitesse={};
                ajouter(Event::Prise,temps,contact->normale);
                return;
            }
            const auto v=e.vitesse;
            e.vitesse=v-contact->normale*(2.*dot(v,contact->normale));
            ajouter(porteAvant?Event::MurOuSas:Event::Raquette,temps,contact->normale);
            // Pas de décalage d'artifice : le sweep ignore le contact
            // au temps zéro seulement s'il est déjà séparant.
        }
        if(temps<dt){ajouter(Event::Budget,temps);e.termine=true;return;}
    }
private:
    double tenueX=0.,tenueY=0.;
    bool launchPresse=false;
};
}
