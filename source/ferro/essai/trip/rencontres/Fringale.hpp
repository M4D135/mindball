// La fringale (herbe) : un hamburger géant, affamé. Chaque coup lui arrache une couche ; il crache des cornichons, à lui renvoyer.
#pragma once
#include "../Rencontre.hpp"
namespace rencontre::fringale {
enum { Burger = 1, Cornichon }; // a : couches qui restent (6 à 0) ; b : bouche ouverte, 0 à 1 ; c, d : où il regarde, -1 à 1
inline void monter(Rencontre& r, const Monde&) {
    auto* c = r.creer(Burger, 0, -10, 640, 212, 176, 170, 12 + std::min(r.rang / 2, 4));
    c->compte = true; c->ronde = true; c->marge = 34; c->finit = 1.9f; c->a = 6; c->points = 50; r.p[1] = 2.2f;
}
inline void pas(Rencontre& r, const Monde& m, const Boule& b, const Vitre& v, float dt) {
    auto* c = r.premiere(Burger); if (!c) return;
    const float t = r.depuis, vite = 1.f + .05f * float(std::min(r.rang, 10));
    // Il se dandine d'un bord à l'autre et rebondit, comme un gros ballon plein.
    c->x = .46f * m.X * std::sin(.62f * vite * t); c->y = 38.f - 62.f * std::abs(std::sin(1.45f * vite * t)); c->z = 650.f + 70.f * std::sin(.41f * t);
    c->tour = 9.f * std::cos(.62f * vite * t); c->a = std::ceil(6.f * float(c->vies) / float(c->toutes));
    c->c += (std::clamp((b.x - c->x) / 300.f, -1.f, 1.f) - c->c) * std::min(1.f, 6.f * dt); c->d += (std::clamp((b.y - c->y) / 220.f, -1.f, 1.f) - c->d) * std::min(1.f, 6.f * dt);
    // La bouche s'ouvre une demi-seconde avant qu'il ne crache : on a le temps de le voir venir.
    r.p[1] -= dt; c->b += ((r.p[1] < .55f ? 1.f : .12f) - c->b) * std::min(1.f, 9.f * dt);
    if (r.p[1] <= 0.f) {
        const int n = r.rang >= 4 && c->vies * 2 < c->toutes ? 2 : 1;
        for (int i = 0; i < n; ++i) r.lancer(Cornichon, c->x, c->y + 26.f, c->z - 150.f, std::clamp(v.x + r.entre(-190.f, 190.f), -m.X + 90.f, m.X - 90.f), std::clamp(v.y + r.entre(-90.f, 90.f), -m.Y + 80.f, m.Y - 80.f), 1.75f / vite + .35f * float(i), 34.f);
        r.p[1] = std::max(2.4f, 4.2f - .16f * float(r.rang)) + r.entre(0.f, .8f);
    }
}
inline const Fiche fiche{{"LA FRINGALE", "THE MUNCHIES", "EL ANTOJO"}, false, 50.f, 3, 0, monter, pas, nullptr};
}
