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

// ---------------- Dub roots (variantes 0, 1, 2 ; variante 3 inchangée) ----------------
// Position c en doubles croches du jeu (0..15, une mesure du jeu = deux temps lents à 70 BPM),
// durée en cases (1 case ≈ 107 ms). Composition originale sur la grille la, fa, do, sol.
struct NoteRoots { int8_t c; int8_t hauteur; float duree; float force; float echo; };

// Cuivres à deux voix (trombone grave, saxophone plus haut) : deux mesures jouées, deux mesures de silence.
inline constexpr NoteRoots kTrombone[2][3] = {
    {{0, 12, 3.4f, .95f, .25f}, {6, 15, 1.7f, .78f, 0.f}, {8, 19, 4.6f, .92f, .45f}},
    {{0, 12, 3.2f, .90f, .20f}, {8, 15, 2.1f, .84f, 0.f}, {11, 12, 2.9f, .88f, .62f}}};
inline constexpr NoteRoots kSaxo[2][3] = {
    {{0, 19, 3.2f, .90f, .25f}, {6, 22, 1.6f, .76f, 0.f}, {8, 24, 4.8f, .94f, .48f}},
    {{0, 20, 3.1f, .88f, .22f}, {8, 24, 2.0f, .86f, 0.f}, {11, 20, 2.9f, .90f, .66f}}};

// Mélodica mineure traînante : répond aux cuivres et finit chaque phrase dans l'écho.
inline constexpr NoteRoots kMelodicaRoots[4][4] = {
    {{2, 31, 3.5f, .95f, .42f}, {8, 34, 2.5f, .85f, .28f}, {12, 31, 3.4f, .92f, .76f}, {-1, 0, 0, 0, 0}},
    {{4, 29, 3.2f, .92f, .35f}, {8, 27, 2.8f, .88f, .32f}, {12, 24, 3.3f, .90f, .78f}, {-1, 0, 0, 0, 0}},
    {{0, 22, 2.5f, .86f, .25f}, {4, 27, 2.3f, .90f, .30f}, {8, 31, 3.2f, .96f, .40f}, {12, 29, 3.3f, .90f, .75f}},
    {{2, 29, 2.7f, .92f, .32f}, {6, 26, 2.1f, .82f, .28f}, {8, 22, 4.8f, .90f, .82f}, {-1, 0, 0, 0, 0}}};

// ---------------- Prisme ----------------
// Croches (-1 laisse résonner la précédente). La seconde main occupe les
// espaces du chant, puis retrouve ses seize doubles croches quand il se tait.
inline constexpr int8_t kMotifA[4][8] = {
    {0, 2, 1, 3, 2, 4, 3, 2}, {3, 2, 0, -1, 1, 2, 4, -1},
    {0, -1, 1, 2, -1, 3, 2, 1}, {0, 3, 0, 4, 0, 3, 2, 4}
};
inline constexpr uint16_t kReponsePrisme[4] = {0xaaaa, 0xe8e8, 0x9292, 0xbaba};
inline constexpr int8_t kMotifB[16] = {4, 3, 2, 3, 4, 5, 4, 3, 2, 3, 4, 5, 6, 5, 4, 3}; // doubles croches
inline constexpr int8_t kChantA[4] = {38, 34, 41, 36}; // neuvième de l'accord, tenue
inline constexpr int8_t kChantB[4] = {43, 39, 34, 41}; // quinte, en réponse

// Chants des lieux. Appel et réponse sur deux mesures. La hauteur est un
// degré de gamme(), donc la phrase peut commencer sur n'importe quel accord.
// Un appui long peut vivre seul avant que les notes de passage n'arrivent.
struct NoteLieu { int8_t caseDebut, degre, cases; };
inline constexpr NoteLieu kChantPrisme[4][8] = {
    // Palais de cristal : quinte ascendante et retombée en escalier.
    {{0, 5, 5}, {6, 8, 3}, {9, 9, 2}, {12, 8, 4}, {17, 7, 5}, {23, 6, 2}, {26, 5, 5}},
    // Récif : deux vagues décalées, la seconde plus ample.
    {{2, 4, 6}, {9, 5, 2}, {11, 6, 4}, {18, 5, 5}, {23, 8, 2}, {25, 7, 2}, {27, 6, 4}},
    // Forêt géante : bois frappés, accents groupés par trois.
    {{0, 3, 5}, {5, 5, 2}, {8, 4, 2}, {11, 3, 4}, {16, 6, 4}, {21, 5, 2}, {24, 3, 2}, {27, 4, 4}},
    // Ceux qui regardent : syncopes courtes autour d'une note pivot.
    {{0, 6, 4}, {5, 6, 2}, {7, 8, 2}, {10, 5, 4}, {15, 6, 2}, {18, 9, 4}, {23, 8, 2}, {26, 6, 5}}
};
inline constexpr NoteLieu kChantDub[4][8] = {
    // Negril : les lames répondent aux cuivres.
    {{2, 8, 4}, {7, 6, 2}, {10, 5, 5}, {17, 5, 2}, {19, 6, 3}, {23, 8, 2}, {26, 7, 5}},
    // Blue Mountains : flûte au loin, de la place pour les tambours.
    {{3, 6, 6}, {10, 8, 2}, {12, 9, 3}, {18, 8, 5}, {24, 5, 6}},
    // Kingston : réponses de cuivre à contretemps des quatre grosses caisses.
    {{1, 4, 2}, {3, 5, 3}, {7, 6, 2}, {10, 8, 4}, {17, 8, 2}, {19, 6, 2}, {22, 5, 4}, {29, 4, 2}},
    // Cabane : guitare pincée, dernière note laissée à la bande.
    {{0, 5, 4}, {6, 3, 2}, {9, 4, 4}, {14, 5, 2}, {17, 6, 5}, {22, 4, 2}, {25, 3, 6}}
};

// L'Enfer suit les intervalles du bourdon au lieu des accords du couloir.
// Les indices désignent les voix des deux grappes de kGrappe (Astral.hpp).
inline constexpr NoteLieu kChantEnfer[3][8] = {
    {{0, 0, 3}, {3, 0, 2}, {6, 1, 2}, {10, 2, 4}, {16, 0, 4}, {19, 2, 2}, {25, 1, 3}, {28, 0, 4}}, // Chair
    {{0, 0, 8}, {8, 2, 7}, {16, 1, 11}, {27, 0, 4}},                                               // Messe
    {{2, 3, 4}, {6, 2, 2}, {9, 1, 5}, {17, 3, 4}, {22, 2, 2}, {24, 1, 2}, {27, 0, 4}}                 // Asile
};

// Accord de fin : la mineur avec sa neuvième, grave, qui s'éteint.
inline constexpr int8_t kFin[6] = {0, 7, 12, 15, 19, 26};

inline uint32_t hasard(int mesure, int cas) {
    uint32_t h = uint32_t(mesure) * 2654435761u ^ (uint32_t(cas) + 1u) * 40503u;
    h ^= h >> 15; h *= 0x2c1b3c6du; h ^= h >> 12; h *= 0x297a2d39u; h ^= h >> 15;
    return h;
}

} // namespace tripson
