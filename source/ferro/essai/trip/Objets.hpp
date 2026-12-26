// Pose des cinq objets des trips dans la scène (essai/trip/Objets.metal).
// p.matiere = {produit, âge, graine, facteur k}. Le premier cadre porte le balancement et le lieu annoncé.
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
                          float age, float graine, float k, float tempsVue, int slot, int variante) {
    using namespace scene;
    auto& p = sc.poser(Bloc, ObjetTrip, {x, y, z},
                       {ob_kBoiteX * k, ob_kBoiteY * k, ob_kBoiteZ * k},
                       {1.f, 1.f, 1.f, .5f}, slot);
    p.angles = {0.f, 0.f, 0.f, 0.f};
    p.matiere = {float(int(prod)), age, graine, k};
    p.ouvertures[0].cadre = {tempsVue, float(variante), 0.f, 0.f};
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
        // Même correspondance produit/lieu dans la planche d'essai et dans le jeu.
        using G = trip::Genre;
        constexpr G genres[5]{G::Prisme, G::Prisme, G::Prisme, G::Dub, G::Enfer};
        constexpr int variantes[5]{0, 2, 3, 2, 2};
        for (int i = 0; i < 5; ++i) {
            const float x = -300.f + 150.f * float(i);
            const auto prod = trip::produit(genres[i], variantes[i]);
            ob_poserObjet(sc, prod, x, 0.f, z, age, ob_graine(prod, x, i), 1.f, tempsVue, secteur(z), variantes[i]);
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
        // Une compilation terminée pendant l'approche ne doit jamais changer le lot affiché.
        const int variante = o.variante >= 0 ? o.variante : trip::lieuSuivant(trip::courant(), o.genre);
        const auto prod = trip::produit(o.genre, variante);
        ob_poserObjet(sc, prod, o.x, o.y, o.z, o.age, ob_graine(prod, o.x, rang), k, tempsVue, secteur(o.z), variante);
    }
}
} // namespace jeutrip
