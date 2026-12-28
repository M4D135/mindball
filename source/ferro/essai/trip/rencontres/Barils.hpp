// Les barils : tout en haut de l'échafaudage, un ours en peluche vexé fait rouler des barils ; ils sautent vers la vitre, on les lui renvoie.
#pragma once
#include "../Rencontre.hpp"
namespace rencontre::barils {
enum { Ours = 1, Baril, Vol, Poutre }; // Ours : a positif pour lever un baril, négatif pour baisser les bras, b derrière sa caisse, c et d regard ; Baril et Vol : a roulis, b doré ; Poutre : b laquelle
inline const Fiche fiche{{"LES BARILS", "BARREL TOSS", "LOS BARRILES"}, true, 55.f, 5, 0, detail::monterSalle<12>, detail::pasSalle<12>, detail::coupSalle<12>};
}
