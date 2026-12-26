// Les barils : tout en haut de l'échafaudage, un ours en peluche vexé fait rouler des barils ; ils sautent vers la vitre, on les lui renvoie.
#pragma once
#include "../Rencontre.hpp"
namespace rencontre::barils {
enum { Ours = 1, Baril, Vol, Poutre }; // Ours : a il lève un baril, b derrière sa caisse, c et d regard ; Baril et Vol : a roulis, b doré ; Poutre : b laquelle
inline constexpr float kRayon = 37.f, kPlan = 745.f, kBord = 338.f;
inline float sol(int i, float x) { return -22.f + 104.f * float(i) + (i & 1 ? -.10f : .10f) * x; }
inline void placer(Rencontre& r, float t) { if (auto* c = r.premiere(Ours)) { c->x = -120.f + 170.f * std::sin(.42f * t); c->y = sol(0, c->x) - 12.f - c->ly - 6.f * std::abs(std::sin(3.f * t)) * (1.f - c->b); c->tour = 4.f * std::sin(1.5f * t); } }
inline void monter(Rencontre& r, const Monde&) {
    for (int i = 0; i < 3; ++i) if (auto* p = r.creer(Poutre, 0, sol(i, 0), kPlan, 372, 13, 40)) { p->decor = true; p->b = float(i); p->tour = i & 1 ? -5.71f : 5.71f; p->marge = 34; }
    if (auto* c = r.creer(Ours, -120, -120, kPlan + 6, 92, 90, 58, 10 + std::min(r.rang / 2, 4))) { c->compte = c->ronde = true; c->marge = 74; c->finit = 1.9f; c->points = 60; }
    r.p[1] = 1.4f; placer(r, 0);
}
inline void pas(Rencontre& r, const Monde& m, const Boule& b, const Vitre& v, float dt) {
    auto* c = r.premiere(Ours); if (!c) return;
    placer(r, r.depuis);
    const float cache = std::fmod(r.depuis, 5.f) > 3.5f && c->a < .3f ? 1.f : 0.f; c->b += (cache - c->b) * std::min(1.f, 7.f * dt); c->dure = c->b > .6f;
    c->c += (std::clamp((b.x - c->x) / 300.f, -1.f, 1.f) - c->c) * std::min(1.f, 4.f * dt); c->d += (std::clamp((b.y - c->y) / 200.f, -1.f, 1.f) - c->d) * std::min(1.f, 4.f * dt);
    int enRoute = r.combien(Baril); for (const auto& k : r.cibles) enRoute += k.vive() && k.genre == Vol && k.danger;
    r.p[1] -= dt; c->a += ((r.p[1] < .8f && enRoute < 2 ? 1.f : 0.f) - c->a) * std::min(1.f, 7.f * dt);
    if (r.p[1] <= 0.f && enRoute < 2) {
        if (auto* k = r.creer(Baril, c->x, c->y - 40.f, kPlan - 40.f, kRayon, kRayon, 40)) { k->marge = 8; k->points = 40; k->b = r.hasard() < .2f ? 1.f : 0.f; if (k->b > 0) k->points = 160; k->reste = 0; k->compteur = r.entre(-210.f, 210.f); k->finit = .5f; }
        r.p[1] = std::max(1.5f, 2.7f - .12f * float(r.rang)) + r.entre(0.f, .5f);
    }
    const float vite = 330.f + 16.f * float(std::min(r.rang, 8));
    for (auto& k : r.cibles) if (k.vive() && k.genre == Baril) {
        const float s = k.reste & 1 ? -1.f : 1.f, haut = sol(k.reste, k.x) - 13.f - kRayon; const bool tombe = s * k.x > kBord + 14.f || k.y < haut - 2.f;
        k.vx = s * vite * (tombe ? .35f : 1.f); k.d = tombe ? k.d + 1500.f * dt : 0.f; k.a += s * vite / kRayon * dt * (tombe ? .5f : 1.f);
        if (s * k.x > kBord + 14.f && k.reste < 2) { if (k.y + k.d * dt >= sol(k.reste + 1, k.x) - 13.f - kRayon) { ++k.reste; k.y = sol(k.reste, k.x) - 13.f - kRayon; k.d = 0; } else k.y += k.d * dt; }
        else k.y = tombe ? std::min(haut, k.y + k.d * dt) : haut;
        if (k.reste >= 1 && s * k.x > s * k.compteur - 1.f) { // il prend son élan et saute vers la vitre
            const float x = k.x, y = k.y, a = k.a, dore = k.b; k.genre = 0;
            if (auto* w = r.lancer(Vol, x, y, kPlan - 60.f, std::clamp(v.x + r.entre(-190.f, 190.f), -m.X + 90.f, m.X - 90.f), std::clamp(v.y + r.entre(-90.f, 90.f), -m.Y + 80.f, m.Y - 80.f), 1.7f, kRayon + 4.f)) { w->a = a; w->b = dore; w->marge = 10; }
        }
    } else if (k.vive() && k.genre == Vol) k.a += 8.f * dt;
}
inline void coup(Rencontre& r, const Monde&, Cible& c, Boule&, bool) { if (c.genre == Ours && r.p[1] < .8f) r.p[1] = .8f; }
inline const Fiche fiche{{"LES BARILS", "BARREL TOSS", "LOS BARRILES"}, true, 55.f, 5, 0, monter, pas, coup};
}
