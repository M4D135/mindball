// Saute et ramasse : un petit monde à étages bricolé en jouets. Les coffrets lâchent des trésors, les diables à ressort crachent des bogues, le canard à clé file.
#pragma once
#include "../Rencontre.hpp"
namespace rencontre::plateformes {
enum { Coffret = 1, Brique, Diable, Canard, Tresor, Bogue, Cache }; // Coffret : a déjà ouvert ; Diable : a sorti, b lequel, c bouche ; Canard : a sens ; Tresor : b lequel ; Cache : un coffret qu'on ne voit pas
inline void rangee(Rencontre& r) {
    for (int i = 0; i < 12; ++i) {
        const bool haut = i > 8, coffre = haut ? i == 10 : i & 1; const float x = haut ? -88.f + 88.f * float(i - 9) : -352.f + 88.f * float(i), y = haut ? -186.f : -62.f;
        if (auto* c = r.creer(coffre ? Coffret : Brique, x, y, 680, 40, 40, 40, coffre ? 2 : 1)) { c->compte = coffre; c->points = coffre ? 60 : 40; c->marge = coffre ? 40 : 8; c->finit = .6f; }
    }
}
inline void diable(Rencontre& r, int i) { if (auto* c = r.creer(Diable, -245.f + 245.f * float(i), 236, 600, 44, 70, 40)) { c->decor = true; c->b = float(i); c->points = 120; c->marge = 26; c->finit = .8f; } }
inline void monter(Rencontre& r, const Monde&) { rangee(r); for (int i = 0; i < 3; ++i) { diable(r, i); r.p[size_t(2 + i)] = -1; } r.p[1] = 4;
    if (auto* c = r.creer(Cache, (r.hasard() < .5f ? -1.f : 1.f) * (r.hasard() < .5f ? 128.f : 290.f), 56, 600, 40, 40, 40, 99)) { c->cachee = true; c->solide = false; c->points = 200; c->marge = 40; } }
inline void pas(Rencontre& r, const Monde& m, const Boule&, const Vitre& v, float dt) {
    if (r.combien(Coffret) == 0 && (r.p[0] += dt) > .8f) { r.p[0] = 0; r.points += 200; for (auto& c : r.cibles) { if (c.vive() && c.genre == Brique) c.mort = 0; else if (c.genre == Coffret || (c.genre == Canard && !c.vive())) c.genre = 0; } rangee(r); }
    bool la[3]{};
    for (auto& c : r.cibles) if (c.genre == Diable) {
        const int i = int(c.b); la[i] = true; if (!c.vive()) continue;
        const float u = std::fmod(r.depuis + 1.15f * c.b, 3.45f), sorti = u < 2.f ? 1.f : 0.f; c.a += (sorti - c.a) * std::min(1.f, 9.f * dt); c.y = 236.f - 78.f * c.a; c.decor = c.a < .55f; c.tour = 9.f * std::sin(6.f * r.depuis + c.b) * c.a;
        c.c += ((u > .75f && u < 1.5f ? 1.f : 0.f) - c.c) * std::min(1.f, 8.f * dt);
        if (u >= 1.5f && u - dt < 1.5f && r.combien(Bogue) < 2 && r.hasard() < .60f) if (auto* k = r.lancer(Bogue, c.x, c.y - 30.f, c.z - 60.f, std::clamp(v.x + r.entre(-190.f, 190.f), -m.X + 90.f, m.X - 90.f), std::clamp(v.y + r.entre(-80.f, 80.f), -m.Y + 80.f, m.Y - 80.f), 1.75f, 34.f)) k->marge = 10;
    }
    for (int i = 0; i < 3; ++i) if (!la[i] && (r.p[size_t(2 + i)] += dt) > 1.6f) { r.p[size_t(2 + i)] = 0; diable(r, i); }
    if (auto* c = r.premiere(Canard)) { c->y = 196.f - 9.f * std::abs(std::sin(9.f * c->age)); c->tour = 5.f * std::sin(9.f * c->age); if (std::abs(c->x) > 560.f) c->genre = 0; }
    else if ((r.p[1] -= dt) <= 0.f) { r.p[1] = 6.f; const float s = r.hasard() < .5f ? -1.f : 1.f; if (auto* k = r.creer(Canard, -s * 540.f, 196, 470, 52, 46, 34)) { k->ronde = true; k->compte = true; k->vx = s * 250.f; k->a = s; k->points = 300; k->marge = 26; k->finit = .8f; } }
}
inline void coup(Rencontre& r, const Monde&, Cible& c, Boule&, bool) {
    if (c.genre == Cache) { c.genre = Coffret; c.cachee = false; c.solide = true; c.vies = 1; c.toutes = 1; c.finit = .6f; }
    if (c.genre != Coffret) return;
    c.a = 1; if (auto* k = r.creer(Tresor, c.x, c.y - 46.f, c.z - 50.f, 36, 36, 30)) { k->cadeau = k->ronde = true; k->solide = false; k->points = 150; k->b = std::floor(2.99f * r.hasard()); const float u = k->z / 470.f; k->vz = -470; k->vx = (r.entre(-200.f, 200.f) - k->x) / u; k->vy = (r.entre(-90.f, 90.f) - k->y) / u; k->marge = 10; k->finit = .35f; }
}
inline const Fiche fiche{{"SAUTE ET RAMASSE", "JUMP AND GRAB", "SALTA Y AGARRA"}, true, 55.f, 5, 3400, monter, pas, coup};
}
