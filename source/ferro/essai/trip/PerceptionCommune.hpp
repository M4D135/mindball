// Perception commune aux deux moteurs, en amont des deux passes plein écran.
// Variables d'essai :
//   TRIP_PERCEPTION=non : coupe la passe (retourne scene telle quelle).
//   TRIP_PERCEPTION_PRODUIT=buvard|champignons|neon|herbe|datura : force le produit.
//   TRIP_PERCEPTION_DELIRE=0|1|2 : force le délire.
#pragma once
#include <optional>
#include "../../Scene.hpp"
#ifdef RICOCHEY_VOYAGE_VIRAGE
#include "../../OptiqueVirage.hpp"
#endif
#include "ImageTrip.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <stdexcept>

namespace imagetrip {

struct alignas(16) PerceptionU {
    float force = 0, neuf = 1, confort = 0, dt = 0;
    float poids0[4]{};     // herbe, buvard, champignons, neon
    float poids1[4]{};     // datura, battementCoeur, niveauLisse, majHist
    float echoAge[4]{-1, -1, -1, 0};
    float trailUV[8][4]{}; // xy, radV (<=0 inactif), age
    float chocUV[4][4]{};  // xy, age (<0 inactif), sorte
    float delires[4]{};    // lequel : herbe, buvard, champignons, neon
    float extra[4]{};      // datura ; disco, arc-en-ciel, coton (0..1)
};
static_assert(sizeof(PerceptionU) == 288);

// Même alternance de textures sur Metal et Direct3D. En pause le dernier
// écho est déjà prêt. Le recalculer le mélangerait une seconde fois.
// Confort produit un flou de la scène courante, sans écho réutilisable.
struct HistoriquePerception {
    unsigned courant = 0;
    bool echo = false;

    unsigned destination(const PerceptionU& u, bool pause) {
        if (u.poids1[3] > .5f) {
            echo = u.confort < .5f;
            courant = 1u - courant;
            return courant;
        }
        if (u.confort > .5f) echo = false;
        return pause && echo ? courant : 1u - courant;
    }
};

// Ce qu'il a ramassé et qui se voit : disco, arc-en-ciel, coton (écrit par jeutrip::signaler).
inline std::array<float, 3>& trouvailles() { static std::array<float, 3> v{}; return v; }

struct PerceptionCommune {
    enum Produit { Herbe = 0, Buvard = 1, Champignons = 2, Neon = 3, Datura = 4, NombreProduits = 5 };

    struct EchBille { float x = 0, y = 0, z = 0, r = 0, age = 0; bool valide = false; };

    unsigned derniere = 0;
    float force = 0.f;
    float niveauLisse = 0.f;
    std::array<float, NombreProduits> poids{};
    std::array<int, NombreProduits> delire{};  // celui que chaque produit montre ; il ne change que hors de vue
    std::array<float, 3> trouve{};
    float echoAge[3]{-1.f, -1.f, -1.f};
    int echoSlot = 0;
    float derniereMesure = -1.f;
    float sansMesure = 0.f;
    float coeurPhase = 0.16f;
    float derniereHorloge = -1.f, dernierTemps = -1.f, dernierChemin = 0.f;
    std::array<EchBille, 48> piste{};
    int pisteTete = 0;

    static int produitForceEnv() {
        static const int p = []() -> int {
            const char* env = std::getenv("TRIP_PERCEPTION_PRODUIT");
            if (!env || !*env) return -1;
            if (!std::strcmp(env, "herbe")) return Herbe;
            if (!std::strcmp(env, "buvard")) return Buvard;
            if (!std::strcmp(env, "champignons")) return Champignons;
            if (!std::strcmp(env, "neon")) return Neon;
            if (!std::strcmp(env, "datura")) return Datura;
            return -1;
        }();
        return p;
    }

    static bool projeter(const scene::Camera& c, float px, float py, float pz, float& u, float& v, float& zOut) {
        float z = pz - c.oeil.z;
#ifdef RICOCHEY_VOYAGE_VIRAGE
        if(optiquevirage::actif(c,pz)){
            const auto v3=optiquevirage::relatif(c,px,py,pz);
            px=c.oeil.x+v3.x;py=c.oeil.y+v3.y;z=v3.z;
        }
#endif
        zOut = z;
        if (z <= 2.f || c.projection.x <= 0.f || c.projection.y <= 0.f || c.monde.y <= 0.f) return false;
        const float echelle = c.projection.z / c.monde.y;
        const float aspect = c.projection.y / c.projection.x;
        u = 0.5f + 0.5f * (px - c.oeil.x) * echelle * aspect / z;
        v = 0.5f + 0.5f * (py - c.oeil.y) * echelle / z;
        return true;
    }

