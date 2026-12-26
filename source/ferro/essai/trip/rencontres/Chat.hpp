// Le chat qui sourit (Buvard) : il s'efface, seul son sourire reste, et il reparaît ailleurs. Neuf vies, neuf lunes.
#pragma once
#include "../Rencontre.hpp"
namespace rencontre::chat {
enum { Tete = 1, Faux, Pelote, Lunes }; // Tete : a corps, b sourire et yeux, c clin d'œil, d il va lancer ; Lunes : a combien brillent
inline constexpr float kPlaces[5][2] = {{0, 4}, {-196, -6}, {196, -6}, {-128, 56}, {128, 56}};
inline void monter(Rencontre& r, const Monde&) {
    auto* c = r.creer(Tete, 0, 4, 640, 164, 132, 104, 9 + std::min(r.rang / 3, 3)); c->compte = c->ronde = true; c->marge = 74; c->finit = 1.9f; c->points = 50; c->a = c->b = 1;
    if (auto* l = r.creer(Lunes, 0, -226, 640, 156, 15, 15)) { l->decor = true; l->a = float(c->vies); l->b = float(c->toutes); }
    r.p[1] = 2.4f;
}
inline void pas(Rencontre& r, const Monde& m, const Boule&, const Vitre& v, float dt) {
    auto* c = r.premiere(Tete); if (!c) return;
    const float V = 4.2f - .15f * float(std::min(r.rang, 8)), t = r.depuis; r.p[0] += dt; const float u = r.p[0];
    const auto cran = [](float x) { return std::clamp(x, 0.f, 1.f); };
    c->a = u < V ? 1.f : u < V + 1.9f ? cran(1.f - (u - V) / .5f) : cran((u - V - 1.9f) / .5f);
    c->b = u < V + 1.05f ? 1.f : u < V + 1.4f ? cran(1.f - (u - V - 1.05f) / .35f) : cran((u - V - 1.4f) / .45f);
    if (u >= V + 1.4f && r.p[3] == 0.f) { // plus rien de lui : il change de place
        r.p[3] = 1; int k; do k = int(r.hasard() * 4.99f); while (k == int(r.p[2])); r.p[2] = float(k); r.p[4] = r.entre(-50.f, 60.f);
        if (c->vies * 2 <= c->toutes) for (int i = 1; i <= 2; ++i) { const int q = (k + i * 2) % 5; if (auto* f = r.creer(Faux, kPlaces[q][0], kPlaces[q][1], 745, 128, 104, 60)) { f->dure = f->ronde = true; f->marge = 60; f->finit = .5f; f->b = 1; } }
    }
    if (u >= V + 1.f) for (auto& f : r.cibles) if (f.vive() && f.genre == Faux && f.age > 2.f) f.mort = 0;
    if (u >= V + 2.4f) { r.p[0] = 0; r.p[3] = 0; }
    c->x = kPlaces[int(r.p[2])][0] + 34.f * std::sin(.9f * t); c->y = kPlaces[int(r.p[2])][1] + 14.f * std::sin(1.3f * t); c->z = 640.f + r.p[4]; c->tour = 5.f * std::sin(.7f * t); c->decor = c->a <= .45f;
    c->c = r.combien(Faux) && std::fmod(t, 1.9f) < .4f ? 1.f : 0.f;
    if (auto* l = r.premiere(Lunes)) { l->x += (c->x * .8f - l->x) * std::min(1.f, 3.f * dt); l->z = c->z; l->a = float(c->vies); }
    for (auto& f : r.cibles) if (f.vive() && f.genre == Pelote && f.danger) f.x += 170.f * std::cos(5.4f * f.age) * dt; // elle zigzague
    if (c->a > .99f) r.p[1] -= dt;
    c->d += ((r.p[1] < .6f && c->a > .5f ? 1.f : 0.f) - c->d) * std::min(1.f, 8.f * dt);
    if (r.p[1] <= 0.f) {
        r.lancer(Pelote, c->x, c->y + 40.f, c->z - 110.f, std::clamp(v.x + r.entre(-170.f, 170.f), -m.X + 90.f, m.X - 90.f), std::clamp(v.y + r.entre(-90.f, 90.f), -m.Y + 80.f, m.Y - 80.f), 1.9f, 36.f);
        r.p[1] = std::max(2.2f, 3.4f - .14f * float(r.rang));
    }
}
inline void coup(Rencontre&, const Monde&, Cible& c, Boule&, bool) { if (c.genre == Faux) { c.dure = false; c.mort = 0; } }
inline const Fiche fiche{{"LE CHAT QUI SOURIT", "THE GRINNING CAT", "EL GATO SONRIENTE"}, false, 60.f, 3, 0, monter, pas, coup};
}
