// Saute et ramasse : un petit monde à étages bricolé en jouets. Les coffrets lâchent des trésors, les diables à ressort crachent des bogues, le canard à clé file.
#pragma once
#include "../Rencontre.hpp"
namespace rencontre::plateformes {
enum { Coffret = 1, Brique, Diable, Canard, Tresor, Bogue, Cache }; // Coffret : a déjà ouvert ; Diable : a sorti, b lequel, c bouche ; Canard : a sens ; Tresor : b lequel ; Cache : un coffret qu'on ne voit pas
inline const Fiche fiche{{"SAUTE ET RAMASSE", "JUMP AND GRAB", "SALTA Y AGARRA"}, true, 55.f, 5, 3400, detail::monterSalle<15>, detail::pasSalle<15>, detail::coupSalle<15>};
}
