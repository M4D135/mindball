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

// Sélection LOD à hystérésis (évite tout clignotement ou pop à la frontière).
struct EtatLod {
    int niveau = 0; // 0 = proche, 1 = moyen, 2 = lointain
    int evaluer(float distance, bool qualiteBasse) {
        const float seuil1Haut = qualiteBasse ? 2050.f : 3100.f;
        const float seuil1Bas  = qualiteBasse ? 1750.f : 2750.f;
        const float seuil2Haut = qualiteBasse ? 3500.f : 5000.f;
        const float seuil2Bas  = qualiteBasse ? 3150.f : 4550.f;
        if (niveau == 0) {
            if (distance > seuil2Haut) niveau = 2;
            else if (distance > seuil1Haut) niveau = 1;
        } else if (niveau == 1) {
            if (distance > seuil2Haut) niveau = 2;
            else if (distance < seuil1Bas) niveau = 0;
        } else {
            if (distance < seuil1Bas) niveau = 0;
            else if (distance < seuil2Bas) niveau = 1;
        }
        return niveau;
    }
};

inline float fonduDistance(float distance, float debut, float fin) {
    if (fin <= debut) return distance < debut ? 1.f : 0.f;
    const float u = std::clamp((distance - debut) / (fin - debut), 0.f, 1.f);
    return 1.f - u * u * (3.f - 2.f * u);
}

inline std::uint32_t hachage(std::uint32_t x) {
    x ^= x >> 16;
    x *= 0x7feb352du;
    x ^= x >> 15;
    x *= 0x846ca68bu;
    return x ^ (x >> 16);
}

