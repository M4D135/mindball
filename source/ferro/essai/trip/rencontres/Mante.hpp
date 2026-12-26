// La mante (Neon) : ses deux pattes parent la boule et s'ouvrent l'une après l'autre ; alors seulement on atteint la tête.
#pragma once
#include "../Rencontre.hpp"
namespace rencontre::mante {
enum { Tete = 1, Patte, Solide, Thorax, Ailes }; // Tete : a elle opère, c et d regard ; Patte : a ouverte, b de quel côté
inline void placer(Rencontre& r, float t) {
    auto* c = r.premiere(Tete); if (!c) return;
    c->x = 70.f * std::sin(.5f * t); c->y = -84.f + 10.f * std::sin(.9f * t); c->tour = 7.f * std::sin(.7f * t) + 9.f * c->c;
    const float use = 30.f * (1.f - float(c->vies) / float(std::max(1, c->toutes)));
    for (auto& k : r.cibles) {
        if (!k.vive()) continue;
        if (k.genre == Patte) { k.x = c->x + k.b * (54.f + use + 158.f * k.a); k.y = c->y + 26.f + 62.f * k.a; k.z = 545.f + 20.f * k.a; k.tour = k.b * (-7.f + 34.f * k.a) + 2.f * std::sin(1.3f * t + k.b); }
        else if (k.genre == Thorax) { k.x = c->x * .7f; k.y = 118.f; k.tour = 3.f * std::sin(.5f * t); }
        else if (k.genre == Ailes) { k.x = c->x * .7f; k.y = 10.f; }
    }
}
inline void monter(Rencontre& r, const Monde&) {
    if (auto* a = r.creer(Ailes, 0, 10, 780, 310, 190, 14)) { a->decor = true; a->marge = 12; a->finit = 1.9f; }
    if (auto* h = r.creer(Thorax, 0, 118, 700, 92, 122, 62)) { h->decor = true; h->marge = 28; h->finit = 1.9f; }
    auto* c = r.creer(Tete, 0, -84, 650, 98, 66, 52, 10 + std::min(r.rang / 3, 3)); c->compte = c->ronde = true; c->marge = 104; c->finit = 1.9f; c->points = 50;
    for (int k = 0; k < 2; ++k) if (auto* p = r.creer(Patte, 0, 0, 545, 46, 108, 30)) { p->dure = true; p->b = k ? 1.f : -1.f; p->marge = 36; p->points = 0; p->finit = 1.9f; }
    r.p[1] = 3.f; placer(r, 0);
}
inline void pas(Rencontre& r, const Monde& m, const Boule& b, const Vitre& v, float dt) {
    auto* c = r.premiere(Tete); if (!c) return;
    const float cycle = 2.6f - .06f * float(std::min(r.rang, 8)); r.p[2] += dt; if (r.p[2] > cycle) { r.p[2] = 0; r.p[3] = 1.f - r.p[3]; }
    for (auto& k : r.cibles) if (k.vive() && k.genre == Patte) k.a += (((k.b > 0) == (r.p[3] > .5f) && r.p[2] < 2.f ? 1.f : 0.f) - k.a) * std::min(1.f, 5.5f * dt);
    c->c += (std::clamp((b.x - c->x) / 300.f, -1.f, 1.f) - c->c) * std::min(1.f, 4.f * dt); c->d += (std::clamp((b.y - c->y) / 200.f, -1.f, 1.f) - c->d) * std::min(1.f, 4.f * dt);
    placer(r, r.depuis);
    r.p[1] -= dt; c->a += ((r.p[1] < 1.f ? 1.f : 0.f) - c->a) * std::min(1.f, 5.f * dt);
    if (r.p[1] <= 0.f) {
        r.lancer(Solide, c->x, c->y + 92.f, c->z - 130.f, std::clamp(v.x + r.entre(-180.f, 180.f), -m.X + 90.f, m.X - 90.f), std::clamp(v.y + r.entre(-90.f, 90.f), -m.Y + 80.f, m.Y - 80.f), 1.8f, 36.f);
        r.p[1] = std::max(2.5f, 4.2f - .2f * float(r.rang)) + r.entre(0.f, .7f);
    }
}
inline const Fiche fiche{{"LA MANTE", "THE MANTIS", "LA MANTIS"}, false, 60.f, 3, 0, monter, pas, nullptr};
}
