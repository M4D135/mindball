#pragma once
#include "Partie.hpp"
#include <algorithm>
#include <array>
#include <cmath>

namespace realisationdemo {
enum class Genre { Cockpit, Poursuite, Laterale, Passage, Baie };
struct Point {float x=0,y=0,z=0;};
// La raquette est à Travel. Le pilote reste au poste de pilotage situé
// derrière elle ; placer l'origine de la coque sur la raquette la traverse.
inline constexpr float reculNavette=195.f; // indépendant du zoom et du boost
inline float positionNavette(const Partie& p){
    return float(p.etat().Travel)-reculNavette;
}
struct Plan {
    Genre genre=Genre::Cockpit;
    Point oeil{};
    float lacet=0,tangage=0,focale=0;
    explicit operator bool() const{return genre!=Genre::Cockpit;}
};
constexpr int cockpitMinimum=6*120, repriseAction=2*120;
constexpr bool format(double largeur,double hauteur){
    return largeur>=800.&&hauteur>=450.&&largeur>=1.48*hauteur;
}
inline Plan regarder(Genre genre,Point oeil,Point cible,float focale){
    const float x=cible.x-oeil.x,y=cible.y-oeil.y,z=cible.z-oeil.z;
    return {genre,oeil,std::atan2(x,z),std::atan2(y,std::hypot(x,z)),focale};
}
inline bool navetteCadree(const Plan& p,double z,float aspect,float demiHauteur){
    // Même projection que tunnel() dans Jeu.metal ; contrôle les huit
    // extrêmes de l'enveloppe réelle R-01 (aucun pilote hors champ).
    if(aspect<1.48f||demiHauteur<50.f)return false;
    const auto cy=std::cos(p.lacet),sy=std::sin(p.lacet),cp=std::cos(p.tangage),sp=std::sin(p.tangage);
    const auto f=p.focale/demiHauteur;
    float gauche=1.f,droite=-1.f;
    for(float a:{-67.f,67.f})for(float b:{-54.f,19.f})for(float c:{-113.f,118.f}){
        const float x=a-p.oeil.x,y=b-p.oeil.y,d=float(z)+c-p.oeil.z;
        const float avant=sy*x+cy*d,profondeur=sp*y+cp*avant;
        if(profondeur<24.f)return false;
        const float u=(cy*x-sy*d)*f/(aspect*profondeur);
        const float v=(cp*y-sp*avant)*f/profondeur;
        if(std::abs(u)>.89f||std::abs(v)>.86f)return false;
        gauche=std::min(gauche,u);droite=std::max(droite,u);
    }
    return droite-gauche>.23f;
}
inline bool volumeLibre(const FRicocheyStageData& s,double mini,double maxi){
    // Une dalle entière peut arrêter un plan même si elle admet la bille.
    if(mini<=35.||maxi>=s.Span-60.)return false;
    const auto chevauche=[=](double a,double b){return a<=maxi&&b>=mini;};
    for(const auto& g:s.Gates)
        if(chevauche(g.Z,g.Z+std::clamp(g.Thickness,40.f,700.f)))return false;
    for(const auto& o:s.Obstacles){
        // Sphère de rotation + excursion maximale longitudinale. Ne pas
        // faire passer l'œil entre boîtes sur la foi d'une pose précédente.
        const double r=.5*std::hypot(o.Width,o.Height,o.Depth);
        const double a=(o.Mode.Equals("move_z",ESearchCase::IgnoreCase)||o.Mode.Equals("orbit",ESearchCase::IgnoreCase))?
            std::abs(o.Amplitude):0.;
        if(chevauche(o.Z+o.Depth*.5-r-a,o.Z+o.Depth*.5+r+a))return false;
    }
    for(const auto& m:s.Magnets)if(chevauche(m.Z-130.,m.Z+130.))return false;
    return true;
}
inline bool rebondPorteur(const Partie& p){
    for(const auto& q:p.evenements())if(q.Type==ERicocheySimEvent::WallBounce||
       q.Type==ERicocheySimEvent::FarBounce||q.Type==ERicocheySimEvent::PaddleCatch)return true;
    return false;
}
inline bool actionVisible(const Partie& p){
    const auto& e=p.etat();
    if(e.bBallStuck||e.bServiceDiffere||p.chocCoque()>.001f||!p.contactsVisuels().empty())return true;
    for(const auto& q:p.evenements())switch(q.Type){
    case ERicocheySimEvent::PowerUp:
    case ERicocheySimEvent::GateHit:
    case ERicocheySimEvent::ObstacleHit:
    case ERicocheySimEvent::BumperHit:
    case ERicocheySimEvent::PaddleMiss:
    case ERicocheySimEvent::ShieldSave:return true;
    default:break;
    }
    const auto& capsules=p.stage().PowerUps;
    for(int i=0;i<capsules.Num();++i)if(!p.pris(i)){
        const auto z=capsules[i].Z;
        if(std::abs(z-e.Travel)<90.||std::abs(z-(e.Travel+e.BallDepth))<115.)return true;
        for(const auto& balle:e.ExtraBalls)if(std::abs(z-(e.Travel+balle.BallDepth))<115.)return true;
    }
    return false;
}
inline bool actionBientot(const Partie& p,double secondes){
    // Estimation conservatrice seulement pour **commencer** un plan.
    // Les événements réels ont de toute façon priorité pendant le plan.
    const auto& e=p.etat();
    const double avance=std::max(90.,double(e.Speed))+70.;
    const double echelle=.52+avance*.00022;
    const auto prochain=[&](auto xy,auto vitesse,auto spin,double z,double vz){
        const auto proche=[&](double position,double v,double s,double limite){
            const auto estime=position+secondes*echelle*v;
            return std::abs(estime)+std::abs(s)*.14>limite;
        };
        if(proche(xy.X,vitesse.X,spin.X,.90)||proche(xy.Y,vitesse.Y,spin.Y,.76))return true;
        const double profondeur=z+secondes*(vz-avance);
        return (vz<avance&&profondeur<140.)||(vz>avance&&profondeur>3330.);
    };
    if(prochain(e.Ball,e.BallVelocity,e.BallSpin,e.BallDepth,e.BallDepthVelocity))return true;
    for(const auto& b:e.ExtraBalls)
        if(prochain(b.Ball,b.BallVelocity,b.BallSpin,b.BallDepth,b.BallDepthVelocity))return true;
    return false;
}

struct Realisateur {
    Plan plan{};
    Plan planPrecedent{};
    float fondu=1.f; // 0..1 : interpolation continue d'entrée sur plan extérieur
    int64 debut=0,prochain=70,jusque=0;
    int section=-1,index=0,cote=-1;
    double borneFixe=0.;
    void nouveau(){*this={};}
    void cockpit(int64 t){
        if(plan){
            if(plan.genre==Genre::Passage||plan.genre==Genre::Baie)cote=-cote;
            prochain=t+cockpitMinimum;plan={};planPrecedent={};fondu=1.f;
        }
    }
    static Plan interpoler(const Plan& a,const Plan& b,float u){
        const float s=u*u*(3.f-2.f*u);
        return {b.genre,
            {std::lerp(a.oeil.x,b.oeil.x,s),std::lerp(a.oeil.y,b.oeil.y,s),std::lerp(a.oeil.z,b.oeil.z,s)},
            std::lerp(a.lacet,b.lacet,s),std::lerp(a.tangage,b.tangage,s),
            std::lerp(a.focale,b.focale,s)};
    }
    // Une lecture de la partie après le pas, aucun InputFrame ni mutation.
    void pas(const Partie& p,bool demo,bool confort,double largeur,double hauteur,bool vision){
        const auto& e=p.etat();const auto tick=e.Tick;
        if(!demo||confort||!format(largeur,hauteur)){cockpit(tick);return;}
        const bool demo90=p.presentation90();
        const int64 pauseMini=demo90?4*120:cockpitMinimum;
        if(section!=e.Stage){
            if(section>=0)prochain=std::max(prochain,tick+(demo90?150:240));
            cockpit(tick);section=e.Stage;
        }
        if(rebondPorteur(p)){
            cockpit(tick);jusque=std::max(jusque,tick+24);return;
        }
        if(vision||actionVisible(p)||e.Speed<90.f){
            // Le départ n’est pas condamné par l’arrêt à la grille.
            if(tick>36){cockpit(tick);jusque=tick+repriseAction;}
            return;
        }
        const float z=positionNavette(p),limite=float(p.monde().X)-52.f;
        if(limite<235.f){cockpit(tick);return;}
        const float aspect=float(largeur/hauteur), demi=float(p.monde().Y);
        const Plan planCockpit{Genre::Cockpit,{0.f,0.f,float(e.Travel)-p.focale(false)},0.f,0.f,p.focale(false)};
        auto modele=[&](Genre genre,int64 age,double fixe){
            if(genre==Genre::Poursuite){
                // Plan continu : respire puis accompagne l'accélération.
                const float elan=demo90?std::clamp(age/245.f,0.f,1.f):0.f;
                return regarder(genre,{cote*(145.f-18.f*elan),-92.f+12.f*elan,z-345.f-28.f*elan},{0,-10.f,z+24.f+16.f*elan},377.f);
            }
            if(genre==Genre::Baie){
                // Révélation du décor : cadre la navette comme repère d'échelle devant la baie orbitale.
                const float u=std::clamp(age/220.f,0.f,1.f);
                return regarder(genre,{-cote*std::min(215.f,limite),-62.f-16.f*u,z-315.f+35.f*u},
                                {0.f,-10.f,z+24.f},368.f);
            }
            if(genre==Genre::Laterale){
                const float u=std::clamp(age/205.f,0.f,1.f);
                return regarder(genre,{cote*std::min(300.f,limite),-65.f,z-105.f-65.f*u},{0,-12.f,z+18.f},355.f);
            }
            return regarder(genre,{cote*std::min(280.f,limite),-75.f,float(fixe)},{0,-12.f,z+13.f},352.f);
        };
        auto possible=[&](const Plan& q,float avant){
            return navetteCadree(q,z,aspect,demi)&&
                volumeLibre(p.stage(),std::min<double>(z-146.f,q.oeil.z-36.f),
                            std::max({double(z)+145.+avant,e.Travel+100.,double(q.oeil.z)+36.}));
        };
        if(plan){
            const auto prochaine=modele(plan.genre,tick-debut,borneFixe);
            const int max=plan.genre==Genre::Passage?165:plan.genre==Genre::Laterale?205:plan.genre==Genre::Baie?220:245;
            if(tick-debut>=max||(plan.genre==Genre::Passage&&z>borneFixe+275.f)||!possible(prochaine,90.f)){
                cockpit(tick);if(demo90)prochain=tick+pauseMini;return;
            }
            if(demo90&&fondu<1.f){
                fondu=std::min(1.f,fondu+1.f/42.f);
                plan=interpoler(planPrecedent,prochaine,fondu);
            }else plan=prochaine;
            return;
        }
        if(tick<prochain||tick<jusque)return;
        // Réserver d'abord un plan lisible, pas un aller-retour à l'image
        // au premier rebond ou à la première face rencontrée.
        if(actionBientot(p,.76))return;
        // Angles successifs : en Démo 90 s avec baie orbitale, insère la révélation
        // de la baie comme repère d'échelle en plus de Poursuite/Latérale/Passage.
        Genre genre=Genre::Poursuite;
        if(demo90&&p.stage().Theme.BaieSpatiale){
            constexpr std::array genres90{Genre::Baie,Genre::Poursuite,Genre::Laterale,Genre::Passage};
            genre=genres90[index%genres90.size()];
        }else{
            constexpr std::array genres{Genre::Poursuite,Genre::Laterale,Genre::Passage};
            genre=genres[index%genres.size()];
        }
        const double fixe=z+100.;
        const auto essai=modele(genre,0,fixe);
        if(!possible(essai,std::min(570.f,e.Speed*.74f)))return;
        if(demo90){
            planPrecedent=planCockpit;fondu=0.18f;
            plan=interpoler(planPrecedent,essai,fondu);
        }else{
            planPrecedent={};fondu=1.f;plan=essai;
        }
        debut=tick;borneFixe=fixe;++index;
    }
};
}
