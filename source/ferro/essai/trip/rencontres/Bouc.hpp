// Le bouc (messe noire) : tant que trois de ses cinq cierges brûlent, rien ne l'atteint ; à mi-vie il en rallume trois.
#pragma once
#include "../Rencontre.hpp"
namespace rencontre::bouc {
enum { Tete = 1, Corne, Cierge, Braise }; // Tete : a gueule, b colère, c et d regard ; Corne : b de quel côté ; Cierge : a flamme
inline const Fiche fiche{{"LE BOUC", "THE GOAT", "EL MACHO CABRÍO"}, false, 60.f, 3, 0, detail::monterGardien<18>, detail::pasGardien<18>, detail::coupGardien<18>};
}
