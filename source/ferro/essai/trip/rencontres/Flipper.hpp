// Le flipper : on est dans la table. Les champignons renvoient la boule sur les bandes, qui la relancent vers le fond : plus elle rebondit, plus ça paie.
#pragma once
#include "../Rencontre.hpp"
namespace rencontre::flipper {
enum { Pare = 1, Bande, Volet, Lune }; // Pare : b lequel ; Bande : b côté ; Volet : b lequel ; Lune : a contente. p[0] : multiplicateur, 1 à 5 ; p[2] : s de TILT qui restent, la table est morte
inline const Fiche fiche{{"LE FLIPPER", "PINBALL", "EL PINBALL"}, true, 50.f, 4, 4000, detail::monterSalle<11>, detail::pasSalle<11>, detail::coupSalle<11>};
}
