// Pose des cinq objets des trips dans la scène (essai/trip/Objets.metal).
// p.matiere = {produit, âge, graine, facteur k} ; p.ouvertures[0].cadre.x = horloge continue (balancement en Confort).
#pragma once
#include "Scene.hpp"
#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace jeutrip {
inline constexpr float ob_kBoiteX = 164.f;
inline constexpr float ob_kBoiteY = 164.f;
inline constexpr float ob_kBoiteZ = 148.f;

inline int ob_modePhoto() {
    const char* v = std::getenv("TRIP_OBJETS");
    if (!v || !*v) return 0;
    return v[0] == '2' ? 2 : (v[0] == '1' ? 1 : 0);
}

inline float ob_graine(trip::Produit prod, float x, int rang) {
    const float g = float(int(prod)) * .193f + float(rang) * .371f + x * .0017f;
    return g - std::floor(g);
}

inline void ob_poserObjet(scene::Scene& sc, trip::Produit prod, float x, float y, float z,
                          float age, float graine, float k, float tempsVue, int slot) {
    using namespace scene;
    auto& p = sc.poser(Bloc, ObjetTrip, {x, y, z},
                       {ob_kBoiteX * k, ob_kBoiteY * k, ob_kBoiteZ * k},
                       {1.f, 1.f, 1.f, .5f}, slot);
    p.angles = {0.f, 0.f, 0.f, 0.f};
    p.matiere = {float(int(prod)), age, graine, k};
    p.ouvertures[0].cadre = {tempsVue, 0.f, 0.f, 0.f};
}

inline void ob_poserTous(scene::Scene& sc, const Partie& jeu) {
    const auto& t = jeu.jeuTrip();
    const auto& e = jeu.etat();
    const float span = jeu.stage().Span;
    const auto secteur = [&](float z) { return jeu.suivant() && z >= span ? 1 : 0; };
    const float tempsVue = jeu.temps();
    const int photo = ob_modePhoto();
    if (photo > 0) {
        const float dist = photo == 2 ? 2400.f : 620.f;
        const float z = float(e.Travel) + FRicocheyOriginalArtSpec::PaddleDepth + dist;
        if (z < sc.vue.oeil.z + 40.f) return;
        const float age = std::max(1.f, tempsVue);
        constexpr trip::Produit ordre[5]{
            trip::Produit::Buvard, trip::Produit::Champignons, trip::Produit::Neon,
            trip::Produit::Herbe, trip::Produit::Datura
        };
        for (int i = 0; i < 5; ++i) {
            const float x = -300.f + 150.f * float(i);
            ob_poserObjet(sc, ordre[i], x, 0.f, z, age, ob_graine(ordre[i], x, i), 1.f, tempsVue, secteur(z));
        }
        return;
    }
    int rang = 0;
    for (const auto& o : t.objets) {
        ++rang;
        if (o.genre == trip::Genre::Aucun || o.z < sc.vue.oeil.z + 40.f) continue;
        // Il arrive de loin : il grandit en une demi-seconde, sans surgir.
        // Manqué, il s'efface juste derrière la vitre, avant d'atteindre l'œil.
        const float derriere = std::clamp(1.f - (float(e.Travel) - o.z) / 240.f, 0.f, 1.f);
        const float u = std::clamp(o.age / .5f, 0.f, 1.f);
        const float k = u * u * (3.f - 2.f * u) * derriere * derriere;
        if (k <= .01f) continue;
        const auto prod = trip::produit(o.genre, trip::lieuSuivant(trip::courant(), o.genre));
        ob_poserObjet(sc, prod, o.x, o.y, o.z, o.age, ob_graine(prod, o.x, rang), k, tempsVue, secteur(o.z));
    }
}
} // namespace jeutrip
