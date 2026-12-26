// La Chose (datura) : une ombre qui joue contre nous. Sa vieille porte vitrée suit la boule, mais lentement : il faut viser loin d'elle.
#pragma once
#include "../Rencontre.hpp"
namespace rencontre::duel {
enum { Ombre = 1, Porte, Lambeau }; // Ombre : a elle lève la main, c et d regard ; Porte : a fêlures (1 : fendue, 2 : le carreau est tombé)
inline void monter(Rencontre& r, const Monde&) {
    auto* c = r.creer(Ombre, 120, 40, 800, 74, 206, 42, 7 + std::min(r.rang / 3, 3)); c->compte = true; c->marge = 112; c->finit = 1.9f; c->points = 60;
    if (auto* p = r.creer(Porte, -60, 10, 640, 95, 95, 9, 99)) { p->dure = true; p->marge = 14; p->points = 0; p->finit = 1.9f; }
    r.p[1] = 3.2f;
}
inline void pas(Rencontre& r, const Monde& m, const Boule& b, const Vitre& v, float dt) {
    auto* c = r.premiere(Ombre); auto* p = r.premiere(Porte); if (!c) return;
    const float t = r.depuis;
    if (p) { // elle suit la boule, à la vitesse d'une porte qu'on traîne
        const float u = b.vz > 0 && b.z < 640.f ? (640.f - b.z) / b.vz : -1.f, X = m.X - 100.f, Y = m.Y - 100.f, vite = u >= 0 ? 80.f + 9.f * float(std::min(r.rang, 8)) : 130.f;
        const float bx = u >= 0 ? std::clamp(b.x + b.vx * u, -X, X) : -.4f * c->x, by = u >= 0 ? std::clamp(b.y + b.vy * u, -Y, Y) : 10.f, l = std::hypot(bx - p->x, by - p->y), k = l > 1.f ? std::min(1.f, vite * dt / l) : 0.f;
        p->x += (bx - p->x) * k; p->y += (by - p->y) * k; p->tour += (std::clamp((bx - p->x) * .05f, -7.f, 7.f) - p->tour) * std::min(1.f, 3.f * dt);
        p->a = c->vies <= 2 ? 2.f : c->vies * 2 <= c->toutes ? 1.f : 0.f; p->decor = p->a > 1.5f;
        r.p[4] += (std::clamp(-.5f * p->x, -120.f, 120.f) - r.p[4]) * std::min(1.f, .9f * dt);
    }
    c->x = r.p[4] + 190.f * std::sin(.5f * t + .7f); c->y = 40.f + 5.f * std::sin(1.1f * t); c->tour = 3.f * std::sin(.6f * t); c->z = 800.f - 60.f * (1.f - float(c->vies) / float(c->toutes)) + 34.f * std::exp(-2.f * c->choc);
    c->c += (std::clamp((b.x - c->x) / 300.f, -1.f, 1.f) - c->c) * std::min(1.f, 2.5f * dt); c->d += (std::clamp((b.y - c->y) / 200.f, -1.f, 1.f) - c->d) * std::min(1.f, 2.5f * dt);
    r.p[1] -= dt; c->a += ((r.p[1] < 1.1f ? 1.f : 0.f) - c->a) * std::min(1.f, 3.f * dt); // la main monte lentement : c'est l'annonce
    if (r.p[1] <= 0.f) {
        r.lancer(Lambeau, c->x + 96.f, c->y - 190.f, c->z - 90.f, std::clamp(v.x + r.entre(-180.f, 180.f), -m.X + 90.f, m.X - 90.f), std::clamp(v.y + r.entre(-90.f, 90.f), -m.Y + 80.f, m.Y - 80.f), 1.9f, 38.f);
        r.p[1] = std::max(2.6f, 4.6f - .2f * float(r.rang)) + r.entre(0.f, .8f);
    }
}
inline const Fiche fiche{{"LA CHOSE", "THE THING", "LA COSA"}, false, 60.f, 3, 0, monter, pas, nullptr};
}
