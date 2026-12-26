// Ils descendent : dix-huit bêtes de fer-blanc marchent en rang, un pas de côté, un pas vers nous, de plus en plus vite. La mère passe au fond.
#pragma once
#include "../Rencontre.hpp"
namespace rencontre::envahisseurs {
enum { Bete = 1, Goutte, Mere }; // Bete : a le pas (0 ou 1), b sorte, c colonne, d rang. p : 0 décalage, 1 sens, 2 prochain pas, 3 avance, 4 parité, 5 mère, 6 goutte
inline const Fiche fiche{{"ILS DESCENDENT", "THEY'RE COMING DOWN", "ESTÁN BAJANDO"}, true, 58.f, 5, 0, detail::monterGardien<13>, detail::pasGardien<13>, nullptr};
}
