// La chenille (champignons) : dix anneaux qui serpentent derrière une tête triste au chapeau de champignon.
#pragma once
#include "../Rencontre.hpp"
namespace rencontre::chenille {
enum { Tete = 1, Anneau, Rond, Petit }; // Tete : a joues gonflées, b colère, c et d regard ; Anneau : a pas des pattes, b rang 0 à 1
inline constexpr int kAnneaux = 9;
inline void chemin(float t, float& x, float& y, float& z) { x = 318.f * std::sin(.42f * t); y = -2.f + 100.f * std::sin(.71f * t + .8f); z = 640.f + 130.f * std::sin(.27f * t + .4f); }
inline void monter(Rencontre& r, const Monde&) {
    r.p[0] = 13.f; r.p[1] = 2.6f;
    for (int i = 0; i <= kAnneaux; ++i) {
        float x, y, z; chemin(r.p[0] - .66f * float(i) - (i ? .16f : 0.f), x, y, z);
        auto* c = i ? r.creer(Anneau, x, y, z, 53, 53, 53, 1) : r.creer(Tete, x, y, z, 72, 72, 68, 4 + std::min(r.rang / 3, 3));
        c->compte = c->ronde = true; c->reste = i; c->compteur = float(i); c->points = i ? 20 : 50; c->marge = i ? 24.f : 62.f; c->finit = i ? .7f : 1.9f; c->b = i ? float(i) / float(kAnneaux) : 0.f; c->dure = !i;
    }
}
inline void pas(Rencontre& r, const Monde& m, const Boule& b, const Vitre& v, float dt) {
    const int n = r.combien(Anneau); auto* t = r.premiere(Tete);
    r.p[0] += dt * (1.f + .05f * float(std::min(r.rang, 8))) * (n > 4 ? 1.f : 1.4f);
    for (auto& c : r.cibles) {
        if (!c.vive()) continue;
        if (c.genre == Petit) { c.vy = c.y < 214.f ? c.vy + 420.f * dt : 0.f; c.y = std::min(c.y, 214.f); if (c.age > 6.f) c.mort = 0; continue; }
        if (c.genre > Anneau) continue;
        c.compteur += std::clamp(float(c.reste) - c.compteur, -1.7f * dt, 1.7f * dt); // ceux de derrière rattrapent
        float x2, y2, z2; const float quand = r.p[0] - .66f * c.compteur - (c.genre == Anneau ? .16f : 0.f);
        chemin(quand, c.x, c.y, c.z); chemin(quand + .05f, x2, y2, z2); c.tour = std::clamp(std::atan2(y2 - c.y, std::abs(x2 - c.x) + 9.f) * 40.f * (x2 > c.x ? 1.f : -1.f), -40.f, 40.f);
        if (c.genre == Anneau) { c.a = std::sin(7.f * r.p[0] - 1.1f * c.compteur); c.y += 5.f * c.a; }
    }
    if (!t) return;
    t->dure = n > 4; t->b += ((n > 4 ? 0.f : 1.f) - t->b) * std::min(1.f, 2.f * dt); t->z -= 40.f;
    t->c += (std::clamp((b.x - t->x) / 260.f, -1.f, 1.f) - t->c) * std::min(1.f, 6.f * dt); t->d += (std::clamp((b.y - t->y) / 200.f, -1.f, 1.f) - t->d) * std::min(1.f, 6.f * dt);
    r.p[1] -= dt; t->a += ((r.p[1] < .75f ? 1.f : 0.f) - t->a) * std::min(1.f, 7.f * dt);
    if (r.p[1] <= 0.f) {
        r.lancer(Rond, t->x, t->y + 26.f, t->z - 80.f, std::clamp(v.x + r.entre(-180.f, 180.f), -m.X + 90.f, m.X - 90.f), std::clamp(v.y + r.entre(-90.f, 90.f), -m.Y + 80.f, m.Y - 80.f), 1.9f, 44.f);
        r.p[1] = std::max(2.3f, 3.8f - .17f * float(r.rang)) + r.entre(0.f, .7f);
    }
}
inline void coup(Rencontre& r, const Monde&, Cible& c, Boule&, bool morte) {
    if (c.genre == Tete && morte) { float k = 0; for (auto& a : r.cibles) if (a.vive() && a.genre == Anneau) { a.mort = 0; a.finit += k += .12f; a.vies = 0; } } // sans tête, tout éclate
    if (c.genre != Anneau || !morte) return;
    for (auto& k : r.cibles) if (k.vive() && k.genre == Anneau && k.reste > c.reste) --k.reste;
    if (auto* p = r.creer(Petit, c.x, c.y, c.z, 26, 28, 26)) { p->decor = true; p->vy = -170.f; p->finit = .8f; p->a = c.b; }
}
inline const Fiche fiche{{"LA CHENILLE", "THE CATERPILLAR", "LA ORUGA"}, false, 55.f, 3, 0, monter, pas, coup};
}
