// La Chose (datura) : une ombre qui joue contre nous. Sa vieille porte vitrée suit la boule, mais lentement : il faut viser loin d'elle.
#pragma once
#include "../Rencontre.hpp"
namespace rencontre::duel {
enum { Ombre = 1, Porte, Lambeau }; // Ombre : a elle lève la main, c et d regard ; Porte : a fêlures (1 : fendue, 2 : le carreau est tombé)
inline const Fiche fiche{{"LA CHOSE", "THE THING", "LA COSA"}, false, 60.f, 3, 0, detail::monterGardien<8>, detail::pasGardien<8>, nullptr};
}
