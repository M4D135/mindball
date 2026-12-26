// Le casse-briques : un mur de briques de verre. Derrière, un vitrail se découvre ; passée de l'autre côté, la boule travaille toute seule.
#pragma once
#include "../Rencontre.hpp"
namespace rencontre::briques {
enum { Brique = 1, Capsule }; // Brique : a rangée, b sorte (0 verre, 1 cerclée, 2 poudre, 3 surprise), c colonne ; Capsule : b lequel. p[0] : quelle image, p[1] : temps de boule perçante
inline const Fiche fiche{{"LE CASSE-BRIQUES", "BRICK BREAKER", "ROMPELADRILLOS"}, true, 50.f, 4, 1700, detail::monterSalle<10>, detail::pasSalle<10>, detail::coupSalle<10>};
}
