// Ce qui flotte jusqu'à la vitre : les trouvailles, les charmes offerts par un gardien vaincu, les éclats. Pas une rencontre : la partie les crée
// et les ramasse (PartieRencontre.inl) ; seul leur dessin passe par le même programme (Butin.metal).
#pragma once
#include "../Rencontre.hpp"
namespace rencontre::butin {
// genre : 1 + bonus::Loot (1 à 16) ; 21 + bonus::Charme (21 à 32) ; 40 un éclat. a : place dans la ribambelle, pour les éclats ; b : 1 quand il est tout près d'être pris.
inline constexpr int kLoot = 1, kCharme = 21, kEclat = 40, kJeton = 44; // kJeton : il ouvre une salle d'arcade
inline void monter(Rencontre& r, const Monde&) { // la vitrine de l'atelier (rang 100 et plus) : tout, côte à côte ; dans le jeu, rien
    if (r.rang < 100) return;
    for (int i = 0; i < 29; ++i) if (auto* c = r.creer(i < 16 ? kLoot + i : i < 28 ? kCharme + i - 16 : kEclat, -390.f + 130.f * float(i % 7), -205.f + 103.f * float(i / 7), 260.f, i < 16 ? 42 : i < 28 ? 48 : 17, i < 16 ? 42 : i < 28 ? 48 : 17, i < 28 ? 42 : 17)) { c->decor = true; c->ronde = true; c->b = i == 16 ? 1.f : 0.f; }
}
inline const Fiche fiche{{"", "", ""}, true, 6.f, 1 << 20, 1 << 20, monter, nullptr, nullptr};
}
