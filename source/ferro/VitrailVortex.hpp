#pragma once
#include "VisionRust.hpp"

// Optique géométrique du réacteur. Aucune modification du sas ou du vol.
namespace vitrailvortex {
constexpr int surface=16; // ferrures cockpit = 15, matériau Metal distinct
enum Famille { Aucune=0,Oeil=1,Pyramide=2,Piliers=3,Frequence=4 };
inline Famille vision(ERicocheyPowerUpKind genre){
    switch(fx::Effets::profilCapsule(genre).motif){
    case fx::Effets::Prisme:return Oeil;
    case fx::Effets::Rangee:return Pyramide;
    case fx::Effets::Orbites:return Piliers;
    default:return Frequence;
    }
}
// Une vision décorative ne naît que sur l'événement PowerUp du jeu.
// L'origine est attachée au tunnel ; elle ne suit jamais la caméra.
struct Collecte {
    bool active=false;
    uint64_t tick=0, tickCollecte=0;
    int index=0;
    float base=0,span=0;
    ERicocheyPowerUpKind genre=ERicocheyPowerUpKind::Other;
    void avancer(const Partie& j){
        using E=ERicocheySimEvent;
        const auto& a=j.etat();
        if(a.Tick<tick||(a.Stage!=index&&a.Stage!=index+1))active=false;
        if(active&&a.Stage!=index)base-=span;
        index=a.Stage;span=j.stage().Span;tick=a.Tick;
        for(const auto& e:j.evenements())if(e.Type==E::PowerUp){
            active=true;tickCollecte=a.Tick;base=float(a.Travel);genre=static_cast<ERicocheyPowerUpKind>(e.Aux);
        }
    }
    float dose(const fx::Effets& effets,bool confort) const{
        if(!active||confort||effets.capsuleSon!=genre)return 0.f;
        return effets.doseCapsule(confort);
    }
};
template<class S>std::vector<S> maillage(Famille f){
    if(f<Oeil||f>Frequence)return {};
    return accessoires::modele<S>(13+int(f));
}
struct Appui {const scene::PorteActive* porte=nullptr;float z=0.f;};
inline Appui appui(const scene::Scene& s,float base){
    Appui choisi{};
    for(const auto& o:s.objets){
        if(o.porte<0||o.pose.ouvertures[0].rotation.w<.5f||o.pose.centre.z<base||o.pose.centre.z-s.vue.oeil.z<260.f||
            o.pose.centre.z-s.vue.oeil.z>1750.f||o.pose.taille.w!=base)continue;
        const auto& g=s.portes[o.porte];
        if(g.trous.Num()!=1||g.trous[0].Shape!="round")continue;
        if(!choisi.porte||o.pose.centre.z<choisi.z)choisi={&g,o.pose.centre.z};
    }
    return choisi;
}
inline Appui appui(const Partie& j,const scene::Scene& s){
    if(j.ancreVoyage(5))return appui(s,0.f);
    if(j.suivant()&&j.ancreVoyage(5,j.indiceSuivant()))return appui(s,j.stage().Span);
    return {};
}
inline scene::Pose montage(Appui appui,Famille famille,float dose){
    scene::Pose p{};
    visionrust::ferro_pose_vitrail(p,visionrust::lire(appui.porte->trous[0],appui.z),int(famille),dose);
    return p;
}
}
