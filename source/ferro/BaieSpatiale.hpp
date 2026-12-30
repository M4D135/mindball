#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace baiespatiale {
// Baie d'observation orbitale FERRO (création procédurale originale).
// Géométrie purement visuelle hors volume de vol : aucune consommation du RNG
// de jeu, aucune collision ni décalage de porte.
// Parallaxe multi-échelle :
//   - Proche (0..3 m)   : meneaux, traverses et verre de la baie
//   - Milieu (5..32 m)  : pylônes orbitaux, poutres et éclats en espace monde
//   - Lointain (infini) : ciel directionnel (planète, anneaux, étoiles) stable
//                         en rotation et en translation (Surface::CielSpatial).
inline constexpr float retraitCiel = 640.f;
inline constexpr float retraitVitre = 3.5f;

struct Pt { float x = 0, y = 0, z = 0; };
enum Element {
    CielFond,       // Plan arrière portant le shader directionnel CielSpatial
    Vitre,          // Vitrage de séparation entre couloir et baie
    Meneau,         // Cadres et montants proches (repère d'échelle)
    Lisere,         // Liseré sobre d'encadrement
    PyloneMilieu,   // Pylônes/trusses orbitaux (parallaxe milieu)
    EclatAnneau,    // Éclats rocheux/glacés dérivant dans le champ moyen
    BaliseLoin      // Repères lointains dans l'anneau (LOD sobre)
};

struct Objet {
    Element type = Meneau;
    Pt p{}, t{}, angles{};
    float nuance = 0.f;
    float alpha = 1.f;
};

struct Baie {float w,h,base,span,oeil,proche,loin;std::uint32_t graine;bool basse;};
static_assert(sizeof(Objet)==48 && sizeof(Baie)==36);
extern "C" int ferro_baie_niveau(int,float,bool);
extern "C" float ferro_baie_fondu(float,float,float);
extern "C" void ferro_baie(const Baie&,void*,void(*)(void*,const Objet&));
struct EtatLod {
    int niveau=0;
    int evaluer(float d,bool basse){return niveau=ferro_baie_niveau(niveau,d,basse);}
};
inline float fonduDistance(float d,float debut,float fin){return ferro_baie_fondu(d,debut,fin);}

template<class Ajouter>
void construire(float w,float h,float base,float span,float oeil,float proche,float loin,
                std::uint32_t graine,bool basse,Ajouter ajouter){
    ferro_baie({w,h,base,span,oeil,proche,loin,graine,basse},&ajouter,[](void* contexte,const Objet& objet){
        (*static_cast<Ajouter*>(contexte))(objet);
    });
}
}
