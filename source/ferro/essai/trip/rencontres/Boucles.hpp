// Pleine vitesse : des guirlandes d'anneaux à suivre avec la vitre, pendant que la boule cogne au loin. Une bogue de verre fait tout lâcher : vite, on ramasse.
#pragma once
#include "../Rencontre.hpp"
namespace rencontre::boucles {
enum { Anneau = 1, Epine, Ressort, Etoile }; // Anneau : a sa place dans la guirlande ; p[0] : pris de suite
inline constexpr float kAllure = 900.f;
inline void courbe(int k, float u, float& x, float& y) {
    constexpr float t = 6.2831853f;
    switch (k & 3) {
        case 0: x = -250.f + 500.f * u; y = 60.f - 150.f * std::sin(.5f * t * u); break;
        case 1: x = 235.f * std::cos(.8f * t * u); y = -120.f + 240.f * u; break;
        case 2: x = 185.f * std::sin(t * u); y = 112.f * std::cos(t * u); break;
        default: x = 250.f - 500.f * u; y = 100.f * std::sin(t * u); break;
    }
}
inline void monter(Rencontre& r, const Monde&) {
    for (int i = 0; i < 3; ++i) if (auto* c = r.creer(Ressort, -255.f + 255.f * float(i), i == 1 ? 60.f : -50.f, 850, 66, 66, 42)) { c->dure = c->ronde = true; c->pousse = 240; c->points = 60; c->marge = 16; c->b = float(i); }
    r.p[1] = .3f; r.p[3] = std::floor(3.99f * r.hasard());
}
inline Cible* anneau(Rencontre& r, float x, float y, float z, float u) { auto* c = r.creer(Anneau, x, y, z, 50, 50, 16); if (c) { c->cadeau = c->ronde = true; c->solide = false; c->points = 25; c->a = u; c->vz = -kAllure; c->finit = .28f; c->marge = 8; } return c; }
inline void pas(Rencontre& r, const Monde& m, const Boule&, const Vitre& v, float dt) {
    constexpr int n = 8;
    if ((r.p[1] -= dt) <= 0.f) { // un anneau de plus dans la guirlande
        const int i = int(r.p[2]), k = int(r.p[3]); float x = 0, y = 0; courbe(k, float(i) / float(n - 1), x, y); if (r.rang & 1) x = -x; anneau(r, x, y, 1500, float(i) / float(n));
        if (i == 4 && r.p[4] >= 1.f) if (auto* e = r.creer(Epine, std::clamp(x > 0 ? x - 265.f : x + 265.f, -m.X + 60.f, m.X - 60.f), std::clamp(-y, -170.f, 170.f), 1500, 48, 48, 44)) { e->decor = true; e->ronde = true; e->vz = -kAllure; e->marge = 12; e->finit = .4f; }
        r.p[1] = .145f; if (++r.p[2] >= float(n)) { r.p[2] = 0; r.p[3] = float((k + 1 + int(1.99f * r.hasard())) & 3); r.p[4] += 1.f; r.p[1] = std::max(.55f, 1.05f - .05f * float(r.rang)); }
    }
    for (auto& c : r.cibles) if (c.vive()) {
        if (c.genre == Anneau && c.reste) { c.vz -= 800.f * dt; c.vy += 260.f * dt; if (std::abs(c.x) > m.X - 50.f) { c.x = std::copysign(m.X - 50.f, c.x); c.vx *= -.75f; } if (std::abs(c.y) > m.Y - 50.f) { c.y = std::copysign(m.Y - 50.f, c.y); c.vy *= -.75f; } if (c.z < -200.f) c.genre = 0; } // ceux qu'on a lâchés rebondissent et reviennent
        else if (c.genre == Anneau && c.z < -60.f && !c.compteur) { c.compteur = 1; r.p[0] = 0; }
        else if (c.genre == Epine && c.z <= 0.f && !c.compteur) {
            const float d = std::min(v.demi, Vitre{}.demi); // une vitre géante n'est pas une punition
            c.compteur = 1; if (std::abs(c.x - v.x) > d + .55f * c.lx || std::abs(c.y - v.y) > d + .55f * c.ly) continue;
            ++r.blessures; r.suite = 0; r.p[0] = 0; c.mort = 0; r.dire(Dit::Blesse, c); r.points = std::max(0, r.points - 150);
            for (int i = 0; i < 6; ++i) { const float a = 1.0472f * float(i) + .4f; if (auto* k = anneau(r, v.x, v.y, 4, float(i) / 6.f)) { k->reste = 1; k->vz = 660; k->vx = 170.f * std::cos(a); k->vy = 120.f * std::sin(a) - 120.f; } }
        } else if (c.genre == Epine && c.z < -260.f) c.genre = 0;
    }
}
inline void coup(Rencontre& r, const Monde&, Cible& c, Boule&, bool) {
    if (c.genre != Anneau) return;
    if (++r.p[0] >= 10.f) { r.p[0] = 0; if (auto* k = r.creer(Etoile, r.entre(-190.f, 190.f), r.entre(-90.f, 90.f), 1400, 54, 54, 30)) { k->cadeau = k->ronde = true; k->solide = false; k->vz = -700; k->points = 250; k->marge = 14; k->finit = .4f; } }
}
inline const Fiche fiche{{"PLEINE VITESSE", "FULL SPEED", "A TODA VELOCIDAD"}, true, 45.f, 5, 2300, monter, pas, coup};
}
