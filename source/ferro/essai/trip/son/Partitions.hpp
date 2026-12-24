// Ce que jouent les trips. Toutes les hauteurs sont en demi-tons depuis le
// La 110 Hz et restent dans la gamme du jeu (la mineur, accords la, fa, do, sol
// d'une mesure chacun). Une mesure du jeu compte seize cases ; au demi-temps
// du Dub, elle vaut deux temps lents.
#pragma once
#include <cstdint>

namespace tripson {

inline int accordDe(int mesure) { return ((mesure % 4) + 4) % 4; }

// Cinq notes par accord, sans demi-ton entre elles ni contre l'accord : aucune
// ne sonne faux. D'un accord à l'autre, le même degré bouge d'un demi-ton au plus.
inline constexpr int8_t kGamme[4][5] = {{0, 3, 5, 7, 10}, {0, 3, 5, 8, 10}, {0, 3, 5, 7, 10}, {0, 2, 5, 7, 10}};
inline int gamme(int accord, int degre) {
    const int octave = degre >= 0 ? degre / 5 : -((4 - degre) / 5);
    return kGamme[accord][degre - 5 * octave] + 12 * octave;
}

// Arpège montant de l'accord, à partir du milieu du clavier.
inline constexpr int8_t kArpege[4][3] = {{24, 27, 31}, {24, 27, 32}, {22, 27, 31}, {22, 26, 29}};
inline int arpege(int accord, int k) { return kArpege[accord][k % 3] + 12 * (k / 3); }

// ---------------- Dub ----------------
struct NoteDub { int8_t croche; int8_t hauteur; float duree; float force; }; // durée en croches du jeu
// Basse : fondamentale longue sur le premier temps, reprise courte, quinte sur
// le coup de caisse du troisième temps, tierce qui ramène à l'accord suivant.
inline constexpr NoteDub kBasse[2][4][5] = {
    {{{0, -12, 2.5f, 1.f}, {3, -12, .8f, .8f}, {4, -5, 1.6f, .92f}, {6, -9, 1.7f, .86f}, {-1, 0, 0, 0}},
     {{0, -16, 2.5f, 1.f}, {3, -16, .8f, .8f}, {4, -9, 1.6f, .92f}, {6, -12, 1.7f, .86f}, {-1, 0, 0, 0}},
     {{0, -9, 2.5f, 1.f}, {3, -9, .8f, .8f}, {4, -2, 1.6f, .88f}, {6, -5, 1.7f, .86f}, {-1, 0, 0, 0}},
     {{0, -14, 2.5f, 1.f}, {3, -14, .8f, .8f}, {4, -7, 1.6f, .92f}, {6, -10, 1.7f, .86f}, {-1, 0, 0, 0}}},
    // Second tour : la fin de mesure saute à l'octave.
    {{{0, -12, 2.5f, 1.f}, {3, -12, .8f, .8f}, {4, -5, 1.6f, .92f}, {6, 0, .8f, .74f}, {7, -12, .9f, .84f}},
     {{0, -16, 2.5f, 1.f}, {3, -16, .8f, .8f}, {4, -9, 1.6f, .92f}, {6, -4, .8f, .74f}, {7, -16, .9f, .84f}},
     {{0, -9, 2.5f, 1.f}, {3, -9, .8f, .8f}, {4, -2, 1.6f, .88f}, {6, -5, .8f, .8f}, {7, -9, .9f, .84f}},
     {{0, -14, 2.5f, 1.f}, {3, -14, .8f, .8f}, {4, -7, 1.6f, .92f}, {6, -10, .8f, .8f}, {7, -12, .9f, .84f}}}};
inline constexpr int8_t kRacine[4] = {-12, -16, -9, -14};

// Contretemps : trois notes serrées, voix qui bougent le moins possible.
inline constexpr int8_t kContretemps[4][3] = {{15, 19, 24}, {15, 20, 24}, {15, 19, 22}, {14, 17, 22}};

// Petit thème de mélodica, quatre mesures. Au cran 3 : les deux premières.
inline constexpr NoteDub kTheme[4][4] = {
    {{0, 31, 2.5f, 1.f}, {3, 34, 1.f, .8f}, {4, 31, 3.f, .9f}, {-1, 0, 0, 0}},
    {{0, 29, 2.f, 1.f}, {2, 27, 2.f, .85f}, {4, 24, 3.5f, .9f}, {-1, 0, 0, 0}},
    {{2, 22, 1.f, .8f}, {3, 27, 1.f, .85f}, {4, 31, 1.6f, 1.f}, {6, 29, 2.f, .9f}},
    {{0, 29, 2.5f, 1.f}, {3, 26, 1.f, .8f}, {4, 22, 3.5f, .9f}, {-1, 0, 0, 0}}};
// Envol : une seule note longue, la quinte de l'accord, très haut dans l'écho.
inline constexpr int8_t kPlane[4] = {31, 27, 34, 29};

// ---------------- Prisme ----------------
inline constexpr int8_t kMotifA[8] = {0, 2, 1, 3, 2, 4, 3, 2};                         // croches
inline constexpr int8_t kMotifB[16] = {4, 3, 2, 3, 4, 5, 4, 3, 2, 3, 4, 5, 6, 5, 4, 3}; // doubles croches
inline constexpr int8_t kChantA[4] = {38, 34, 41, 36}; // neuvième de l'accord, tenue
inline constexpr int8_t kChantB[4] = {43, 39, 34, 41}; // quinte, en réponse

// Accord de fin : la mineur avec sa neuvième, grave, qui s'éteint.
inline constexpr int8_t kFin[6] = {0, 7, 12, 15, 19, 26};

inline uint32_t hasard(int mesure, int cas) {
    uint32_t h = uint32_t(mesure) * 2654435761u ^ (uint32_t(cas) + 1u) * 40503u;
    h ^= h >> 15; h *= 0x2c1b3c6du; h ^= h >> 12; h *= 0x297a2d39u; h ^= h >> 15;
    return h;
}

} // namespace tripson
