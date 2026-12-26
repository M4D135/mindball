// Le roi champignon : chaque coup le fait rétrécir ou grandir ; petit, il détale. Sa cour saute devant lui.
#pragma once
#include "../Rencontre.hpp"
namespace rencontre::roichampignon {
enum { Roi = 1, Cour, Vesse }; // Roi : a il va cracher, b taille, c et d regard ; Cour : b quel visage
inline constexpr float kSol = 252.f;
inline void sujet(Rencontre& r, int i) { if (auto* c = r.creer(Cour, 0, kSol - 48.f, 490, 42, 48, 42)) { c->ronde = true; c->reste = i; c->b = float(i); c->marge = 22; c->points = 10; c->finit = .6f; } }
inline void placer(Rencontre& r, float t) {
    auto* c = r.premiere(Roi); if (!c) return;
    const float s = c->b; c->lx = 142.f * s; c->ly = 168.f * s; c->lz = 124.f * s; c->marge = 46.f * s;
    c->x = 235.f * std::sin(r.p[6]); c->y = kSol - c->ly - 52.f * s * std::abs(std::sin(r.p[7])); c->tour = 7.f * std::cos(r.p[7]);
    for (auto& k : r.cibles) if (k.vive() && k.genre == Cour) { const float u = 2.5f * t + 1.9f * float(k.reste); k.x = -315.f + 210.f * float(k.reste) + 40.f * std::sin(.8f * t + float(k.reste)); k.y = kSol - k.ly - 105.f * std::abs(std::sin(u)); k.z = 470.f + 45.f * float(k.reste & 1); k.a = std::abs(std::sin(u)); k.tour = 10.f * std::cos(u); }
}
inline void monter(Rencontre& r, const Monde&) {
    auto* c = r.creer(Roi, 0, 84, 680, 142, 168, 124, 9 + std::min(r.rang / 3, 3)); c->compte = c->ronde = true; c->b = 1; c->finit = 1.9f; c->points = 50; r.p[4] = 1; r.p[1] = 2.8f;
    for (int i = 0; i < 4; ++i) sujet(r, i);
    placer(r, 0);
}
inline void pas(Rencontre& r, const Monde& m, const Boule& b, const Vitre& v, float dt) {
    auto* c = r.premiere(Roi); if (!c) return;
    const float vite = 1.f + .05f * float(std::min(r.rang, 8)), petit = (1.f - c->b) / .38f;
    c->b += std::clamp(r.p[4] - c->b, -.38f * dt * 1.4f, .38f * dt * 1.4f); r.p[6] += dt * vite * (.52f + .50f * petit); r.p[7] += dt * vite * (2.7f + 1.9f * petit);
    if (r.p[2] == 0.f && c->vies * 2 <= c->toutes) { r.p[2] = 1; bool la[4]{}; for (const auto& k : r.cibles) if (k.vive() && k.genre == Cour) la[k.reste] = true; for (int i = 0; i < 4; ++i) if (!la[i]) sujet(r, i); }
    placer(r, r.depuis);
    c->c += (std::clamp((b.x - c->x) / 300.f, -1.f, 1.f) - c->c) * std::min(1.f, 5.f * dt); c->d += (std::clamp((b.y - c->y) / 200.f, -1.f, 1.f) - c->d) * std::min(1.f, 5.f * dt);
    r.p[1] -= dt; c->a += ((r.p[1] < .85f ? 1.f : 0.f) - c->a) * std::min(1.f, 6.f * dt);
    for (auto& k : r.cibles) if (k.vive() && k.genre == Vesse && k.danger) k.y += 95.f * std::cos(3.1f * k.age) * dt; // elle flotte
    if (r.p[1] <= 0.f) {
        r.lancer(Vesse, c->x, c->y + 50.f * c->b, c->z - 120.f, std::clamp(v.x + r.entre(-190.f, 190.f), -m.X + 95.f, m.X - 95.f), std::clamp(v.y + r.entre(-90.f, 90.f), -m.Y + 100.f, m.Y - 90.f), 2.2f, 46.f);
        r.p[1] = std::max(2.6f, 4.3f - .2f * float(r.rang)) + r.entre(0.f, .7f);
    }
}
inline void coup(Rencontre& r, const Monde&, Cible& c, Boule&, bool) { if (c.genre == Roi) r.p[4] = r.p[4] > .9f ? .62f : 1.f; }
inline const Fiche fiche{{"LE ROI CHAMPIGNON", "THE MUSHROOM KING", "EL REY HONGO"}, false, 60.f, 3, 0, monter, pas, coup};
}
