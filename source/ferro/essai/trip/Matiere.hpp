#pragma once
#include "MursTrip.hpp"
#include "../../ObstacleTrip.hpp"
#include <cstdint>

namespace matiere {
inline constexpr int taille = 3;
struct Bloc { float x, y, cote; };
extern "C" Bloc trip_pousse(std::uint32_t rang, float age, bool droite, bool bas);
extern "C" std::uint32_t trip_amas(std::uint32_t impact, std::uint32_t presents);

// Les centres sont en double précision jusque dans le calcul du décalage.
// En cas de casse, réutiliser le centre trouvé pour lancer les éclats.
struct Monde { float x,y,temps; };
struct Bille { double x,y; float largeur,hauteur,angle; bool arrondi; };
struct Vitre { float x,y,demi; };
static_assert(sizeof(Monde)==12 && sizeof(Vitre)==12 && sizeof(FVector2D)==16);
static_assert(sizeof(Bille)==32 && offsetof(Bille,largeur)==16 && offsetof(Bille,arrondi)==28);
extern "C" bool trip_casse_bille(const obstacle_trip::Obstacle&,const Monde&,const Bille&,FVector2D&);
extern "C" bool trip_casse_vitre(const obstacle_trip::Obstacle&,const Monde&,const Vitre&,FVector2D&);

extern "C" bool trip_mur_anneau(float z,float origine,float position,float epaisseur);
extern "C" bool trip_proche_anneau(float z,float origine,float position,float profondeur);
extern "C" bool trip_gene_anneau(const obstacle_trip::Obstacle&,const Monde&,int modeExact,float x,float y);

// Les tranches appartiennent à l’hôte. Rust demande chaque profondeur
// par indice sans recopier la section ni conserver de pointeur.
struct Section {
    float plan,longueur,profondeur,vitesse,ruee;
    int murs,obstacles;
    bool abri,occupe,multiple;
};
struct Intervalle { float z,epaisseur; };
static_assert(sizeof(Section)==32 && offsetof(Section,murs)==20 && offsetof(Section,abri)==28);
static_assert(sizeof(Intervalle)==8 && sizeof(Bloc)==12 && taille==3);
using LireIntervalle=Intervalle (*)(const void*,bool,int);
extern "C" float trip_emplacement(const trip::Etat&,const Section&,const void*,LireIntervalle);
extern "C" void trip_grappe(float age,bool droite,bool bas,Bloc (&blocs)[taille]);

inline Intervalle tranche(const void* contexte,bool obstacle,int i) {
    const auto& s=*static_cast<const FRicocheyStageData*>(contexte);
    if(obstacle){const auto& o=s.Obstacles[i];return {o.Z,o.Depth};}
    const auto& g=s.Gates[i];return {g.Z,g.Thickness};
}
}
