#pragma once
#include "Scene.hpp"
#include "RealisationDemo.hpp"
#if __has_include("VitrailVortex.hpp")
#include "VitrailVortex.hpp"
#endif
#include <array>
#include <stdexcept>
#include <string>
#include <vector>

namespace demoqa {
inline constexpr int largeur=1100,hauteur=690;
struct Pose {
    std::string nom;
    Partie jeu;
    fx::Effets effets;
    realisationdemo::Plan plan;
    bool boost;
#if __has_include("VitrailVortex.hpp")
    vitrailvortex::Collecte collecte;
#endif
};
inline void exiger(bool ok,const char* raison){
    if(!ok)throw std::runtime_error(raison);
}
// Les repères sélectionnent uniquement les images. La présentation du titre
// conserve son pilote et sa graine, sans objet ajouté ni reconstruction de pose.
struct Repere { int tick; const char* nom; };
inline constexpr Repere reperes[]={
    {70,"Demo-00-boost"}, {145,"Demo-01-porte"}, {396,"Demo-02-sas"},
    {1265,"Demo-03-poursuite"}, {1614,"Demo-04-impact"}, {1631,"Demo-05-onde"},
    {1650,"Demo-06-front"}, {1689,"Demo-07-propagation"}, {2719,"Demo-08-lateral"},
    {3125,"Demo-09-sol"}, {4490,"Demo-10-cockpit"}, {4504,"Demo-11-passage"},
    {4560,"Demo-12-defile"}, {4600,"Demo-13-retour"}, {12590,"Demo-14-loot"},
    {12631,"Demo-15-prise"}, {12735,"Demo-16-brume"}, {14210,"Demo-17-fin"},
    {15244,"Demo-18-vie"}, {21550,"Demo-19-sortie"}
};
template<class Observer>
std::vector<Pose> serieObservee(Observer observer){
    Partie jeu;
    jeu.fenetre(largeur,hauteur);
    exiger(jeu.demarrerPresentation(1,false),"Echec de la presentation Infini");
    fx::Effets effets;
    realisationdemo::Realisateur film;
#if __has_include("VitrailVortex.hpp")
    vitrailvortex::Collecte collecte;
#endif
    std::vector<Pose> poses;
    poses.reserve(std::size(reperes));
    for(int tick=1;tick<=120*Partie::secondesPresentation;++tick){
        exiger(!jeu.obstructionDemo(),"Obstruction de la presentation");
        const auto in=jeu.pilotePresentation();
        exiger(in.bPaddleAbsolute&&!in.bGodMode&&in.TravelLimit<0.&&
               std::abs(in.PaddleX)<=1&&std::abs(in.PaddleY)<=1,"Commande de presentation invalide");
        jeu.pas(in);
        const auto& e=jeu.etat();
        exiger(e.Tick==tick&&jeu.lootEnVol()&&jeu.collecteRaquette()&&
               !jeu.perdu()&&!jeu.victoire(),"Vol interrompu");
        const bool boost=in.bBoost&&jeu.boost()>.02f&&jeu.chocCoque()<=.08f&&!e.bBallStuck;
        const auto neon=scene::Scene::paletteNeon(jeu.stage().Theme,false);
#if __has_include("VitrailVortex.hpp")
        collecte.avancer(jeu);
#endif
        effets.pas(jeu,{neon.x,neon.y,neon.z,neon.w},false);
        film.pas(jeu,true,false,largeur,hauteur,effets.doseCapsule(false)>.001f);
        observer(jeu,in,effets,film.plan,boost);
        if(poses.size()<std::size(reperes)&&reperes[poses.size()].tick==tick){
            poses.push_back({reperes[poses.size()].nom,jeu,effets,film.plan,boost
#if __has_include("VitrailVortex.hpp")
                ,collecte
#endif
            });
        }
    }
    exiger(poses.size()==std::size(reperes),"Reperes incomplets");
    return poses;
}
inline std::vector<Pose> serie(){
    return serieObservee([](const Partie&,const FRicocheyInputFrame&,const fx::Effets&,
                            const realisationdemo::Plan&,bool){});
}
}
