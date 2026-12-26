// La toute première balle : un palet blanc sur du noir. À chaque but, la salle passe à l'époque suivante, jusqu'à la nôtre.
#pragma once
#include "../Rencontre.hpp"
namespace rencontre::pingpong {
enum { Palet = 1, But }; // Palet : a son époque (0 à 5), b et c où il regarde ; But : a son époque
// p[0] : dizaines, ce qu'on a raté ; unités, les buts ; décimales, le passage à l'époque. p[1] : depuis le but. p[2] : buts. p[3] : prochain but
inline void place(Rencontre& r, float& x, float& y) { // toujours loin de l'endroit d'avant, jamais trop
    const float x0 = x, y0 = y; float mieux = 1e9f;
    for (int k = 0; k < 8; ++k) { const float px = -249.f + 166.f * float(k & 3), py = k & 4 ? 112.f : -112.f, e = std::abs(std::hypot(px - x0, py - y0) - 250.f) + 90.f * r.hasard(); if (e < mieux) { mieux = e; x = px; y = py; } }
}
inline void but(Rencontre& r) {
    float x = 0, y = 0; place(r, x, y);
    if (auto* c = r.creer(But, x, y, 930, 84, 84, 14)) { c->compte = true; c->b = x; c->c = y; c->points = 100; c->marge = 14; c->finit = .5f; c->a = r.p[2]; }
}
inline void monter(Rencontre& r, const Monde&) {
    if (auto* c = r.creer(Palet, 0, 0, 800, 74, 74, 20)) { c->dure = true; c->marge = 30; }
    r.p[1] = 2; r.p[4] = -1; but(r);
}
inline void pas(Rencontre& r, const Monde& m, const Boule& b, const Vitre&, float dt) {
    r.p[1] += dt; r.p[0] = 10.f * float(r.blessures) + r.p[2] + std::min(.99f, r.p[1] / 1.4f);
    if (auto* c = r.premiere(Palet)) {
        const float vite = 80.f + 16.f * r.p[2] + 5.f * float(std::min(r.rang, 8)); const bool vient = b.vz > 0 && b.z < c->z; const float tx = vient ? b.x : 0, ty = vient ? b.y : 0, dx = tx - c->x, dy = ty - c->y, l = std::max(1.f, std::hypot(dx, dy)), v = std::min(l, (vient ? vite : 120.f) * dt);
        c->x = std::clamp(c->x + dx / l * v, -m.X + 92.f, m.X - 92.f); c->y = std::clamp(c->y + dy / l * v, -m.Y + 92.f, m.Y - 92.f); c->a = r.p[2];
        c->b += (std::clamp((b.x - c->x) / 260.f, -1.f, 1.f) - c->b) * std::min(1.f, 6.f * dt); c->c += (std::clamp((b.y - c->y) / 180.f, -1.f, 1.f) - c->c) * std::min(1.f, 6.f * dt);
    }
    if (auto* c = r.premiere(But)) { const float k = std::min(1.f, 3.2f * dt); c->x += (c->b - c->x) * k; c->y += (c->c - c->y) * k; }
    if (r.combien(But) == 0 && (r.p[3] += dt) > .55f) { r.p[3] = 0; but(r); }
}
inline void coup(Rencontre& r, const Monde&, Cible& c, Boule&, bool morte) {
    if (c.genre == Palet) { if (auto* k = r.premiere(But)) place(r, k->b, k->c); } // il l'a eue : le but file de l'autre côté
    if (c.genre == But && morte) { r.p[2] = std::min(5.f, r.p[2] + 1.f); r.p[1] = 0; r.p[3] = 0; }
}
inline const Fiche fiche{{"LA PREMIÈRE BALLE", "THE FIRST BALL", "LA PRIMERA BOLA"}, true, 60.f, 5, 600, monter, pas, coup};
}
