#pragma once
#include <algorithm>
#include <cmath>

namespace formatfenetre {
struct Taille {double largeur=0,hauteur=0;};
struct Origine {double x=0,y=0;};
constexpr Origine centrer(Origine origine,Taille ecran,Taille cadre){
    return {origine.x+(ecran.largeur-cadre.largeur)*.5,origine.y+(ecran.hauteur-cadre.hauteur)*.5};
}
struct Format {Taille contenu{},minimum{};};
constexpr bool portrait(Taille t){return t.largeur<t.hauteur;}
constexpr bool figeMonde(bool volOuBilan,bool aideEnPause){return volOuBilan||aideEnPause;}
inline Taille ajuster(Taille cible,Taille disponible){
    const auto k=std::min({1.,disponible.largeur/cible.largeur,disponible.hauteur/cible.hauteur});
    return {std::floor(cible.largeur*k),std::floor(cible.hauteur*k)};
}
inline Format proposer(Taille actuelle,Taille disponible,bool vertical){
    if(!std::isfinite(disponible.largeur)||!std::isfinite(disponible.hauteur)||
       disponible.largeur<4.||disponible.hauteur<4.)return {};
    const auto petit=std::min(actuelle.largeur,actuelle.hauteur);
    const auto grand=std::max(actuelle.largeur,actuelle.hauteur);
    Taille cible=vertical?Taille{std::max(440.,petit),std::max(680.,grand)}:
                          Taille{std::max(720.,grand),std::max(440.,petit)};
    // Le côté court reste distinct même après la mise à l'échelle par AppKit.
    if(vertical)cible.hauteur=std::max(cible.hauteur,cible.largeur*1.17);
    else cible.largeur=std::max(cible.largeur,cible.hauteur*1.17);
    const auto contenu=ajuster(cible,disponible);
    const auto min=ajuster(vertical?Taille{320.,410.}:Taille{400.,330.},contenu);
    return {contenu,min};
}
// Une limite de projection, jamais un déplacement de l'œil. Réserve
// l'enveloppe de jeu entière à la profondeur de la raquette : cadrage
// indépendant du mouvement de souris et de la position de la bille.
inline float focaleAffichee(float base,double aspect,double demiLargeur,double demiHauteur,
                           double oeilX,double oeilY,double profondeurRaquette){
    if(!(aspect>0.&&aspect<1.&&demiLargeur>0.&&demiHauteur>0.&&profondeurRaquette>2.))return base;
    const double x=.89*aspect*demiHauteur*profondeurRaquette/(demiLargeur+std::abs(oeilX));
    const double y=.89*demiHauteur*profondeurRaquette/(demiHauteur+std::abs(oeilY));
    return float(std::min({double(base),x,y}));
}
}
