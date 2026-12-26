// Ils descendent : dix-huit bêtes de fer-blanc marchent en rang, un pas de côté, un pas vers nous, de plus en plus vite. La mère passe au fond.
#pragma once
#include "../Rencontre.hpp"
namespace rencontre::envahisseurs {
enum { Bete = 1, Goutte, Mere }; // Bete : a le pas (0 ou 1), b sorte, c colonne, d rang. p : 0 décalage, 1 sens, 2 prochain pas, 3 avance, 4 parité, 5 mère, 6 goutte
inline void poser(Rencontre& r, float doux) {
    for (auto& c : r.cibles) if (c.vive() && c.genre == Bete) {
        const float x = r.p[0] + 116.f * (c.c - 2.5f), y = -172.f + 104.f * c.d, z = 760.f - r.p[3];
        c.x += (x - c.x) * doux; c.y += (y - c.y) * doux; c.z += (z - c.z) * doux; c.a = std::fmod(r.p[4] + c.c + c.d, 2.f);
    }
}
inline void monter(Rencontre& r, const Monde&) {
    r.p[1] = 1; r.p[2] = .8f; r.p[5] = 7; r.p[6] = 2.2f;
    for (int i = 0; i < 18; ++i) if (auto* c = r.creer(Bete, 0, 0, 760, 51, 44, 36)) { c->compte = true; c->c = float(i % 6); c->d = float(i / 6); c->b = c->d; c->points = 90 - 20 * int(c->d); c->marge = 14; c->finit = .5f; }
    poser(r, 1);
}
inline void pas(Rencontre& r, const Monde& m, const Boule&, const Vitre& v, float dt) {
    const int n = r.combien(Bete); const float bord = m.X - 78.f;
    if ((r.p[2] -= dt) <= 0.f) {
        r.p[2] = std::max(.13f, .74f * float(n) / 18.f - .012f * float(r.rang)); r.p[4] = 1.f - r.p[4]; bool tourne = false;
        for (const auto& c : r.cibles) if (c.vive() && c.genre == Bete) { const float x = r.p[0] + 30.f * r.p[1] + 116.f * (c.c - 2.5f); tourne = tourne || std::abs(x) > bord; }
        if (tourne) { r.p[1] = -r.p[1]; r.p[3] = std::min(390.f, r.p[3] + 52.f); } else r.p[0] += 30.f * r.p[1];
    }
    poser(r, std::min(1.f, 20.f * dt));
    if ((r.p[6] -= dt) <= 0.f && r.combien(Goutte) < 2 && n) { // celle de devant qui lâche
        int k = int(float(n) * .999f * r.hasard()); for (const auto& c : r.cibles) if (c.vive() && c.genre == Bete && k-- == 0) { if (auto* g = r.lancer(Goutte, c.x, c.y + 20.f, c.z - 40.f, std::clamp(v.x + r.entre(-180.f, 180.f), -m.X + 90.f, m.X - 90.f), std::clamp(v.y + r.entre(-90.f, 90.f), -m.Y + 80.f, m.Y - 80.f), 1.85f, 28.f)) { g->b = c.b; g->marge = 14; } break; }
        r.p[6] = std::max(1.3f, 2.4f - .08f * float(r.rang));
    }
    if (auto* c = r.premiere(Mere)) { c->y = -205.f + 9.f * std::sin(3.f * c->age); c->tour = 7.f * std::sin(2.f * c->age); if (std::abs(c->x) > 620.f) c->genre = 0; }
    else if ((r.p[5] -= dt) <= 0.f) { r.p[5] = 8; const float s = r.hasard() < .5f ? 1.f : -1.f; if (auto* k = r.creer(Mere, -s * 600.f, -205, 925, 74, 34, 40)) { k->ronde = true; k->vx = s * 210.f; k->points = 300; k->marge = 20; k->finit = .8f; } }
}
inline const Fiche fiche{{"ILS DESCENDENT", "THEY'RE COMING DOWN", "ESTÁN BAJANDO"}, true, 58.f, 5, 0, monter, pas, nullptr};
}
