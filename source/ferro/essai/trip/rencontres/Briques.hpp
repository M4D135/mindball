// Le casse-briques : un mur de briques de verre. Derrière, un vitrail se découvre ; passée de l'autre côté, la boule travaille toute seule.
#pragma once
#include "../Rencontre.hpp"
namespace rencontre::briques {
enum { Brique = 1, Capsule }; // Brique : a rangée, b sorte (0 verre, 1 cerclée, 2 poudre, 3 surprise), c colonne ; Capsule : b lequel. p[0] : quelle image, p[1] : temps de boule perçante
inline constexpr int kLarge = 7, kHaut = 5;
inline void monter(Rencontre& r, const Monde&) {
    r.p[0] = std::floor(2.99f * r.hasard()); int sorte[kLarge * kHaut]{};
    for (int k = 0; k < 8;) { const int i = int(34.99f * r.hasard()); if (!sorte[i]) { sorte[i] = k < 4 ? 2 : 3; ++k; } }
    for (int i = 0; i < kLarge * kHaut; ++i) {
        const int rang = i / kLarge, col = i % kLarge; int s = sorte[i]; if (!s && rang == 0 && (col & 1)) s = 1;
        if (auto* c = r.creer(Brique, 114.f * float(col - 3), -186.f + 66.f * float(rang), 700, 53, 29, 30, s == 1 ? 2 : 1)) { c->compte = true; c->a = float(rang); c->b = float(s); c->c = float(col); c->points = s == 1 ? 90 : 50; c->marge = 10; c->finit = .55f; }
    }
}
inline void pas(Rencontre& r, const Monde&, const Boule&, const Vitre&, float dt) {
    r.p[1] = std::max(0.f, r.p[1] - dt);
    for (auto& c : r.cibles) if (c.vive() && c.genre == Brique) { c.z = 700.f + 7.f * std::sin(1.1f * r.depuis + .7f * c.c + .5f * c.a); c.d = r.p[1] > 0 ? 1.f : 0.f; }
    if (r.combien(Brique) == 0) { for (auto& c : r.cibles) if (c.genre == Brique) c.genre = 0; const float image = r.p[0]; monter(r, {}); r.p[0] = image; }
}
inline void sauter(Rencontre& r, Cible& c) { // une brique de poudre emporte ses voisines, et de proche en proche
    for (auto& k : r.cibles) if (&k != &c && k.vive() && k.genre == Brique && std::abs(k.a - c.a) < 1.5f && std::abs(k.c - c.c) < 1.5f) { k.mort = 0; k.vies = 0; r.points += k.points; r.dire(Dit::Casse, k); if (k.b > 1.5f && k.b < 2.5f) sauter(r, k); }
}
inline void coup(Rencontre& r, const Monde& m, Cible& c, Boule& b, bool morte) {
    if (c.genre == Capsule) { if (c.b < .5f) r.p[1] = 4.f; return; }
    if (!morte) return;
    if (r.p[1] > 0 && !b.feu && std::abs(b.z - c.z) > c.lz + m.rayon) b.vz = -b.vz; // perçante : elle ne revient pas
    if (c.b > 1.5f && c.b < 2.5f) sauter(r, c);
    if (c.b > 2.5f) if (auto* k = r.creer(Capsule, c.x, c.y, c.z - 40.f, 40, 26, 26)) { k->cadeau = true; k->solide = false; k->b = r.hasard() < .55f ? 0.f : 1.f; k->points = k->b < .5f ? 50 : 250; const float u = k->z / 430.f; k->vz = -430; k->vx = (r.entre(-180.f, 180.f) - k->x) / u; k->vy = (r.entre(-80.f, 80.f) - k->y) / u; k->marge = 12; k->finit = .35f; }
}
inline const Fiche fiche{{"LE CASSE-BRIQUES", "BRICK BREAKER", "ROMPELADRILLOS"}, true, 50.f, 4, 1700, monter, pas, coup};
}