template<class Ajouter>
void construire(float w, float h, float base, float span, float oeilZ,
                float proche, float loin, std::uint32_t graine,
                bool qualiteBasse, Ajouter ajouter) {
    const auto place = [&](Element e, Pt p, Pt t, Pt ang = {}, float nuance = 0.f, float alpha = 1.f) {
        if (alpha <= 0.01f) return;
        if (p.z + t.z * .5f >= proche && p.z - t.z * .5f <= loin)
            ajouter(Objet{e, p, t, ang, nuance, alpha});
    };
    const float milieu = base + span * .5f;
    for (int s : {-1, 1}) {
        const auto x = [&](float d) { return s * (w + d); };
        // Enveloppe de ciel directionnel (côtés + haut/bas + fonds d'extrémité) :
        // le fragment lit normalize(monde - oeil), donc aucune bande sombre aux raccords.
        place(CielFond, {x(retraitCiel), 0.f, milieu}, {6.f, 2.f * h + 260.f, span + 40.f});
        place(CielFond, {x(retraitCiel * .5f), h + 128.f, milieu}, {retraitCiel + 12.f, 6.f, span + 40.f});
        place(CielFond, {x(retraitCiel * .5f), -h - 128.f, milieu}, {retraitCiel + 12.f, 6.f, span + 40.f});
        place(CielFond, {x(retraitCiel * .5f + 4.f), 0.f, base + span + 2.f}, {retraitCiel - 4.f, 2.f * h + 260.f, 6.f});
        place(CielFond, {x(retraitCiel * .5f + 4.f), 0.f, base - 2.f}, {retraitCiel - 4.f, 2.f * h + 260.f, 6.f});

        // Vitrage de la baie et encadrement proche (repère d'échelle continu).
        place(Vitre, {x(retraitVitre), 0.f, milieu}, {2.f, 2.f * h - 16.f, span});
        for (int dessus : {-1, 1}) {
            place(Meneau, {x(15.f), dessus * (h - 6.f), milieu}, {24.f, 12.f, span});
            place(Lisere, {x(29.f), dessus * (h - 12.f), milieu}, {2.5f, 3.6f, span}, {}, float(dessus == 1));
        }

        // Montants verticaux réguliers (repères de vitesse et d'échelle proches).
        const float pasMeneau = qualiteBasse ? 1550.f : 1120.f;
        const int nbMeneaux = std::clamp(int(span / pasMeneau), 3, 12);
        for (int i = 0; i <= nbMeneaux; ++i) {
            const float z = base + float(i) * (span / float(nbMeneaux));
            const float dist = std::abs(z - oeilZ);
            if (dist > 7800.f) continue;
            place(Meneau, {x(18.f), 0.f, z}, {22.f, 2.f * h - 10.f, 14.f});
        }

        // Parallaxe milieu : pylônes orbitaux + éclats rocheux multi-échelle hors couloir.
        // Le fondu progressif élimine tout pop de LOD à la distance de coupure.
        const int nbPylones = qualiteBasse ? std::clamp(int(span / 2100.f), 2, 5)
                                           : std::clamp(int(span / 1380.f), 4, 9);
        for (int i = 0; i < nbPylones; ++i) {
            const auto v = hachage(graine + std::uint32_t(i) * 1931u + (s < 0 ? 4127u : 9377u));
            const float f0 = float(v & 255u) / 255.f;
            const float f1 = float((v >> 8) & 255u) / 255.f;
            const float f2 = float((v >> 16) & 255u) / 255.f;
            const float z = base + (float(i) + .28f + .44f * f0) * (span / float(nbPylones));
            const float dist = std::max(0.f, z - oeilZ);
            const float portee = qualiteBasse ? 4600.f : 6600.f;
            const float alpha = fonduDistance(dist, portee * .72f, portee);
            if (alpha <= 0.02f) continue;

            // Pylône structural oblique (échelle moyenne : ~3 à 5 m de haut).
            const float profondeurX = 165.f + 225.f * f1;
            const float inclinaison = (f2 - .5f) * .42f;
            place(PyloneMilieu, {x(profondeurX), (f0 - .5f) * h * .52f, z},
                  {38.f + 26.f * f2, h * (1.25f + .55f * f1), 44.f + 28.f * f0},
                  {inclinaison * .5f, 0.f, s * inclinaison}, f1, alpha);

            // Traverse secondaire uniquement dans le champ proche/moyen (LOD sobre).
            const float alphaDetail = fonduDistance(dist, qualiteBasse ? 1600.f : 2700.f,
                                                    qualiteBasse ? 2400.f : 3800.f);
            if (alphaDetail > 0.05f) {
                place(PyloneMilieu, {x(profondeurX - 18.f), (f1 - .5f) * h * .65f, z + 36.f},
                      {88.f + 42.f * f0, 14.f, 18.f}, {0.f, s * .25f, 0.f}, f0, alphaDetail);
            }

            // Éclat d'anneau en dérive (parallaxe différentielle contre le ciel).
            if (!qualiteBasse || (i & 1) == 0) {
                const float rx = 250.f + 275.f * f2;
                const float ry = (f1 - .5f) * h * 1.15f;
                const float rz = z + (f0 - .5f) * 420.f;
                const float taille = 34.f + 62.f * f0;
                place(EclatAnneau, {x(rx), ry, rz},
                      {taille * (1.1f + .4f * f1), taille * (.7f + .5f * f2), taille * (.85f + .45f * f0)},
                      {f0 * 2.1f, f1 * 3.1f, f2 * 1.7f}, f2, alpha);
            }
        }

        // Repères d'anneau lointains (grandes silhouettes proches de la limite du champ moyen).
        if (!qualiteBasse) {
            const int nbBalises = std::clamp(int(span / 2600.f), 2, 4);
            for (int i = 0; i < nbBalises; ++i) {
                const auto v = hachage(graine ^ (std::uint32_t(i) * 7919u + (s < 0 ? 113u : 541u)));
                const float f0 = float(v & 255u) / 255.f;
                const float f1 = float((v >> 8) & 255u) / 255.f;
                const float z = base + (float(i) + .5f) * (span / float(nbBalises));
                const float dist = std::max(0.f, z - oeilZ);
                const float alpha = fonduDistance(dist, 5400.f, 7600.f);
                if (alpha <= 0.02f) continue;
                place(BaliseLoin, {x(470.f + 115.f * f0), (f1 - .5f) * h * 1.2f, z},
                      {92.f + 56.f * f1, 24.f + 18.f * f0, 145.f + 90.f * f1},
                      {0.f, s * .18f, (f0 - .5f) * .35f}, f0, alpha);
            }
        }
    }
}
}
