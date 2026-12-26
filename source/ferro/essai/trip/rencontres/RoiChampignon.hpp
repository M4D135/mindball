// Le roi champignon : chaque coup le fait rétrécir ou grandir ; petit, il détale. Sa cour saute devant lui.
#pragma once
#include "../Rencontre.hpp"
namespace rencontre::roichampignon {
enum { Roi = 1, Cour, Vesse }; // Roi : a il va cracher, b taille, c et d regard ; Cour : b quel visage
inline const Fiche fiche{{"LE ROI CHAMPIGNON", "THE MUSHROOM KING", "EL REY HONGO"}, false, 60.f, 3, 0, detail::monterGardien<5>, detail::pasGardien<5>, detail::coupGardien<5>};
}
