// La fringale (herbe) : un hamburger géant, affamé. Chaque coup lui arrache une couche ; il crache des cornichons, à lui renvoyer.
#pragma once
#include "../Rencontre.hpp"
namespace rencontre::fringale {
enum { Burger = 1, Cornichon }; // a : couches qui restent (6 à 0) ; b : bouche ouverte, 0 à 1 ; c, d : où il regarde, -1 à 1
inline const Fiche fiche{{"LA FRINGALE", "THE MUNCHIES", "EL ANTOJO"}, false, 50.f, 3, 0, detail::monterGardien<0>, detail::pasGardien<0>, nullptr};
}
