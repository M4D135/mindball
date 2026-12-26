// Le chat qui sourit (Buvard) : il s'efface, seul son sourire reste, et il reparaît ailleurs. Neuf vies, neuf lunes.
#pragma once
#include "../Rencontre.hpp"
namespace rencontre::chat {
enum { Tete = 1, Faux, Pelote, Lunes }; // Tete : a corps, b sourire et yeux, c clin d'œil, d il va lancer ; Lunes : a combien brillent
inline const Fiche fiche{{"LE CHAT QUI SOURIT", "THE GRINNING CAT", "EL GATO SONRIENTE"}, false, 60.f, 3, 0, detail::monterGardien<2>, detail::pasGardien<2>, detail::coupGardien<2>};
}
