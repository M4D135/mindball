// Le glouton : la boule mange les grains de lumière au passage. Trois grosses mites gardent les allées ; un fruit confit, et ce sont elles qu'on mange.
#pragma once
#include "../Rencontre.hpp"
namespace rencontre::labyrinthe {
enum { Grain = 1, Fruit, Mite, Poudre }; // Mite : a apeurée, b laquelle, c et d où elle va ; Fruit : b lequel. p : 0 peur, 1 poudre, 2 à 4 chemins, 5 combien de suite, 6 fruits
inline const Fiche fiche{{"LE GLOUTON", "THE MUNCHER", "EL COMILÓN"}, true, 55.f, 5, 1900, detail::monterSalle<14>, detail::pasSalle<14>, detail::coupSalle<14>};
}
