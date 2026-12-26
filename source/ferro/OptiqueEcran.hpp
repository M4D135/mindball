#pragma once
#include "OptiqueBilles.hpp"
#include "OptiquePassage.hpp"

// Même tampon pour Composition.metal, sa traduction Direct3D et le garde-fou.
namespace optiqueecran {
struct Reglage {
    scene::V base,onde,bonus;
    std::array<scene::V,optiquebilles::maximum> billes;
    std::array<scene::V,2> cadres;
    optiquepassage::Rectangles sas;
};
static_assert(sizeof(Reglage)==15*sizeof(scene::V));

inline Reglage construire(const scene::Scene& sceneJeu,const Partie& partie,const fx::Effets& effetsVisuels,
                          bool confort, float intensiteTempo, float dernierTempsMusical,
                          scene::V onde, scene::V optique, bool visible=true,
                          unsigned limiteMasques=optiquebilles::maximum, bool refraction=true){
    const auto& theme=partie.stage().Theme.Light;
    const float expo=partie.arcade()?-.20f:partie.departClair()||theme=="bright"?.34f:theme=="dark"?-.05f:.10f;
#ifdef RICOCHEY_TRIP
    // En plein trip la transformation du couloir remplace les effets de bord.
    if(imagetrip::enTrip(trip::courant()))visible=false;
#endif
    const float ecran=visible?1.f:0.f;
    // Le monde 3D continue de se déformer ; la perception ne
    // distord que le décor périphérique déjà rendu.
    if(effetsVisuels.capsuleActive())onde.x=0.f;
    const float ox=onde.x*ecran*(1.f-.12f*intensiteTempo+
        .12f*intensiteTempo*(.5f+.5f*std::cos(2.f*PI*dernierTempsMusical)));
    const float oy=onde.y*ecran;
    const float dose=refraction?effetsVisuels.doseCapsule(confort)*ecran:0.f;
    const auto masques=.89f*ox+.61f*oy+dose>.001f?optiquebilles::construire(sceneJeu,limiteMasques):
                                                    optiquebilles::Masques{};
    std::array<scene::V,2> cadres{};
    optiquepassage::Rectangles sas{};
    if(dose>.001f){
        const auto& c=sceneJeu.vue;
        const auto& simulation=partie.etat();
        const float a=partie.demiRaquette();
        const float d=float(simulation.Travel)+FRicocheyOriginalArtSpec::PaddleDepth-c.oeil.z;
        if(d>2.f){
            const float sv=.5f*c.projection.z/(c.monde.y*d),su=sv*c.projection.y/c.projection.x;
            const auto projeterCadre=[&](FVector2D p){
                const auto x=float(p.X)*std::max(40.f,c.monde.x-a);
                const auto y=-float(p.Y)*std::max(40.f,c.monde.y-a);
#ifdef RICOCHEY_VOYAGE_VIRAGE
                constexpr float epaisseurPlaque=FRicocheyOriginalArtSpec::PaddleDepth;
                const float z=float(simulation.Travel)+epaisseurPlaque;
                if(optiquevirage::actif(c,z+epaisseurPlaque*.5f))
                    return optiquevirage::raquette(c,x,y,a,z);
#endif
                return scene::V{.5f+(x-c.oeil.x)*su,.5f+(y-c.oeil.y)*sv,a*su,a*sv};
            };
            cadres[0]=projeterCadre(simulation.Paddle);
            if(simulation.bTwinActive)cadres[1]=projeterCadre(simulation.TwinPaddle);
        }
        sas=optiquepassage::construire(sceneJeu);
    }
    const auto genre=effetsVisuels.capsuleSon;
    const float optiqueForte=dose>.001f?float(fx::Effets::varianteOptique(genre)):0.f;
    return {
        {expo,confort?.04f:.06f,float(masques.nombre),dose},
        {ox,oy,partie.temps(),onde.w+optiqueForte},optique,masques.zones,cadres,sas};
}
}
