// Disposition commune des paramètres de Garde.metal et des programmes SM5.
#pragma once
#include "../../OptiqueVirage.hpp"

namespace garde {
struct GardeU;
extern "C" void ferro_garde_debut(GardeU&);
extern "C" void ferro_garde_rendu(GardeU&, bool);
struct GardeU {
    uint32_t cols, lignes; float maille[2];
    float dt, maintenant, neuf, compte;
    float surface[2], battements[2];
    float fondu, lache, nombre, coupe;
    scene::V billes[6], rafale, vitre, creux, objets, cadre;
    float devant[8];
    GardeU() { ferro_garde_debut(*this); }
};
static_assert(sizeof(GardeU) == 272);
struct Suivi {
    struct Axe { float extreme=0, sens=0, dates[4]{-9,-9,-9,-9}; unsigned k=0; } axes[2];
    float net=1, secoue=0, depuisFilm=9;
};
static_assert(sizeof(Suivi)==68 && sizeof(scene::Dessin)==160 && offsetof(scene::Dessin,forme)==144);
static_assert(offsetof(scene::Pose,teinte)==48 && offsetof(GardeU,devant)==240);
static_assert(scene::Cadre==5 && scene::Chrome==4 && FRicocheyOriginalArtSpec::PaddleDepth==.6f);
extern "C" void ferro_garde(GardeU&, Suivi&, const optiquevirage::Vue&, const scene::V&,
    const scene::Dessin*, size_t, float, float, bool, bool, bool, bool, bool);
inline void calculer(GardeU& u,Suivi& suivi,const scene::Scene& sc,float aspect,float dt,
                     bool confort,bool tenue,bool film,bool profondeur,bool sans){
    optiquevirage::Vue vue{sc.vue.projection,sc.vue.monde,sc.vue.oeil};
#ifndef RICOCHEY_VOYAGE_VIRAGE
    vue.oeil.w=0;
#endif
    ferro_garde(u,suivi,vue,sc.reflet.raquette,sc.objets.data(),sc.objets.size(),aspect,dt,confort,tenue,film,profondeur,sans);
}
} // namespace garde
