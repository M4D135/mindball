// Le flipper : on est dans la table. Les champignons renvoient la boule sur les bandes, qui la relancent vers le fond : plus elle rebondit, plus ça paie.
#pragma once
#include "../Rencontre.hpp"
namespace rencontre::flipper {
enum { Pare = 1, Bande, Volet, Lune, Flipper }; // Flipper : b côté, a course. p[0] multiplicateur, p[2] tilt, p[3..4] vitre, p[5..6] batteurs.
inline const Fiche fiche{{"LE FLIPPER", "PINBALL", "EL PINBALL"}, true, 50.f, 4, 4000, detail::monterSalle<11>, detail::pasSalle<11>, detail::coupSalle<11>};
}
