// La chenille (champignons) : dix anneaux qui serpentent derrière une tête triste au chapeau de champignon.
#pragma once
#include "../Rencontre.hpp"
namespace rencontre::chenille {
enum { Tete = 1, Anneau, Rond, Petit }; // Tete : a joues gonflées, b colère, c et d regard ; Anneau : a pas des pattes, b rang 0 à 1
inline const Fiche fiche{{"LA CHENILLE", "THE CATERPILLAR", "LA ORUGA"}, false, 55.f, 3, 0, detail::monterGardien<4>, detail::pasGardien<4>, detail::coupGardien<4>};
}
