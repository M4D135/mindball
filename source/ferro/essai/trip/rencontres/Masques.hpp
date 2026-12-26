// Le bouffon aux trois masques (Neon) : un bonneteau. Le vrai montre son œil, puis les trois se croisent ; il faut le frapper, lui.
#pragma once
#include "../Rencontre.hpp"
namespace rencontre::masques {
enum { Masque = 1, Grelot, Bonnet }; // Masque : a ouvert, b lequel (0 rit, 1 pleure, 2 tire la langue), c éclat de rire
inline const Fiche fiche{{"LE BOUFFON", "THE JESTER", "EL BUFÓN"}, false, 60.f, 3, 0, detail::monterGardien<6>, detail::pasGardien<6>, detail::coupGardien<6>};
}
