// Le glouton : la boule mange les grains de lumière au passage. Trois grosses mites gardent les allées ; un fruit confit, et ce sont elles qu'on mange.
#pragma once
#include "../Rencontre.hpp"
namespace rencontre::labyrinthe {
enum { Grain = 1, Fruit, Mite, Poudre }; // Mite : a apeurée, b laquelle, c et d où elle va ; Fruit : b lequel. p : 0 peur, 1 poudre, 2 à 4 chemins, 5 combien de suite, 6 fruits
inline void semer(Rencontre& r) {
    for (int k = 0; k < 2; ++k) for (int j = 0; j < 3; ++j) for (int i = 0; i < 6; ++i) if (auto* c = r.creer(Grain, 128.f * (float(i) - 2.5f), 116.f * float(j - 1), 560.f + 250.f * float(k), 20, 20, 20)) { c->compte = c->ronde = true; c->solide = false; c->points = 25; c->marge = 10; c->finit = .3f; c->b = float(i + 6 * j); }
}
inline void fruit(Rencontre& r, int i) { if (auto* c = r.creer(Fruit, i ? 330.f : -330.f, i ? 128.f : -128.f, 690, 40, 40, 38)) { c->compte = c->ronde = true; c->solide = false; c->points = 50; c->b = float(i); c->marge = 16; c->finit = .4f; } }
inline void chemin(Rencontre& r, Cible& c) { const float u = r.p[size_t(2 + int(c.b))], x = 272.f * std::sin(.62f * u + 2.1f * c.b), y = 122.f * std::sin(.97f * u + 1.3f * c.b); c.c += (std::clamp((x - c.x) * .4f, -1.f, 1.f) - c.c) * .2f; c.d += (std::clamp((y - c.y) * .4f, -1.f, 1.f) - c.d) * .2f; c.x = x; c.y = y; c.z = 685.f + 46.f * std::sin(.5f * u + c.b); }
inline void mite(Rencontre& r, int i) { if (auto* c = r.creer(Mite, 0, 0, 690, 74, 59, 50)) { c->ronde = c->dure = true; c->b = float(i); c->pousse = 150; c->marge = 40; c->finit = .8f; chemin(r, *c); } }
inline void monter(Rencontre& r, const Monde&) { semer(r); for (int i = 0; i < 2; ++i) fruit(r, i); for (int i = 0; i < 3; ++i) { r.p[size_t(2 + i)] = 2.f * float(i); mite(r, i); } r.p[1] = 2.6f; }
inline void pas(Rencontre& r, const Monde& m, const Boule&, const Vitre& v, float dt) {
    r.p[0] = std::max(0.f, r.p[0] - dt); const bool peur = r.p[0] > 0; bool la[3]{};
    for (auto& c : r.cibles) if (c.vive()) {
        if (c.genre == Mite) { const int i = int(c.b); la[i] = true; r.p[size_t(2 + i)] += dt * (peur ? .45f : 1.f); chemin(r, c); c.dure = !peur; c.compte = peur; c.a += ((peur ? std::min(1.f, .45f + r.p[0]) : 0.f) - c.a) * std::min(1.f, 7.f * dt); c.points = 150 << std::min(3, int(r.p[5])); }
        else if (c.genre == Fruit) { c.y = (c.b > .5f ? 128.f : -128.f) + 7.f * std::sin(2.f * r.depuis + c.b); }
    }
    if (!peur) { r.p[5] = 0; r.p[6] += dt; for (int i = 0; i < 3; ++i) if (!la[i] && r.p[6] > 1.2f) { mite(r, i); r.p[6] = 0; } }
    if (r.combien(Fruit) == 0 && !peur && (r.p[7] += dt) > 7.f) { r.p[7] = 0; for (auto& c : r.cibles) if (c.genre == Fruit) c.genre = 0; fruit(r, r.hasard() < .5f ? 0 : 1); }
    if (r.combien(Grain) == 0) { for (auto& c : r.cibles) if (c.genre == Grain) c.genre = 0; r.points += 200; semer(r); }
    if (!peur && (r.p[1] -= dt) <= 0.f && r.combien(Poudre) < 2) {
        r.p[1] = std::max(1.7f, 3.f - .1f * float(r.rang)); int k = int(2.99f * r.hasard());
        for (const auto& c : r.cibles) if (c.vive() && c.genre == Mite && k-- == 0) { if (auto* g = r.lancer(Poudre, c.x, c.y, c.z - 50.f, std::clamp(v.x + r.entre(-180.f, 180.f), -m.X + 90.f, m.X - 90.f), std::clamp(v.y + r.entre(-90.f, 90.f), -m.Y + 80.f, m.Y - 80.f), 1.9f, 30.f)) { g->b = c.b; g->marge = 14; } break; }
    }
}
inline void coup(Rencontre& r, const Monde&, Cible& c, Boule&, bool morte) {
    if (c.genre == Fruit && morte) { r.p[0] = 6.5f; r.p[5] = 0; }
    else if (c.genre == Mite && morte) { c.compte = false; r.p[5] += 1.f; r.p[6] = 0; }
}
inline const Fiche fiche{{"LE GLOUTON", "THE MUNCHER", "EL COMILÓN"}, true, 55.f, 5, 1900, monter, pas, coup};
}
