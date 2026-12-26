// La mante (Neon) : ses deux pattes parent la boule et s'ouvrent l'une après l'autre ; alors seulement on atteint la tête.
#pragma once
#include "../Rencontre.hpp"
namespace rencontre::mante {
enum { Tete = 1, Patte, Solide, Thorax, Ailes }; // Tete : a elle opère, c et d regard ; Patte : a ouverte, b de quel côté
inline const Fiche fiche{{"LA MANTE", "THE MANTIS", "LA MANTIS"}, false, 60.f, 3, 0, detail::monterGardien<7>, detail::pasGardien<7>, nullptr};
}