    std::optional<PerceptionU> calculer(const scene::Camera&, const Tampon&, const trip::Etat&,
                                        bool confort, float dt, unsigned image, bool sansHistorique);
};

// Le moteur prête sa piste à Rust. Les huit points restent en centimètres
// pour suivre la même optique de virage que les murs et la vitre.
struct Instant {
    unsigned image;
    float dt, rencontre, mesure;
    std::array<float, 3> bonus;
    std::array<float, 4> boule;
    int produit, delire;
    bool impose, confort, sansHistorique;
};
struct Rythme { float dt, battement; bool neuf, maj; };
using Echantillons = std::array<PerceptionCommune::EchBille, 8>;
static_assert(sizeof(Instant)==56 && offsetof(Instant, produit)==44 && offsetof(Instant, sansHistorique)==54);
static_assert(sizeof(Rythme)==12 && offsetof(Rythme, neuf)==8);
static_assert(sizeof(PerceptionCommune::EchBille)==24 && offsetof(PerceptionCommune::EchBille, valide)==20);
static_assert(sizeof(PerceptionCommune)==1260 && offsetof(PerceptionCommune, piste)==104 && offsetof(PerceptionCommune, pisteTete)==1256);
extern "C" bool trip_perception(PerceptionCommune&, const trip::Etat&, const Instant&, Rythme&, Echantillons&);

inline std::optional<PerceptionU> PerceptionCommune::calculer(
    const scene::Camera& cam, const Tampon& t, const trip::Etat& e,
    bool confort, float dt, unsigned image, bool sansHistorique) {
    static const bool sans = std::getenv("TRIP_PERCEPTION") && !std::strcmp(std::getenv("TRIP_PERCEPTION"), "non");
    if (sans) return std::nullopt;
    static const char* choix = std::getenv("TRIP_PERCEPTION_DELIRE");
    const Instant instant{image, dt, t.rencontre[1], t.u.libre, trouvailles(),
        {t.boule[0], t.boule[1], t.boule[2], t.boule[3]}, produitForceEnv(),
        choix ? std::atoi(choix) : 0, choix != nullptr, confort, sansHistorique};
    Rythme rythme{};
    Echantillons points{};
    if (!trip_perception(*this, e, instant, rythme, points)) return std::nullopt;

    PerceptionU u{};
    u.force = force;
    u.neuf = rythme.neuf ? 1.f : 0.f;
    u.confort = confort ? 1.f : 0.f;
    u.dt = rythme.dt;
    for (int i = 0; i < 4; ++i) { u.poids0[i] = poids[i]; u.delires[i] = float(delire[i]); }
    u.extra[0] = float(delire[Datura]); for (int i = 0; i < 3; ++i) u.extra[i + 1] = trouve[i] < 0.004f ? 0.f : trouve[i];
    u.poids1[0] = poids[Datura];
    u.poids1[1] = rythme.battement;
    u.poids1[2] = niveauLisse;
    u.poids1[3] = rythme.maj ? 1.f : 0.f;
    for (int i = 0; i < 3; ++i) u.echoAge[i] = echoAge[i];
    u.echoAge[3] = coeurPhase;

    for (size_t k = 0; k < points.size(); ++k) {
        const auto& p = points[k];
        if (!p.valide) continue;
        float bu, bv, bz;
        if (projeter(cam, p.x, p.y, p.z, bu, bv, bz)) {
            const float radV = 0.5f * cam.projection.z / std::max(1.f, cam.monde.y) * p.r / std::max(2.f, bz);
            u.trailUV[k][0] = bu; u.trailUV[k][1] = bv; u.trailUV[k][2] = radV; u.trailUV[k][3] = p.age;
        }
    }

    // Chocs projetés : impact réel et fronts.
    for (int i = 0; i < 4; ++i) u.chocUV[i][2] = -1.f;
    int nc = 0;
    const auto ajouterChoc = [&](float x, float y, float z, float age, float sorte) {
        if (nc >= 4 || age < 0.f || age > 1.6f) return;
        float cu, cv, cz;
        if (!projeter(cam, x, y, z, cu, cv, cz)) { cu = 0.5f; cv = 0.5f; }
        u.chocUV[nc][0] = std::clamp(cu, -0.5f, 1.5f);
        u.chocUV[nc][1] = std::clamp(cv, -0.5f, 1.5f);
        u.chocUV[nc][2] = age;
        u.chocUV[nc][3] = sorte;
        ++nc;
    };
    if (t.tour[3] >= 0.f) ajouterChoc(t.tour[0], t.tour[1], t.tour[2], t.tour[3], 1.f);
    for (int i = 0; i < trip::kFronts; ++i) {
        const auto& fr = t.u.fronts[i];
        if (fr[3] >= 0.f) ajouterChoc(fr[0], fr[1], fr[2], fr[3] / trip::kVitesseOnde, 3.f);
    }

    return u;
}
} // namespace imagetrip
