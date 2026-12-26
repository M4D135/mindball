// Pleine vitesse : des guirlandes d'anneaux à suivre avec la vitre, pendant que la boule cogne au loin. Une bogue de verre fait tout lâcher : vite, on ramasse.
#pragma once
#include "../Rencontre.hpp"
namespace rencontre::boucles {
enum { Anneau = 1, Epine, Ressort, Etoile }; // Anneau : a sa place dans la guirlande ; p[0] : pris de suite
inline const Fiche fiche{{"PLEINE VITESSE", "FULL SPEED", "A TODA VELOCIDAD"}, true, 45.f, 5, 2300, detail::monterSalle<16>, detail::pasSalle<16>, detail::coupSalle<16>};
}
