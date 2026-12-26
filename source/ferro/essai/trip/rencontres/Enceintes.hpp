// Le mur du son (herbe) : neuf enceintes de fête de rue, et un lion dont la gueule est le haut-parleur.
#pragma once
#include "../Rencontre.hpp"
namespace rencontre::enceintes {
enum { Caisse = 1, Lion, Onde, Cadre, Guirlande }; // Caisse : a charge, b abîmée, c couleur + 4 × modèle, d battement ; Lion : a éveil, b charge, d battement
inline const Fiche fiche{{"LE MUR DU SON", "THE WALL OF SOUND", "EL MURO DE SONIDO"}, false, 60.f, 3, 0, detail::monterGardien<1>, detail::pasGardien<1>, detail::coupGardien<1>};
}
